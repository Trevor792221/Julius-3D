#include "game/gallery.h"

#include "core/file.h"
#include "platform/android/android.h"

#include <string.h>

static struct {
    char filename[FILE_NAME_MAX];
    int in_gallery;
    int saved;
} data;

FILE *gallery_create(const char *filename)
{
    strncpy(data.filename, filename, FILE_NAME_MAX - 1);
    data.saved = 0;
    data.in_gallery = 0;
#ifdef __ANDROID__
    int fd = android_gallery_open(filename);
    if (fd) {
        FILE *fp = fdopen(fd, "wb");
        if (fp) {
            data.in_gallery = 1;
            return fp;
        }
        android_gallery_finish(0);
    }
#endif
    return file_open(filename, "wb");
}

int gallery_close(FILE *fp, int keep)
{
    int ok = file_close(fp) == 0 && keep;
#ifdef __ANDROID__
    if (data.in_gallery) {
        data.saved = android_gallery_finish(ok);
        return data.saved;
    }
#endif
    if (!ok) {
        file_remove(data.filename);
    }
    data.saved = ok;
    return ok;
}

const char *gallery_place(void)
{
    return data.in_gallery ? "In the gallery, under Pictures / Caesar 3" : "In the game's folder";
}

int gallery_can_share(void)
{
    return data.saved && data.in_gallery;
}

void gallery_share(void)
{
#ifdef __ANDROID__
    android_gallery_share();
#endif
}
