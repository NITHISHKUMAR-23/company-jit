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
#include "intelligence.h"   // << added

extern char readbuf[JPEG_BUF_SIZE];
extern int length;         // bytes in readbuf after singleCapture()
unsigned char mode = 0;

/* --- kbhit, jpeg_to_rgb24, scale_nn_rgb24, rgb24_to_framebuffer --- */
/* (unchanged functions here; omitted in this snippet for brevity) */
/* paste your existing kbhit, jpeg_to_rgb24, scale_nn_rgb24, rgb24_to_framebuffer here exactly as before */
/* ... */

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

/* copy the jpeg_to_rgb24, scale_nn_rgb24, rgb24_to_framebuffer functions from your previous code here */
/* --- end of repeated functions --- */

int main() {
    char input;
    int fb_fd = -1;
    struct fb_fix_screeninfo finfo;
    struct fb_var_screeninfo vinfo;
    long screensize;
    unsigned char *fbmem = NULL;
    FILE *ffmpeg = NULL;

    // Init camera
    pioInit();
    ArduCAM_CS_init(CAM_CS1, -1, -1, -1);
    sccb_bus_init();
    spiInit(4000000, 0);
    Arducam_bus_detect(CAM_CS1, -1, -1, -1);
    resetFirmware(CAM_CS1, -1, -1, -1);
    ArduCAM_Init(sensor_model);

    // Initialize intelligence module (point to cascade dir; adjust as needed)
    if (initialize_intelligence("/usr/share/opencv4/haarcascades/") != 0) {
        // try without dir - but warn
        fprintf(stderr, "Warning: intelligence init failed with provided path. Ensure OpenCV haar cascades are installed.\n");
        // We continue but intelligence will not work until proper cascades are available
    }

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
    else if (input == 'r') {
        int recording = 0;
        printf("Press 'c' to start recording, 'e' to stop.\n");
        while (1) {
            if (kbhit()) {
                char ch = getchar();
                if (ch == 'c' && !recording) {
                    ffmpeg = popen("ffmpeg -y -f mjpeg -r 10 -i - -c:v libx264 -pix_fmt yuv420p output.mp4", "w");
                    if (!ffmpeg) { perror("ffmpeg"); return 1; }
                    recording = 1;
                    printf("Recording started...\n");
                } else if (ch == 'e' && recording) {
                    pclose(ffmpeg); ffmpeg = NULL; recording = 0;
                    printf("Recording stopped. Saved output.mp4\n");
                }
            }
            if (recording && ffmpeg) {
                singleCapture(CAM_CS1);
                fwrite(readbuf, 1, length, ffmpeg);
                fflush(ffmpeg);
                usleep(100000);
            } else usleep(100000);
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

                // Call intelligence analyzer
                IntelResult res;
                int rc = analyze_frame_rgb24(scaled, vinfo.xres, vinfo.yres, &res);
                if (rc == 0) {
                    // Print heuristics to stdout. You can replace with overlay drawing to framebuffer.
                    if (res.drowsy) printf("[ALERT] Drowsiness detected (eyes closed). eye_ratio=%.3f\n", res.eye_ratio);
                    if (res.yawning)  printf("[ALERT] Yawning detected. mouth_ratio=%.3f\n", res.mouth_ratio);
                    if (res.looking_away) printf("[INFO] Looking away / turned head.\n");
                    if (res.head_down) printf("[INFO] Head down detected.\n");
                    if (res.phone_use) printf("[INFO] Phone-use heuristic detected (high false-pos).\n");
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
