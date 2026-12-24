// ArducamDemo_Live_stream.c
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
   // number of bytes in readbuf after singleCapture()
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

// ---------- JPEG decode ----------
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

    buffer = (*cinfo.mem->alloc_sarray)((j_common_ptr)&cinfo, JPOOL_IMAGE, row_stride, 1);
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

// ---------- Scale NN ----------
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
            unsigned char r = rgb24[i*3+0];
            unsigned char g = rgb24[i*3+1];
            unsigned char b = rgb24[i*3+2];
            dst[i] = (r<<16) | (g<<8) | b;
        }
    } else if (fb_bpp == 24) {
        memcpy(fbmem, rgb24, pixels*3);
    } else if (fb_bpp == 16) {
        uint16_t *dst = (uint16_t *)fbmem;
        for (int i = 0; i < pixels; ++i) {
            uint8_t r = rgb24[i*3+0]>>3;
            uint8_t g = rgb24[i*3+1]>>2;
            uint8_t b = rgb24[i*3+2]>>3;
            dst[i] = (r<<11)|(g<<5)|b;
        }
    }
}

// ---------- main ----------
int main() {
    length = 0;
    char input;
    pioInit();
    ArduCAM_CS_init(CAM_CS1,-1,-1,-1);
    sccb_bus_init();
    spiInit(4000000,0);
    Arducam_bus_detect(CAM_CS1,-1,-1,-1);
    resetFirmware(CAM_CS1,-1,-1,-1);
    ArduCAM_Init(sensor_model);

    printf("Select mode: image (i), video (v), live (l): ");
    input = getchar(); getchar();

    if (input=='i') {
        mode=1; printf("Image mode: press c to capture\n");
        int idx=0; char fname[64];
        while(1) {
            if(kbhit() && getchar()=='c') {
                singleCapture(CAM_CS1);
                snprintf(fname,sizeof(fname),"img_%03d.jpg",idx++);
                FILE *fp=fopen(fname,"wb");
                if(fp){ fwrite(readbuf,1,length,fp); fclose(fp); printf("Saved %s\n",fname);}
            }
            usleep(100000);
        }
    }
    else if (input=='v') {
        mode=2; printf("Video mode: press c to start, e to end\n");
        int recording=0; FILE *ffmpeg=NULL;
        while(1){
            if(kbhit()){
                char ch=getchar();
                if(ch=='c' && !recording){
                    ffmpeg=popen("ffmpeg -y -f mjpeg -r 10 -i - -c:v libx264 -pix_fmt yuv420p output.mp4","w");
                    if(!ffmpeg){ perror("ffmpeg"); return 1; }
                    recording=1; printf("Recording started\n");
                } else if(ch=='e' && recording){
                    pclose(ffmpeg); ffmpeg=NULL; recording=0; printf("Stopped, saved output.mp4\n");
                }
            }
            if(recording && ffmpeg){
                singleCapture(CAM_CS1);
                fwrite(readbuf,1,length,ffmpeg); fflush(ffmpeg);
                usleep(100000);
            }
        }
    }
    else if (input=='l') {
        mode=3; printf("Live mode: press c to start, e to stop\n");

        int fb_fd=open("/dev/fb0",O_RDWR);
        if(fb_fd<0){ perror("fb0"); return 1;}
        struct fb_var_screeninfo vinfo; struct fb_fix_screeninfo finfo;
        ioctl(fb_fd,FBIOGET_FSCREENINFO,&finfo);
        ioctl(fb_fd,FBIOGET_VSCREENINFO,&vinfo);
        long screensize=finfo.smem_len;
        unsigned char *fbmem=(unsigned char*)mmap(0,screensize,PROT_READ|PROT_WRITE,MAP_SHARED,fb_fd,0);
        if(fbmem==MAP_FAILED){ perror("mmap"); close(fb_fd); return 1;}

        int live=0; FILE *ffplay=NULL;
        while(1){
            if(kbhit()){
                char ch=getchar();
                if(ch=='c' && !live){
                    ffplay=popen("ffplay -f mjpeg -framerate 15 -i -","w");
                    if(!ffplay){ perror("ffplay"); return 1;}
                    live=1; printf("Live streaming started\n");
                } else if(ch=='e' && live){
                    pclose(ffplay); ffplay=NULL; live=0; printf("Stopped live\n");
                }
            }
            if(live && ffplay){
                singleCapture(CAM_CS1);
                if(length<=0) continue;

                // → ffplay preview
                fwrite(readbuf,1,length,ffplay); fflush(ffplay);

                // → framebuffer
                int cam_w=0,cam_h=0;
                unsigned char *decoded=jpeg_to_rgb24((unsigned char*)readbuf,length,&cam_w,&cam_h);
                if(!decoded) continue;
                unsigned char *scaled=malloc(vinfo.xres*vinfo.yres*3);
                if(!scaled){ free(decoded); continue; }
                scale_nn_rgb24(decoded,cam_w,cam_h,scaled,vinfo.xres,vinfo.yres);
                rgb24_to_framebuffer(scaled,fbmem,vinfo.xres,vinfo.yres,vinfo.bits_per_pixel);
                free(decoded); free(scaled);

                usleep(66666); // ~15 fps
            } else {
                usleep(100000);
            }
        }
    }
    return 0;
}
