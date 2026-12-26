#ifndef PP_BULK_CACHE_H
#define PP_BULK_CACHE_H
#include <stdint.h>
#include <stdbool.h>
#include "PP_Settings.h"
#include "GUI_RenderControl.h"
typedef enum {
    PP_CACHE_HIT, PP_CACHE_CREATED, PP_CACHE_BAD_IMAGE,
    PP_CACHE_PAUSED, PP_CACHE_IO_ERROR
} PP_CacheSlideResult;
typedef struct {
    uint32_t offset,visited,hits,created,skipped;
    bool started,done;
} PP_BulkCache;
/* One slide, synchronous; SD is already mounted. No panel I/O. */
PP_CacheSlideResult EPD_7in3e_cache_slide(const char *path,const char *second,bool portrait);
/* One list entry per call. Returns true if work progressed.
 * Never changes the slideshow index; all files closed before returning.
 * A paused entry is retried, completed cache files survive reboot. */
bool PP_BulkCacheStep(PP_BulkCache *b,const PP_Settings *s,const char *list,
                     unsigned total,GUI_RenderGuard continue_usb);
#endif
