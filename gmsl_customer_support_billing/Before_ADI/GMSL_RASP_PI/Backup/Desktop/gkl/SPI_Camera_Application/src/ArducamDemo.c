#include <stdlib.h>
#include <stdio.h>
#include "ArduCAM.h"
#include "sccb_bus.h"
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <termios.h>
#include <jpeglib.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <sys/ioctl.h>

// Provided by ArduCAM lib
extern char readbuf[JPEG_BUF_SIZE];  
extern unsigned int length;

unsigned char mode = 0;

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

int main() {
    int img_idx = 0;
    int fbfd;
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    char *fbp;
    long screensize;

    // --- Init framebuffer ---
    fbfd = open("/dev/fb0", O_RDWR);
    if (fbfd == -1) {
        perror("Error opening /dev/fb0");
        return 1;
    }
    ioctl(fbfd, FBIOGET_FSCREENINFO, &finfo);
    ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo);
    screensize = vinfo.yres_virtual * finfo.line_length;
    fbp = (char *)mmap(0, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if ((int)fbp == -1) {
        perror("Error mapping framebuffer");
        return 1;
    }

    printf("Framebuffer %dx%d, %dbpp\n", vinfo.xres, vinfo.yres, vinfo.bits_per_pixel);

    // --- Init Camera ---
    pioInit();
    ArduCAM_CS_init(CAM_CS1, -1, -1, -1);
    sccb_bus_init();
    spiInit(4000000, 0); // 4 MHz
    Arducam_bus_detect(CAM_CS1, -1, -1, -1);
    resetFirmware(CAM_CS1, -1, -1, -1);
    ArduCAM_Init(sensor_model);

    printf("Live video to /dev/fb0 started.\n");
    printf("Controls:\n");
    printf("  i - Capture image\n");
    printf("  q - Quit\n");

    // --- Main Loop ---
    while (1) {
        if (kbhit()) {
            char ch = getchar();
            if (ch == 'i') {
                char filename[64];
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
            } else if (ch == 'q') {
                printf("Exiting...\n");
                break;
            }
        }

        // --- Capture a frame ---
        singleCapture(CAM_CS1);

        // --- Decode JPEG using libjpeg ---
        struct jpeg_decompress_struct cinfo;
        struct jpeg_error_mgr jerr;
        cinfo.err = jpeg_std_error(&jerr);
        jpeg_create_decompress(&cinfo);
        jpeg_mem_src(&cinfo, (unsigned char*)readbuf, length);
        jpeg_read_header(&cinfo, TRUE);
        jpeg_start_decompress(&cinfo);

        int row_stride = cinfo.output_width * cinfo.output_components;
        unsigned char *buffer = malloc(row_stride);

        while (cinfo.output_scanline < cinfo.output_height) {
            unsigned char *fbrow = fbp + (cinfo.output_scanline * finfo.line_length);

            jpeg_read_scanlines(&cinfo, &buffer, 1);

            for (int x = 0; x < cinfo.output_width && x < vinfo.xres; x++) {
                int fb_offset = x * (vinfo.bits_per_pixel / 8);
                fbrow[fb_offset + 0] = buffer[x * 3 + 2]; // B
                fbrow[fb_offset + 1] = buffer[x * 3 + 1]; // G
                fbrow[fb_offset + 2] = buffer[x * 3 + 0]; // R
            }
        }

        jpeg_finish_decompress(&cinfo);
        jpeg_destroy_decompress(&cinfo);
        free(buffer);

        usleep(100000); // ~10 FPS
    }

    munmap(fbp, screensize);
    close(fbfd);

    return 0;
}

