#include <stdlib.h>
#include <stdio.h>
#include "ArduCAM.h"
#include "sccb_bus.h"
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <termios.h>

extern char readbuf[JPEG_BUF_SIZE];  // Provided by ArduCAM lib
unsigned char mode = 0;
int length = 0;

// Intelligence Support
#ifdef __cplusplus
extern "C" {
#endif
void intelligenceSupport(unsigned char *frameData, int frameLength);
#ifdef __cplusplus
}
#endif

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
    length = 0;
    FILE *ffmpeg = NULL;
    FILE *ffplay = NULL;
    int recording = 0;
    int img_idx = 0;

    // Camera init
    pioInit();
    ArduCAM_CS_init(CAM_CS1, -1, -1, -1);
    sccb_bus_init();
    spiInit(4000000, 0); // 4 MHz
    Arducam_bus_detect(CAM_CS1, -1, -1, -1);
    resetFirmware(CAM_CS1, -1, -1, -1);
    ArduCAM_Init(sensor_model);

    // User instructions
    printf("Live video preview started.\n");
    printf("Controls:\n");
    printf("  i - Capture image\n");
    printf("  v - Start video recording\n");
    printf("  e - Stop video recording\n");
    printf("  q - Quit\n");

    // Start live preview window
    ffplay = popen("ffplay -fflags nobuffer -f mjpeg -i -", "w");
    if (!ffplay) {
        perror("Failed to start ffplay");
        return 1;
    }

    // Main loop
    while (1) {
        if (kbhit()) {
            char ch = getchar();
            if (ch == 'i') {
                // Image capture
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
            } else if (ch == 'v' && !recording) {
                ffmpeg = popen("ffmpeg -y -f mjpeg -r 10 -i - -c:v libx264 -pix_fmt yuv420p output.mp4", "w");
                if (!ffmpeg) {
                    perror("Failed to start ffmpeg");
                    return 1;
                }
                recording = 1;
                printf("Recording started...\n");
            } else if (ch == 'e' && recording) {
                pclose(ffmpeg);
                ffmpeg = NULL;
                recording = 0;
                printf("Recording stopped. Saved to output.mp4\n");
            } else if (ch == 'q') {
                if (recording && ffmpeg) {
                    pclose(ffmpeg);
                }
                if (ffplay) {
                    pclose(ffplay);
                }
                printf("Exiting...\n");
                break;
            }
        }

        // Frame capture
        singleCapture(CAM_CS1);

        // Call Intelligence Support
        intelligenceSupport((unsigned char *)readbuf, length);

        // Live preview
        if (ffplay) {
            fwrite(readbuf, 1, length, ffplay);
            fflush(ffplay);
        }

        // Video recording
        if (recording && ffmpeg) {
            fwrite(readbuf, 1, length, ffmpeg);
            fflush(ffmpeg);
        }

        usleep(100000); // ~10 FPS
    }

    return 0;
}
