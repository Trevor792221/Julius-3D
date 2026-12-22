#ifndef PLATFORM_ANDROID_H
#define PLATFORM_ANDROID_H

#ifdef __ANDROID__

#include <stdint.h>

const char *android_show_c3_path_dialog(int again);
float android_get_screen_density(void);
int android_get_file_descriptor(const char *filename, const char *mode);
int android_set_base_path(const char *path);
int android_get_directory_contents(const char *dir, int type, const char *extension, int (*callback)(const char *));
int android_remove_file(const char *filename);

/** Starts a new picture in the device's gallery; returns its file descriptor or 0 */
int android_gallery_open(const char *filename);
/** Shows the picture in the gallery, or removes it; returns whether it is there now */
int android_gallery_finish(int keep);
void android_gallery_share(void);

#define PLATFORM_USE_VIRTUAL_KEYBOARD
void platform_show_virtual_keyboard(void);
void platform_hide_virtual_keyboard(void);

#endif // __ANDROID__
#endif // PLATFORM_ANDROID_H
