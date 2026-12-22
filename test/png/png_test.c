// Writes pictures with the trimmed PNG library in ext/png, as Android and Windows do: it lacks much
// of what the system's library has, which other builds use, and fails when asked for that.
#include "graphics/png_file.h"

#include "png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIDTH 700
#define HEIGHT 600
#define STRIP 256

static int failures;

static void check(int ok, const char *what, int alpha)
{
    printf("  %s %s%s\n", ok ? "ok  " : "FAIL", what, alpha ? " (with opacity)" : "");
    failures += !ok;
}

static unsigned int number(const uint8_t *p)
{
    return (unsigned int) p[0] << 24 | (unsigned int) p[1] << 16 | (unsigned int) p[2] << 8 | p[3];
}

static void check_picture(int alpha)
{
    const int bytes = alpha ? 4 : 3;
    uint8_t *rows = malloc((size_t) WIDTH * HEIGHT * bytes);
    for (int i = 0; i < WIDTH * HEIGHT * bytes; i++) {
        rows[i] = (uint8_t) (i / bytes % WIDTH ^ i / (WIDTH * bytes));
    }
    FILE *fp = tmpfile();
    png_file *png = png_file_begin(fp, WIDTH, HEIGHT, alpha);
    check(png != 0, "a picture is started", alpha);
    if (png) {
        int ok = 1;
        for (int y = 0; y < HEIGHT; y += STRIP) {
            int count = HEIGHT - y < STRIP ? HEIGHT - y : STRIP;
            ok = ok && png_file_write(png, &rows[(size_t) y * WIDTH * bytes], count);
        }
        check(ok, "its rows are written", alpha);
        check(png_file_end(png, 1), "it is completed", alpha);
        long size = ftell(fp);
        uint8_t *file = malloc(size > 0 ? (size_t) size : 1);
        rewind(fp);
        int complete = size > 45 && fread(file, 1, (size_t) size, fp) == (size_t) size;
        check(complete && !memcmp(file, "\x89PNG\r\n\x1a\n", 8) && number(&file[16]) == WIDTH &&
            number(&file[20]) == HEIGHT && file[25] == (alpha ? 6 : 2), "the file has its size and kind", alpha);
        check(complete && !memcmp(&file[size - 8], "IEND", 4), "the file has its end", alpha);
        free(file);
    }
    fclose(fp);
    free(rows);
}

int main(void)
{
#ifdef PNG_WRITE_FILTER_SUPPORTED
    check(0, "this is the trimmed library", 0);
#endif
    check_picture(0);
    check_picture(1);
    return failures ? 1 : 0;
}
