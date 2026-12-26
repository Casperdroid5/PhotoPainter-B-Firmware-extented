#include "PP_BulkCache.h"
#include "PP_Slides.h"
#include "run_File.h"
#include "ff.h"
#include "hardware/watchdog.h"
#include <stdio.h>
#include <string.h>

static void report(const PP_BulkCache *b,unsigned total,const char *state){
    printf("[PRECACHE] %s: %lu/%u, saved %lu, existing %lu, skipped %lu\r\n",
           state,(unsigned long)b->visited,total,(unsigned long)b->created,
           (unsigned long)b->hits,(unsigned long)b->skipped);
}
bool PP_BulkCacheStep(PP_BulkCache *b,const PP_Settings *s,const char *list,
                     unsigned total,GUI_RenderGuard continue_usb){
    if(b->done||!s->image_cache||!s->precache_usb||!total||
       !continue_usb||!continue_usb())return false;
    if(!b->started){b->started=true;report(b,total,"starting on USB power");}
    bool progressed=false;
    GUI_RenderSetGuard(continue_usb);
    run_mount();
    if(!GUI_RenderContinue())goto cleanup;
    FIL f;
    if(f_open(&f,list,FA_READ)!=FR_OK){b->done=true;report(b,total,"list open failed");goto cleanup;}
    char line[PP_SLIDE_LINE_MAX]={0};
    char first[PP_SLIDE_PATH_MAX],second[PP_SLIDE_PATH_MAX];
    bool portrait=false;
    if(b->offset>f_size(&f)||f_lseek(&f,b->offset)!=FR_OK){
        f_close(&f);b->done=true;report(b,total,"list seek failed");goto cleanup;
    }
    if(f_eof(&f)){
        f_close(&f);b->done=true;report(b,total,"complete");goto cleanup;
    }
    if(!f_gets(line,sizeof line,&f)){
        bool eof=f_eof(&f)&&!f_error(&f);
        f_close(&f);b->done=true;report(b,total,eof?"complete":"list read failed");goto cleanup;
    }
    bool valid=true;
    // A corrupt overlong line must not be interpreted as several photos.
    if(!strchr(line,'\n')&&!f_eof(&f)){
        valid=false;
        while(!f_eof(&f)&&GUI_RenderContinue()&&f_gets(line,sizeof line,&f)){
            watchdog_update();if(strchr(line,'\n'))break;
        }
    }
    bool read_ok=!f_error(&f);
    uint32_t next=(uint32_t)f_tell(&f);
    if(f_close(&f)!=FR_OK)read_ok=false;
    if(!GUI_RenderContinue())goto cleanup;
    if(!read_ok||next<=b->offset){b->done=true;report(b,total,"list read failed");goto cleanup;}
    PP_CacheSlideResult result=PP_CACHE_BAD_IMAGE;
    if(valid&&PP_SlideParse(line,first,second,&portrait))
        result=EPD_7in3e_cache_slide(first,second,portrait);
    if(result==PP_CACHE_PAUSED)goto cleanup;
    if(result==PP_CACHE_IO_ERROR){
        // Avoid thousands of repeated write attempts on full/broken media.
        b->done=true;report(b,total,"stopped (cache I/O or RAM error)");goto cleanup;
    }
    b->offset=next;b->visited++;progressed=true;
    if(result==PP_CACHE_HIT)b->hits++;
    else if(result==PP_CACHE_CREATED)b->created++;
    else b->skipped++;
    if(result!=PP_CACHE_HIT||b->visited%50==0)report(b,total,"progress");
cleanup:
    run_unmount();
    GUI_RenderSetGuard(NULL);
    watchdog_update();
    return progressed;
}
