// ArducamDemo.c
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
unsigned char mode = 0;

// ---------- kbhit ----------
int kbhit(void) {
    struct termios oldt, newt;
    int ch, oldf;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);
    ch = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);
    if (ch != EOF) { ungetc(ch, stdin); return 1; }
    return 0;
}

// ---------- main ----------
int main() {
    length = 0;
    pioInit();
    ArduCAM_CS_init(CAM_CS1,-1,-1,-1);
    sccb_bus_init();
    spiInit(4000000,0);
    Arducam_bus_detect(CAM_CS1,-1,-1,-1);
    resetFirmware(CAM_CS1,-1,-1,-1);
    ArduCAM_Init(sensor_model);

    fprintf(stderr, "Streaming MJPEG to stdout. Press Ctrl+C to stop.\n");

    while (1) {
        singleCapture(CAM_CS1);
        if (length > 0) {
            fwrite(readbuf, 1, length, stdout);
            fflush(stdout);
        }
        usleep(66666); // ~15 fps
    }

    return 0;
}
