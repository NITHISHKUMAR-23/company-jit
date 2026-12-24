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
#include "intelligence.h"
#include "framebuffer_utils.h"   // ✅ Added

extern char readbuf[JPEG_BUF_SIZE];
extern unsigned int length;      // ✅ Added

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

/* ---- Main ---- */
int main() {
    char input;
    int fb_fd = -1;
    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    long screensize;
    unsigned char *fbmem = NULL;

    // Init camera
    pioInit();
    ArduCAM_CS_init(CAM_CS1, -1, -1, -1);
    sccb_bus_init();
    spiInit(4000000, 0);
    Arducam_bus_detect(CAM_CS1, -1, -1, -1);
    resetFirmware(CAM_CS1, -1, -1, -1);
    ArduCAM_Init(sensor_model);

    if (initialize_intelligence("/usr/share/opencv4/haarcascades/") != 0) {
        fprintf(stderr, "Warning: could not load Haar cascades.\n");
    }

    printf("Select mode: live (l)\n");
    input = getchar();
    getchar();

    if (input == 'l') {
        printf("Opening framebuffer /dev/fb0 (DSI)...\n");
        fb_fd = open("/dev/fb0", O_RDWR);
        if (fb_fd < 0) { perror("fb0"); return 1; }
        ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo);
        ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo);
        screensize = finfo.smem_len;
        fbmem = mmap(0, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);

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
                decoded = jpeg_to_rgb24((unsigned char *)readbuf, length, &cam_w, &cam_h);
                if (!decoded) continue;

                scaled = malloc(vinfo.xres * vinfo.yres * 3);
                if (!scaled) { free(decoded); continue; }
                scale_nn_rgb24(decoded, cam_w, cam_h, scaled, vinfo.xres, vinfo.yres);

                IntelResult res;
                if (analyze_frame_rgb24(scaled, vinfo.xres, vinfo.yres, &res) == 0) {
                    if (res.drowsy) printf("[ALERT] Drowsiness detected!\n");
                    if (res.yawning) printf("[ALERT] Yawning detected!\n");
                    if (res.looking_away) printf("[INFO] Looking away.\n");
                    if (res.head_down) printf("[INFO] Head down.\n");
                    if (res.phone_use) printf("[INFO] Phone use detected.\n");
                }

                rgb24_to_framebuffer(scaled, fbmem, vinfo.xres, vinfo.yres, vinfo.bits_per_pixel);
                free(decoded); free(scaled);
                usleep(50000);
            } else usleep(100000);
        }
    }

    shutdown_intelligence();
    return 0;
}
