// spicam_fb.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <jpeglib.h>
#include <errno.h>
#include <stdint.h>

#include "ArduCAM.h"
#include "sccb_bus.h"

// These must match your existing capture code
extern char readbuf[JPEG_BUF_SIZE];
extern uint length;         // number of bytes in readbuf after singleCapture()
unsigned char mode = 0;

// ---------- kbhit implementation ----------
int kbhit(void) {
    struct termios oldt, newt;
    int ch;
    int oldf;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);
    ch = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);
    if (ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
}

// ---------- JPEG decode to RGB24 ----------
unsigned char *jpeg_to_rgb24(unsigned char *jpegBuf, unsigned int jpegSize, int *out_w, int *out_h) {
    struct jpeg_decompress_struct cinfo;
    struct jpeg_error_mgr jerr;
    JSAMPARRAY buffer;      // output row buffer
    unsigned char *rgb = NULL;
    int row_stride;

    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, jpegBuf, jpegSize);
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo);
        return NULL;
    }

    jpeg_start_decompress(&cinfo);

    *out_w = cinfo.output_width;
    *out_h = cinfo.output_height;
    row_stride = cinfo.output_width * cinfo.output_components; // usually 3 (RGB)
    rgb = malloc(cinfo.output_width * cinfo.output_height * 3);
    if (!rgb) {
        jpeg_finish_decompress(&cinfo);
        jpeg_destroy_decompress(&cinfo);
        return NULL;
    }

    buffer = (*cinfo.mem->alloc_sarray)
        ((j_common_ptr) &cinfo, JPOOL_IMAGE, row_stride, 1);

    unsigned char *p = rgb;
    while (cinfo.output_scanline < cinfo.output_height) {
        jpeg_read_scanlines(&cinfo, buffer, 1);
        memcpy(p, buffer[0], row_stride);
        p += row_stride;
    }

    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return rgb;
}

// ---------- Simple nearest-neighbor scale from src to dst RGB24 ----------
void scale_nn_rgb24(const unsigned char *src, int sw, int sh, unsigned char *dst, int dw, int dh) {
    for (int y = 0; y < dh; ++y) {
        int sy = (y * sh) / dh;
        for (int x = 0; x < dw; ++x) {
            int sx = (x * sw) / dw;
            const unsigned char *sp = src + (sy * sw + sx) * 3;
            unsigned char *dp = dst + (y * dw + x) * 3;
            dp[0] = sp[0];
            dp[1] = sp[1];
            dp[2] = sp[2];
        }
    }
}

// ---------- Convert RGB24 to framebuffer pixel depending on bits_per_pixel ----------
void rgb24_to_framebuffer(const unsigned char *rgb24, unsigned char *fbmem, int fb_w, int fb_h, int fb_bpp) {
    // We assume fb_w*fb_h matches the rgb24 image dimensions.
    // Supports 16 (RGB565), 24 (packed), 32 (ARGB/BGRX).
    int pixels = fb_w * fb_h;
    if (fb_bpp == 32) {
        // framebuffer probably ARGB8888 or XRGB; write as little-endian 0x00RRGGBB or 0xFFRRGGBB
        uint32_t *dst = (uint32_t *)fbmem;
        for (int i = 0; i < pixels; ++i) {
            unsigned char r = rgb24[i*3 + 0];
            unsigned char g = rgb24[i*3 + 1];
            unsigned char b = rgb24[i*3 + 2];
            uint32_t pix = (r << 16) | (g << 8) | b; // 0x00RRGGBB
            dst[i] = pix;
        }
    } else if (fb_bpp == 24) {
        // packed 24bpp (BGR or RGB ordering depend on hardware). We'll write R G B
        unsigned char *dst = fbmem;
        for (int i = 0; i < pixels; ++i) {
            dst[i*3 + 0] = rgb24[i*3 + 0];
            dst[i*3 + 1] = rgb24[i*3 + 1];
            dst[i*3 + 2] = rgb24[i*3 + 2];
        }
    } else if (fb_bpp == 16) {
        // RGB565
        uint16_t *dst = (uint16_t *)fbmem;
        for (int i = 0; i < pixels; ++i) {
            uint8_t r = rgb24[i*3 + 0] >> 3;
            uint8_t g = rgb24[i*3 + 1] >> 2;
            uint8_t b = rgb24[i*3 + 2] >> 3;
            dst[i] = (r << 11) | (g << 5) | b;
        }
    } else {
        // unsupported bpp - do nothing
    }
}

