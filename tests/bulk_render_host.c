/* Actual shared renderer, actual packed Paint, cache and scheduler.
 * Filesystem and physical panel are host stubs. */
#include "PP_BulkCache.h"
#include "PP_FrameCache.h"
#include "EPD_Test.h"
#include "EPD_7in3e.h"
#include "GUI_Resize.h"
#include "GUI_RenderControl.h"
#include "ff.h"
#include "GUI_Paint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
PP_Settings pp_settings={.image_cache=true,.precache_usb=true,.ink=GUI_DITHER_CONFIG_DEFAULT,.portrait_mode=PP_PORTRAIT_PAIR,.portrait_divider=2,.portrait_divider_black=true};
static uint8_t expected[PP_FRAME_BYTES],actual[PP_FRAME_BYTES];
static bool mounted,has_guard;
static unsigned display_calls,init_calls,sleep_calls,idx_calls;
static int budget=-1;
static bool guard(void){if(budget<0)return true;if(budget==0)return false;budget--;return true;}
void run_mount(void){assert(!mounted);mounted=true;}
void run_unmount(void){assert(mounted);mounted=false;}
void updatePathIndex(void){idx_calls++;}
void EPD_7IN3E_Init(void){assert(!mounted);init_calls++;}
void EPD_7IN3E_Display(uint8_t *frame){assert(!mounted);display_calls++;memcpy(actual,frame,PP_FRAME_BYTES);}
void EPD_7IN3E_Sleep(void){sleep_calls++;}
static void render_cancel(const char *path,int n){
    PP_FrameCache c;assert(PP_FrameCachePrepare(&c,path,"",false,&pp_settings));
    assert(!PP_FrameCacheIsCurrent(&c));
    budget=n;GUI_RenderSetGuard(guard);run_mount();
    assert(EPD_7in3e_cache_slide(path,"",false)==PP_CACHE_PAUSED);
    run_unmount();GUI_RenderSetGuard(NULL);budget=-1;assert(!PP_FrameCacheIsCurrent(&c));
}
int main(void){
    assert(f_mkdir("0:")==FR_OK);
    GUI_DitherSetConfig(&pp_settings.ink);GUI_ResizeSetFit(false,false);
    // Cancellation with real JPEG/PNG/BMP decoding after some processing.
    render_cancel("landscape.jpg",40);
    render_cancel("portrait.png",25);
    render_cancel("landscape.bmp",25);
    FILE *f=fopen("fileList.txt","w");assert(f);
    fputs("landscape.jpg\r\nportrait.png|portrait2.jpg\r\nlandscape.bmp\r\nbad.png\r\n",f);fclose(f);
    PP_BulkCache b={0};
    for(unsigned i=0;i<4;i++){assert(PP_BulkCacheStep(&b,&pp_settings,"fileList.txt",4,guard));assert(!mounted);}
    assert(!PP_BulkCacheStep(&b,&pp_settings,"fileList.txt",4,guard)&&b.done&&b.created==3&&b.skipped==1);
    assert(!display_calls&&!init_calls&&!sleep_calls&&!idx_calls);
    // The persistent native data must exactly match a normal uncached display.
    PP_FrameCache c;uint16_t rotation;
    const char *names[]={"landscape.jpg","portrait.png","landscape.bmp"};
    for(unsigned i=0;i<3;i++){
        const char *second=i==1?"portrait2.jpg":"";
        assert(PP_FrameCachePrepare(&c,names[i],second,i==1,&pp_settings));
        assert(PP_FrameCacheLoad(&c,expected,&rotation));
        pp_settings.image_cache=false;
        assert(EPD_7in3e_display_slide(names[i],second,i==1,4.0f)==0);
        assert(!memcmp(expected,actual,PP_FRAME_BYTES));
        pp_settings.image_cache=true;
        assert(EPD_7in3e_display_slide(names[i],second,i==1,4.0f)==0);
        assert(!memcmp(expected,actual,PP_FRAME_BYTES));
    }
    assert(display_calls==6&&idx_calls==6&&init_calls==6&&sleep_calls==6);
    b=(PP_BulkCache){0};
    for(unsigned i=0;i<4;i++)assert(PP_BulkCacheStep(&b,&pp_settings,"fileList.txt",4,guard));
    assert(b.hits==3&&b.skipped==1&&!b.created);
    assert(display_calls==6&&idx_calls==6);
    // Change pixel settings and ensure the scheduler rebuilds rather than using stale data.
    pp_settings.ink.saturation=200;GUI_DitherSetConfig(&pp_settings.ink);
    b=(PP_BulkCache){0};assert(PP_BulkCacheStep(&b,&pp_settings,"fileList.txt",4,guard)&&b.created==1);
    assert(display_calls==6&&idx_calls==6);
    puts("PASS: cancellation in 3 actual formats; native cached frames exactly match normal display and cache hits; portrait pair; resume; no panel or slideshow side effects");
}
