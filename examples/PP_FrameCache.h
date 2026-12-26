#ifndef PP_FRAME_CACHE_H
#define PP_FRAME_CACHE_H
#include "PP_Settings.h"
#define PP_FRAME_BYTES (800u*480u/2u)
typedef struct {
    char path[48];
    uint64_t signature;
    bool valid;
} PP_FrameCache;
/* Call only while SD is mounted and USB MSC is inactive. */
bool PP_FrameCachePrepare(PP_FrameCache *c,const char *path,const char *second,
                          bool portrait,const PP_Settings *s);
/* Fast header/size check for bulk preparation, without reading the full payload. */
bool PP_FrameCacheIsCurrent(const PP_FrameCache *c);
bool PP_FrameCacheLoad(const PP_FrameCache *c,uint8_t *frame,uint16_t *rotation);
bool PP_FrameCacheStore(const PP_FrameCache *c,const uint8_t *frame,uint16_t rotation);
#endif