// ---------- main ----------
int main() {
    char input;
    int fb_fd = -1;
    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    long screensize;
    unsigned char *fbmem = NULL;

    // --- Initialize camera / SPI (your existing init calls) ---
    pioInit();
    ArduCAM_CS_init(CAM_CS1, -1, -1, -1);
    sccb_bus_init();
    spiInit(4000000, 0); // 4 MHz
    Arducam_bus_detect(CAM_CS1, -1, -1, -1);
    resetFirmware(CAM_CS1, -1, -1, -1);
    ArduCAM_Init(sensor_model);

    printf("Select mode: image (i) or video (v): ");
    input = getchar();
    getchar(); // consume newline

    if (input == 'i') {
        mode = 1;
        printf("Image mode. Press 'c' to capture image (saved to disk).\n");
    } else if (input == 'v') {
        mode = 2;
        printf("Video mode. Press 'c' to start live display, 'e' to stop.\n");
    } else {
        printf("Invalid option.\n");
        return 1;
    }

    if (mode == 1) {
        // keep your existing still capture code (save images)
        int img_idx = 0;
        char filename[64];
        while (1) {
            if (kbhit() && getchar() == 'c') {
                singleCapture(CAM_CS1);
                snprintf(filename, sizeof(filename), "image_%03d.jpg", img_idx++);
                FILE *fp = fopen(filename, "wb");
                if (fp) {
                    fwrite(readbuf, 1, length, fp);
                    fclose(fp);
                    printf("Saved %s\n", filename);
                } else {
                    perror("Failed to save image");
                }
            }
            usleep(100000);
        }
    }

    // ----------------- Video (live to framebuffer) -----------------
    else if (mode == 2) {
        int live = 0;
        printf("Opening framebuffer /dev/fb0 ...\n");
        fb_fd = open("/dev/fb0", O_RDWR);
        if (fb_fd < 0) {
            perror("Failed to open /dev/fb0 - are you root and framebuffer enabled?");
            return 1;
        }

        if (ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) == -1) {
            perror("FBIOGET_FSCREENINFO");
            close(fb_fd);
            return 1;
        }
        if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) == -1) {
            perror("FBIOGET_VSCREENINFO");
            close(fb_fd);
            return 1;
        }

        // calculate screen size in bytes
        screensize = finfo.smem_len;
        fbmem = (unsigned char *)mmap(0, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
        if (fbmem == MAP_FAILED) {
            perror("mmap");
            close(fb_fd);
            return 1;
        }

        printf("FrameBuffer: %dx%d, bpp=%d\n", vinfo.xres, vinfo.yres, vinfo.bits_per_pixel);

        // buffers for decoded and scaled image
        unsigned char *decoded = NULL;
        unsigned char *scaled = NULL;
        int cam_w = 0, cam_h = 0;

        while (1) {
            if (kbhit()) {
                char ch = getchar();
                if (ch == 'c' && !live) {
                    live = 1;
                    printf("Live display started. Press 'e' to end.\n");
                } else if (ch == 'e' && live) {
                    live = 0;
                    printf("Live display stopped.\n");
                }
            }

            if (live) {
                // Capture a frame (fills readbuf and sets length)
                singleCapture(CAM_CS1);
                if (length <= 0) {
                    usleep(10000);
                    continue;
                }

                // Decode JPEG to RGB24
                if (decoded) { free(decoded); decoded = NULL; }
                decoded = jpeg_to_rgb24((unsigned char *)readbuf, (unsigned int)length, &cam_w, &cam_h);
                if (!decoded) {
                    fprintf(stderr, "JPEG decode failed\n");
                    usleep(10000);
                    continue;
                }

                // Prepare scaled buffer that matches framebuffer resolution (RGB24)
                if (scaled) { free(scaled); scaled = NULL; }
                scaled = malloc(vinfo.xres * vinfo.yres * 3);
                if (!scaled) {
                    fprintf(stderr, "Failed to allocate scaled buffer\n");
                    free(decoded);
                    decoded = NULL;
                    usleep(10000);
                    continue;
                }

                // Scale decoded -> scaled (nearest-neighbor)
                scale_nn_rgb24(decoded, cam_w, cam_h, scaled, vinfo.xres, vinfo.yres);

                // Convert scaled RGB24 -> framebuffer pixel format
                // We'll write into a temporary framebuffer-sized buffer if bits_per_pixel != 24
                if (vinfo.bits_per_pixel == 24) {
                    // direct write
                    memcpy(fbmem, scaled, vinfo.xres * vinfo.yres * 3);
                } else {
                    // convert into fbmem directly
                    rgb24_to_framebuffer(scaled, fbmem, vinfo.xres, vinfo.yres, vinfo.bits_per_pixel);
                }

                // If double buffering or yoffset is used, you may need to ioctl to swap or set yoffset.
                // For simple setups, the above write will appear on screen.

                // free decoded & scaled for next frame
                free(decoded);
                decoded = NULL;
                free(scaled);
                scaled = NULL;

                // small sleep to control frame rate
                usleep(50000); // ~20 fps (adjust as needed & depending on SPI speed)
            } else {
                usleep(100000);
            }
        }

        // cleanup (unreachable in current loop, but left for completeness)
        if (fbmem && fbmem != MAP_FAILED) munmap(fbmem, screensize);
        if (fb_fd >= 0) close(fb_fd);
    }

    return 0;
}
