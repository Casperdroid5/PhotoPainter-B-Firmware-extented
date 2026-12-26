#ifndef GUI_IMAGE_PROBE_H
#define GUI_IMAGE_PROBE_H
#include <stdint.h>
#include <stdbool.h>
#include "ff.h"
typedef struct { uint32_t width,height; uint8_t orientation; } GUI_ImageInfo;
bool GUI_ImageProbe(const char *path,GUI_ImageInfo *info);
/* Read JPEG frame dimensions and EXIF orientation from a currently open file.
 * Always leaves the position unspecified; decoder seeks back to zero. */
bool GUI_ProbeJpeg(FIL *f,GUI_ImageInfo *info);
static inline bool GUI_ImagePortrait(const GUI_ImageInfo *i){
    return i->orientation>=5 ? i->width>i->height : i->height>i->width;
}
#endif
