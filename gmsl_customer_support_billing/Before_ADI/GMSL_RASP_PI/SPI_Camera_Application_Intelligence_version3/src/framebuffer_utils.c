#include "framebuffer_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>

// Convert JPEG → RGB24
unsigned char* jpeg_to_rgb24(unsigned char* jpeg_data, unsigned int jpeg_size,
                             int* width, int* height) {
    struct jpeg_decompress_struct cinfo;
    struct jpeg_error_mgr jerr;

    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);

    jpeg_mem_src(&cinfo, jpeg_data, jpeg_size);
    jpeg_read_header(&cinfo, TRUE);
    jpeg_start_decompress(&cinfo);

    *width = cinfo.output_width;
    *height = cinfo.output_height;

    int row_stride = cinfo.output_width * cinfo.output_components;
    unsigned char* buffer = (unsigned char*)malloc(cinfo.output_height * row_stride);

    while (cinfo.output_scanline < cinfo.output_height) {
        unsigned char* rowptr = buffer + cinfo.output_scanline * row_stride;
        jpeg_read_scanlines(&cinfo, &rowptr, 1);
    }

    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);

    return buffer;
}

// Nearest-neighbor scaling
void scale_nn_rgb24(unsigned char* src, int src_w, int src_h,
                    unsigned char* dst, int dst_w, int dst_h) {
    int x_ratio = (int)((src_w << 16) / dst_w) + 1;
    int y_ratio = (int)((src_h << 16) / dst_h) + 1;

    for (int y = 0; y < dst_h; y++) {
        for (int x = 0; x < dst_w; x++) {
            int src_x = (x * x_ratio) >> 16;
            int src_y = (y * y_ratio) >> 16;

            unsigned char* src_pixel = src + (src_y * src_w + src_x) * 3;
            unsigned char* dst_pixel = dst + (y * dst_w + x) * 3;

            dst_pixel[0] = src_pixel[0];
            dst_pixel[1] = src_pixel[1];
            dst_pixel[2] = src_pixel[2];
        }
    }
}

// Copy RGB24 → framebuffer
void rgb24_to_framebuffer(unsigned char* rgb, unsigned char* fbmem,
                          int width, int height, int bpp) {
    int line_size = width * (bpp / 8);
    for (int y = 0; y < height; y++) {
        memcpy(fbmem + y * line_size, rgb + y * width * 3, width * 3);
    }
}
