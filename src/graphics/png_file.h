#ifndef GRAPHICS_PNG_FILE_H
#define GRAPHICS_PNG_FILE_H

/**
 * @file
 * Writes a PNG picture a few rows at a time, so that it need not fit in memory.
 */

#include <stdint.h>
#include <stdio.h>

typedef struct png_file png_file;

/**
 * Starts a picture in a file that is open for writing.
 * @param alpha Whether the rows have opacity: 4 bytes to a pixel instead of 3
 * @return The picture, or 0 if that failed
 */
png_file *png_file_begin(FILE *fp, int width, int height, int alpha);

/** Adds rows; returns 0 if they could not be written (such as when the disk is full) */
int png_file_write(png_file *png, const uint8_t *rows, int count);

/**
 * Completes the picture and frees it; the file stays open.
 * @param complete Whether all rows were written, else the picture is just dropped
 * @return Whether the file has a good picture
 */
int png_file_end(png_file *png, int complete);

#endif // GRAPHICS_PNG_FILE_H
