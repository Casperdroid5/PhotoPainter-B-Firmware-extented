/* Disposable on-disk native panel cache. Never edits the original images.
 * Version bump required whenever pixel output changes. No extra framebuffer.
 * Cache is optional: every I/O/validation failure falls back to normal render.
 */
#include "PP_FrameCache.h"
#include "GUI_RenderControl.h"
#include "PP_SlideCache.h"
#include "ff.h"
#include "hardware/watchdog.h"
#include <stdio.h>
#include <string.h>
#define FRAME_CACHE_VERSION 0x50463703u
#define BLOCK 4096u
#define CACHE_DIR "0:/cache"
#define CACHE_TEMP CACHE_DIR "/writing.tmp"
typedef struct {
    uint64_t signature;
    uint32_t version,checksum,size,rotation;
} Header;
_Static_assert(sizeof(Header)==24,"cache header");
static uint64_t add(uint64_t h,uint32_t n){return PP_HashBytes(h,&n,sizeof n);}
static bool metadata(uint64_t *h,const char *path){
    FILINFO info;
    if(f_stat(path,&info)!=FR_OK || (info.fattrib&AM_DIR))return false;
    *h=PP_HashBytes(*h,path,strlen(path)+1);
    *h=add(*h,(uint32_t)info.fsize);
    *h=add(*h,((uint32_t)info.fdate<<16)|info.ftime);
    return true;
}
bool PP_FrameCachePrepare(PP_FrameCache *c,const char *path,const char *second,
                          bool portrait,const PP_Settings *s){
    memset(c,0,sizeof *c);
    if(!s->image_cache||!path||!*path)return false;
    if(!portrait||!second)second="";
    uint64_t key=PP_HashBytes(PP_HASH_INIT,path,strlen(path)+1);
    key=PP_HashBytes(key,second,strlen(second)+1);
    key=add(key,portrait);
    uint64_t h=add(key,FRAME_CACHE_VERSION);
    if(!metadata(&h,path)||(*second&&!metadata(&h,second)))return false;
    h=add(h,s->fit);h=add(h,s->black_background);h=add(h,s->portrait_mode);
    h=add(h,s->portrait_divider);h=add(h,s->portrait_divider_black);
    h=add(h,s->ink.saturation);h=add(h,s->ink.contrast);h=add(h,s->ink.brightness);
    h=add(h,s->ink.dither_strength);h=add(h,s->ink.sharpness);
    h=add(h,s->ink.auto_enhance);h=add(h,s->ink.detect_preprocessed);
    snprintf(c->path,sizeof c->path,CACHE_DIR "/%016llx.bin",(unsigned long long)key);
    c->signature=h;c->valid=true;return true;
}
static uint32_t checksum(uint32_t h,const uint8_t *p,size_t n){
    while(n--){h^=*p++;h*=16777619u;}
    return h;
}
static bool read_header(FIL *f,const PP_FrameCache *c,Header *hd){
    UINT n;
    return f_size(f)==sizeof *hd+PP_FRAME_BYTES&&
        f_lseek(f,PP_FRAME_BYTES)==FR_OK&&f_read(f,hd,sizeof *hd,&n)==FR_OK&&n==sizeof *hd&&
        hd->version==FRAME_CACHE_VERSION&&hd->signature==c->signature&&
        hd->size==PP_FRAME_BYTES&&(hd->rotation==0||hd->rotation==90);
}
bool PP_FrameCacheIsCurrent(const PP_FrameCache *c){
    if(!c->valid)return false;
    FIL f;
    if(f_open(&f,c->path,FA_READ)!=FR_OK)return false;
    Header hd;
    bool ok=read_header(&f,c,&hd);
    f_close(&f);return ok;
}
bool PP_FrameCacheLoad(const PP_FrameCache *c,uint8_t *frame,uint16_t *rotation){
    if(!c->valid)return false;
    FIL f;
    if(f_open(&f,c->path,FA_READ)!=FR_OK)return false;
    Header hd;UINT n;
    bool ok=read_header(&f,c,&hd)&&f_lseek(&f,0)==FR_OK;
    uint32_t sum=ok?checksum(2166136261u,(const uint8_t*)&hd.rotation,sizeof hd.rotation):0;
    for(unsigned off=0;ok&&off<PP_FRAME_BYTES;off+=BLOCK){
        unsigned chunk=PP_FRAME_BYTES-off<BLOCK?PP_FRAME_BYTES-off:BLOCK;
        ok=f_read(&f,frame+off,chunk,&n)==FR_OK&&n==chunk;
        if(ok)sum=checksum(sum,frame+off,chunk);
        watchdog_update();
    }
    ok=ok&&sum==hd.checksum;
    f_close(&f);
    if(ok)*rotation=(uint16_t)hd.rotation;
    return ok;
}
bool PP_FrameCacheStore(const PP_FrameCache *c,const uint8_t *frame,uint16_t rotation){
    if(!c->valid||(rotation!=0&&rotation!=90)||!GUI_RenderContinue())return false;
    FRESULT fr=f_mkdir(CACHE_DIR);
    if(fr!=FR_OK&&fr!=FR_EXIST)return false;
    Header hd={c->signature,FRAME_CACHE_VERSION,2166136261u,PP_FRAME_BYTES,rotation};
    hd.checksum=checksum(hd.checksum,(const uint8_t*)&hd.rotation,sizeof hd.rotation);
    for(unsigned off=0;off<PP_FRAME_BYTES;off+=BLOCK){
        unsigned n=PP_FRAME_BYTES-off<BLOCK?PP_FRAME_BYTES-off:BLOCK;
        hd.checksum=checksum(hd.checksum,frame+off,n);watchdog_update();
    }
    if(!GUI_RenderContinue())return false;
    FIL f;UINT n;
    if(f_open(&f,CACHE_TEMP,FA_CREATE_ALWAYS|FA_WRITE)!=FR_OK)return false;
    bool ok=true;
    for(unsigned off=0;ok&&off<PP_FRAME_BYTES;off+=BLOCK){
        unsigned chunk=PP_FRAME_BYTES-off<BLOCK?PP_FRAME_BYTES-off:BLOCK;
        ok=f_write(&f,frame+off,chunk,&n)==FR_OK&&n==chunk;
        (void)GUI_RenderContinue(); /* latch events; finish the SD transaction safely */
        watchdog_update();
    }
    if(ok)ok=f_write(&f,&hd,sizeof hd,&n)==FR_OK&&n==sizeof hd;
    if(ok)ok=f_sync(&f)==FR_OK;
    if(f_close(&f)!=FR_OK)ok=false;
    if(ok){
        fr=f_unlink(c->path);
        ok=(fr==FR_OK||fr==FR_NO_FILE)&&f_rename(CACHE_TEMP,c->path)==FR_OK;
    }
    if(!ok)f_unlink(CACHE_TEMP);
    return ok;
}
