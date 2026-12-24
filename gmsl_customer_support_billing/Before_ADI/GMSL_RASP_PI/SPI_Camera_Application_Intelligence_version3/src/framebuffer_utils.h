#ifndef FRAMEBUFFER_UTILS_H
#define FRAMEBUFFER_UTILS_H

#include <stdint.h>

// Decode JPEG buffer into RGB24
unsigned char* jpeg_to_rgb24(unsigned char* jpeg_data, unsigned int jpeg_size,
                             int* width, int* height);

// Nearest-neighbor scaling from RGB24
void scale_nn_rgb24(unsigned char* src, int src_w, int src_h,
                    unsigned char* dst, int dst_w, int dst_h);

// Write RGB24 to framebuffer
void rgb24_to_framebuffer(unsigned char* rgb, unsigned char* fbmem,
                          int width, int height, int bpp);

#endif
