// ArducamDSI_DRM.c - SPI capture → decode → scale → DRM display
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <stdint.h>
#include <errno.h>
#include <sys/mman.h>

#include <jpeglib.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include "ArduCAM.h"
#include "sccb_bus.h"

extern char readbuf[JPEG_BUF_SIZE];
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

// ---------- DRM setup ----------
typedef struct {
    int fd;
    uint32_t crtc_id;
    uint32_t conn_id;
    uint32_t fb_id;
    uint32_t width, height;
    uint32_t pitch;
    void *map;
    uint32_t handle;
} drm_info;

int drm_init(drm_info *drm) {
    drmModeRes *res;
    drmModeConnector *conn = NULL;
    drmModeEncoder *enc = NULL;

    drm->fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (drm->fd < 0) { perror("DRM open"); return -1; }

    res = drmModeGetResources(drm->fd);
    for(int i = 0; i < res->count_connectors; i++) {
        conn = drmModeGetConnector(drm->fd, res->connectors[i]);
        if(conn->connection == DRM_MODE_CONNECTED) break;
        drmModeFreeConnector(conn);
        conn = NULL;
    }
    if(!conn) { printf("No connected connector!\n"); return -1; }

    enc = drmModeGetEncoder(drm->fd, conn->encoder_id);
    drm->crtc_id = enc->crtc_id;
    drm->conn_id = conn->connector_id;
    drm->width = conn->modes[0].hdisplay;
    drm->height = conn->modes[0].vdisplay;

    // Create dumb buffer
    struct drm_mode_create_dumb create = {0};
    create.width = drm->width;
    create.height = drm->height;
    create.bpp = 32;
    ioctl(drm->fd, DRM_IOCTL_MODE_CREATE_DUMB, &create);

    drm->handle = create.handle;
    drm->pitch = create.pitch;

    struct drm_mode_map_dumb map_req = {0};
    map_req.handle = drm->handle;
    ioctl(drm->fd, DRM_IOCTL_MODE_MAP_DUMB, &map_req);
    drm->map = mmap(0, create.size, PROT_READ | PROT_WRITE, MAP_SHARED, drm->fd, map_req.offset);

    struct drm_mode_fb_cmd fb = {0};
    fb.width = drm->width;
    fb.height = drm->height;
    fb.pitch = drm->pitch;
    fb.bpp = 32;
    fb.handle = drm->handle;
    ioctl(drm->fd, DRM_IOCTL_MODE_ADDFB, &fb);
    drm->fb_id = fb.fb_id;

    // Set mode
    struct drm_mode_crtc_set crtc_set = {0};
    drmModeSetCrtc(drm->fd, drm->crtc_id, drm->fb_id, 0, 0, &drm->conn_id, 1, &conn->modes[0]);

    drmModeFreeEncoder(enc);
    drmModeFreeConnector(conn);
    drmModeFreeResources(res);
    return 0;
}

// ---------- Render RGB24 → DRM buffer ----------
void rgb24_to_drm(const unsigned char *rgb24, drm_info *drm) {
    uint32_t *dst = (uint32_t *)drm->map;
    for(int y=0; y<drm->height; y++) {
        for(int x=0; x<drm->width; x++) {
            int i = (y*drm->width + x);
            const unsigned char *src = rgb24 + i*3;
            dst[i] = (src[0]<<16)|(src[1]<<8)|src[2];
        }
    }
}

// ---------- main ----------
int main() {
    int length = 0;
    char input;
    drm_info drm;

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

    if(input == 'i') {
        int img_idx=0; char filename[64];
        printf("Press 'c' to capture still images.\n");
        while(1) {
            if(kbhit() && getchar()=='c') {
                singleCapture(CAM_CS1);
                snprintf(filename,sizeof(filename),"image_%03d.jpg",img_idx++);
                FILE *fp=fopen(filename,"wb");
                if(fp) { fwrite(readbuf,1,length,fp); fclose(fp); printf("Saved %s\n",filename);}
            }
            usleep(100000);
        }
    } else if(input == 'r') {
        int recording=0;
        FILE *ffmpeg=NULL;
        printf("Press 'c' to start recording, 'e' to stop.\n");
        while(1) {
            if(kbhit()) {
                char ch=getchar();
                if(ch=='c' && !recording) {
                    ffmpeg = popen("ffmpeg -y -f mjpeg -r 10 -i - -c:v libx264 -pix_fmt yuv420p output.mp4","w");
                    if(!ffmpeg){perror("ffmpeg"); return 1;}
                    recording=1; printf("Recording started...\n");
                } else if(ch=='e' && recording) {
                    pclose(ffmpeg); ffmpeg=NULL; recording=0;
                    printf("Recording stopped.\n");
                }
            }
            if(recording && ffmpeg) {
                singleCapture(CAM_CS1);
                fwrite(readbuf,1,length,ffmpeg); fflush(ffmpeg);
                usleep(100000);
            } else usleep(100000);
        }
    } else if(input == 'l') {
        if(drm_init(&drm) < 0){ printf("DRM init failed!\n"); return 1;}
        printf("Live streaming via DRM started...\n");

        unsigned char *decoded=NULL, *scaled=NULL;
        int cam_w=0, cam_h=0;

        while(1) {
            if(kbhit() && getchar()=='e') break;

            singleCapture(CAM_CS1);
            decoded = jpeg_to_rgb24((unsigned char*)readbuf,(unsigned int)length,&cam_w,&cam_h);
            if(!decoded) continue;

            scaled = malloc(drm.width*drm.height*3);
            if(!scaled){ free(decoded); continue;}

            scale_nn_rgb24(decoded, cam_w, cam_h, scaled, drm.width, drm.height);
            rgb24_to_drm(scaled, &drm);

            free(decoded); free(scaled);
            usleep(50000);
        }
    }
    return 0;
}
