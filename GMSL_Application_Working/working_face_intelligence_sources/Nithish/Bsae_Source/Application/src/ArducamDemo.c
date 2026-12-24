// ArducamDSI.c - Capture from Arducam OV5642 over SPI and display to DSI framebuffer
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

extern char readbuf[JPEG_BUF_SIZE];
    // bytes in readbuf after singleCapture()
unsigned char mode = 0;

// ---------- kbhit ----------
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

// ---------- JPEG → RGB24 ----------
unsigned char *jpeg_to_rgb24(unsigned char *jpegBuf, unsigned int jpegSize, int *out_w, int *out_h) {
    struct jpeg_decompress_struct cinfo;
    struct jpeg_error_mgr jerr;
    JSAMPARRAY buffer;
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
    row_stride = cinfo.output_width * cinfo.output_components;
    rgb = malloc(cinfo.output_width * cinfo.output_height * 3);
    if (!rgb) {
        jpeg_finish_decompress(&cinfo);
        jpeg_destroy_decompress(&cinfo);
        return NULL;
    }

    buffer = (*cinfo.mem->alloc_sarray)((j_common_ptr) &cinfo, JPOOL_IMAGE, row_stride, 1);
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

// ---------- Scale RGB24 ----------
void scale_nn_rgb24(const unsigned char *src, int sw, int sh, unsigned char *dst, int dw, int dh) {
    for (int y = 0; y < dh; ++y) {
        int sy = (y * sh) / dh;
        for (int x = 0; x < dw; ++x) {
            int sx = (x * sw) / dw;
            const unsigned char *sp = src + (sy * sw + sx) * 3;
            unsigned char *dp = dst + (y * dw + x) * 3;
            dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2];
        }
    }
}

// ---------- RGB24 → framebuffer ----------
void rgb24_to_framebuffer(const unsigned char *rgb24, unsigned char *fbmem, int fb_w, int fb_h, int fb_bpp) {
    int pixels = fb_w * fb_h;
    if (fb_bpp == 32) {
        uint32_t *dst = (uint32_t *)fbmem;
        for (int i = 0; i < pixels; ++i) {
            unsigned char r = rgb24[i*3 + 0];
            unsigned char g = rgb24[i*3 + 1];
            unsigned char b = rgb24[i*3 + 2];
            dst[i] = (r << 16) | (g << 8) | b;
        }
    } else if (fb_bpp == 24) {
        memcpy(fbmem, rgb24, pixels * 3);
    } else if (fb_bpp == 16) {
        uint16_t *dst = (uint16_t *)fbmem;
        for (int i = 0; i < pixels; ++i) {
            uint8_t r = rgb24[i*3 + 0] >> 3;
            uint8_t g = rgb24[i*3 + 1] >> 2;
            uint8_t b = rgb24[i*3 + 2] >> 3;
            dst[i] = (r << 11) | (g << 5) | b;
        }
    }
}

// ---------- main ----------
int main() {
    length = 0;
    char input;
    int fb_fd = -1;
    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    long screensize;
    unsigned char *fbmem = NULL;
    FILE *ffmpeg = NULL;
    FILE *ffplay = stdout; //added

    // Init camera
    pioInit();
    ArduCAM_CS_init(CAM_CS1, -1, -1, -1);
    sccb_bus_init();
    spiInit(4000000, 0);
    Arducam_bus_detect(CAM_CS1, -1, -1, -1);
    resetFirmware(CAM_CS1, -1, -1, -1);
    ArduCAM_Init(sensor_model);

    printf("Select mode: image (i), record (r), or live (l): ");
    input = getchar();
    getchar();

    // --- Still image mode ---
    if (input == 'i') {
        int img_idx = 0;
        char filename[64];
        printf("Press 'c' to capture still images.\n");
        while (1) {
            if (kbhit() && getchar() == 'c') {
                singleCapture(CAM_CS1);
                snprintf(filename, sizeof(filename), "image_%03d.jpg", img_idx++);
                FILE *fp = fopen(filename, "wb");
                if (fp) {
                    fwrite(readbuf, 1, length, fp);
                    fclose(fp);
                    printf("Saved %s\n", filename);
                }
            }
            usleep(100000);
        }
    }

    // --- Video record mode ---
    // --- Video record mode ---
    // Stream MJPEG frames to stdout continuously on 'c' (start) and stop on 'e'
    else if (input == 'r') {
        int recording = 0;
        printf("Press 'c' to start streaming, 'e' to stop.\n");
        while (1) {
            if (kbhit()) {
                char ch = getchar();
                if (ch == 'c' && !recording) {
                    recording = 1;
                    printf("Streaming started...\n");
                    fflush(stdout);
                } else if (ch == 'e' && recording) {
                    recording = 0;
                    printf("Streaming stopped.\n");
                    fflush(stdout);
                }
            }
            if (recording) {
                singleCapture(CAM_CS1);
                fwrite(readbuf, 1, length, stdout);
                fflush(stdout);
                usleep(100000); // ~10fps
            } else {
                usleep(100000);
            }
        }
    }


    // --- Live streaming mode (to framebuffer -> DSI) ---
    else if (input == 'l') {
        printf("Opening framebuffer /dev/fb0 (DSI)...\n");
        fb_fd = open("/dev/fb0", O_RDWR);
        if (fb_fd < 0) { perror("fb0"); return 1; }

        if (ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) == -1) { perror("finfo"); return 1; }
        if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) == -1) { perror("vinfo"); return 1; }

        screensize = finfo.smem_len;
        fbmem = mmap(0, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
        if (fbmem == MAP_FAILED) { perror("mmap"); return 1; }

        printf("Framebuffer: %dx%d, bpp=%d\n", vinfo.xres, vinfo.yres, vinfo.bits_per_pixel);
        printf("Press 'c' to start live view, 'e' to stop.\n");

        int live = 0;
        unsigned char *decoded = NULL, *scaled = NULL;
        int cam_w = 0, cam_h = 0;

        while (1) {
            if (kbhit()) {
                char ch = getchar();
                if (ch == 'c' && !live) { live = 1; printf("Live started.\n"); }
                else if (ch == 'e' && live) { live = 0; printf("Live stopped.\n"); }
            }
            if (live) {
                singleCapture(CAM_CS1);
                decoded = jpeg_to_rgb24((unsigned char *)readbuf, (unsigned int)length, &cam_w, &cam_h);
                if (!decoded) continue;

                scaled = malloc(vinfo.xres * vinfo.yres * 3);
                if (!scaled) { free(decoded); continue; }
                scale_nn_rgb24(decoded, cam_w, cam_h, scaled, vinfo.xres, vinfo.yres);

                rgb24_to_framebuffer(scaled, fbmem, vinfo.xres, vinfo.yres, vinfo.bits_per_pixel);

                free(decoded); free(scaled);
                usleep(50000);
            } else usleep(100000);
        }
    }

    return 0;
}
