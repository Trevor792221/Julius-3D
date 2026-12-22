#ifndef GAME_GALLERY_H
#define GAME_GALLERY_H

/**
 * @file
 * Where big screenshots go: the device's gallery of pictures where there is one, else the game's folder.
 */

#include <stdio.h>

/**
 * Creates a new picture
 * @param filename Name for the picture, with its extension
 * @return File to write to, or 0 if that failed. End with gallery_close()
 */
FILE *gallery_create(const char *filename);

/**
 * Closes the picture
 * @param keep Whether it is good, else it is removed
 * @return Whether it was saved
 */
int gallery_close(FILE *fp, int keep);

/** Where the last picture was saved, for telling the player */
const char *gallery_place(void);

/** Whether the last picture can be sent to other apps */
int gallery_can_share(void);
void gallery_share(void);

#endif // GAME_GALLERY_H
