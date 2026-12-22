#include "png_file.h"

#include "png.h"

#include <setjmp.h>
#include <stdlib.h>

struct png_file {
    FILE *fp;
    png_structp png_ptr;
    png_infop info_ptr;
    size_t row_size;
};

static void free_png(png_file *png)
{
    if (png->png_ptr) {
        png_destroy_write_struct(&png->png_ptr, &png->info_ptr);
    }
    free(png);
}

static int write_header(png_file *png, int width, int height, int alpha)
{
    if (setjmp(png_jmpbuf(png->png_ptr))) {
        return 0;
    }
    png_init_io(png->png_ptr, png->fp);
    // big pictures: quick to write, and still about half the size of the bare pixels
    png_set_compression_level(png->png_ptr, 3);
#ifdef PNG_WRITE_FILTER_SUPPORTED
    // not in the trimmed library in ext/png, which Android and Windows use: to ask for it there is an error
    png_set_filter(png->png_ptr, PNG_FILTER_TYPE_BASE, PNG_FILTER_SUB | PNG_FILTER_UP | PNG_FILTER_PAETH);
#endif
    png_set_IHDR(png->png_ptr, png->info_ptr, width, height, 8, alpha ? PNG_COLOR_TYPE_RGB_ALPHA : PNG_COLOR_TYPE_RGB,
        PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png->png_ptr, png->info_ptr);
    return 1;
}

png_file *png_file_begin(FILE *fp, int width, int height, int alpha)
{
    png_file *png = calloc(1, sizeof(png_file));
    if (!png) {
        return 0;
    }
    png->fp = fp;
    png->row_size = (size_t) width * (alpha ? 4 : 3);
    png->png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
    png->info_ptr = png->png_ptr ? png_create_info_struct(png->png_ptr) : 0;
    if (!png->info_ptr || !write_header(png, width, height, alpha)) {
        free_png(png);
        return 0;
    }
    return png;
}

int png_file_write(png_file *png, const uint8_t *rows, int count)
{
    if (setjmp(png_jmpbuf(png->png_ptr))) {
        return 0;
    }
    for (int y = 0; y < count; y++) {
        png_write_row(png->png_ptr, (png_bytep) (rows + y * png->row_size));
    }
    return 1;
}

int png_file_end(png_file *png, int complete)
{
    volatile int ok = 0;
    if (complete && !setjmp(png_jmpbuf(png->png_ptr))) {
        png_write_end(png->png_ptr, png->info_ptr);
        ok = fflush(png->fp) == 0;
    }
    free_png(png);
    return ok;
}
