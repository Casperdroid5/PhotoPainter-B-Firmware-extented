/*****************************************************************************
* | File      	:   EPD_7in3e_test.c
* | Author      :   Waveshare team
* | Function    :   7.3inch e-Paper (F) Demo
* | Info        :
*----------------
* |	This version:   V1.0
* | Date        :   2023-03-13
* | Info        :
* -----------------------------------------------------------------------------
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documnetation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to  whom the Software is
# furished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS OR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
#
******************************************************************************/
#include "EPD_Test.h"
#include "ImageData.h"
#include "run_File.h"
#include "EPD_7in3e.h"
#include "GUI_Paint.h"
#include "GUI_BMPfile.h"
#include "GUI_JPGfile.h"
#include "GUI_PNGfile.h"
#include "GUI_Dither.h"
#include "GUI_ImageTarget.h"
#include "GUI_Resize.h"
#include "PP_Settings.h"
#include "PP_FrameCache.h"
#include "PP_BulkCache.h"
#include "GUI_RenderControl.h"
#include "ff.h"

#include <stdlib.h> // malloc() free()
#include <string.h>
#include <ctype.h>  // tolower()

static bool path_has_ext(const char *path, const char *ext)
{
    const char *dot = path ? strrchr(path, '.') : NULL;
    if (!dot) return false;
    while (*dot && *ext && tolower((unsigned char)*dot) == *ext) { dot++; ext++; }
    return !*dot && !*ext;
}

static int decode_image(const char *path,const char **kind)
{
    GUI_DitherClearViewport();
    int err;
    if(path_has_ext(path,".jpg")||path_has_ext(path,".jpeg")){
        *kind="JPG";printf("[DITHER] %s\r\n",GUI_DitherModeName());
        err=GUI_ReadJpg_RGB_6Color(path);
        if(err)printf("[JPG] %s\r\n",GUI_JpgErrorStr(err));
    }else if(path_has_ext(path,".png")){
        *kind="PNG";printf("[DITHER] %s\r\n",GUI_DitherModeName());
        err=GUI_ReadPng_RGB_6Color(path);
        if(err)printf("[PNG] %s\r\n",pp_png_error(err));
    }else if(path_has_ext(path,".bmp")){
        *kind="BMP";DEV_SetStage(STAGE_BMP_READ,0);
        err=GUI_ReadBmp_RGB_6Color(path,0,0);
    }else{*kind="unknown format";err=1;}
    return err;
}
static void divider(PP_SlideRect a,PP_SlideRect b)
{
    Paint_SetRotate(0);
    uint8_t c=pp_settings.portrait_divider_black?EPD_7IN3E_BLACK:EPD_7IN3E_WHITE;
    for(unsigned y=0;y<480;y++){
        for(unsigned x=a.left+a.width;x<b.left;x++)
            Paint_SetPixel(799-x,479-y,c);
        if((y&31)==0){watchdog_update();if(!GUI_RenderContinue())return;}
    }
}

/* Both display and USB-only preparation call the same renderer. No display
 * refresh or index update here; caller owns the framebuffer and SD mount. */
static int render_frame(const char *path,const char *second,bool portrait,const char **kind){
    bool two=portrait&&second&&*second;
    bool fixed_landscape=pp_settings.portrait_mode!=PP_PORTRAIT_AUTO;
    int err=0;
    GUI_ImageTargetClear();
    Paint_SetRotate(0);
    Paint_Clear(EPD_7IN3E_WHITE);
    GUI_DitherClearViewport();
    if(!GUI_RenderContinue())return 1;
    if(portrait){
        PP_SlideRect a,b;
        if(!PP_SlideRects(two,pp_settings.portrait_divider,&a,&b))err=1;
        if(!err){
            // An unpaired portrait is centered and fitted to the whole frame.
            if(!two)GUI_ResizeSetFit(true,pp_settings.black_background);
            if(!GUI_ImageTargetSet(a.left,a.top,a.width,a.height))err=1;
            else err=decode_image(path,kind);
            if(!err && two && GUI_RenderContinue()){
                if(!GUI_ImageTargetSet(b.left,b.top,b.width,b.height))err=1;
                else err=decode_image(second,kind);
                if(!err){divider(a,b);*kind="portrait pair";}
                else printf("[SLIDES] second portrait failed: %s\r\n",second);
            }
            GUI_ResizeSetFit(pp_settings.fit,pp_settings.black_background);
        }
    }else{
        if(fixed_landscape)GUI_ImageTargetSet(0,0,800,480);
        err=decode_image(path,kind);
    }
    GUI_ImageTargetClear();GUI_DitherClearViewport();
    return GUI_RenderContinue()?err:1;
}

static UBYTE *new_frame(void){
    UBYTE *frame=malloc(PP_FRAME_BYTES);
    if(frame){
        Paint_NewImage(frame,EPD_7IN3E_WIDTH,EPD_7IN3E_HEIGHT,0,EPD_7IN3E_WHITE);
        Paint_SetScale(6);
        Paint_SelectImage(frame);
    }
    return frame;
}

PP_CacheSlideResult EPD_7in3e_cache_slide(const char *path,const char *second,bool portrait){
    if(!GUI_RenderContinue())return PP_CACHE_PAUSED;
    PP_FrameCache cache;
    if(!PP_FrameCachePrepare(&cache,path,second,portrait,&pp_settings))
        return GUI_RenderContinue()?PP_CACHE_BAD_IMAGE:PP_CACHE_PAUSED;
    // Metadata-only check here; actual display always reads and verifies the checksum.
    if(PP_FrameCacheIsCurrent(&cache))return GUI_RenderContinue()?PP_CACHE_HIT:PP_CACHE_PAUSED;
    if(!GUI_RenderContinue())return PP_CACHE_PAUSED;
    UBYTE *frame=new_frame();
    if(!frame)return PP_CACHE_IO_ERROR;
    uint64_t start=time_us_64();
    const char *kind="image";
    int err=render_frame(path,second,portrait,&kind);
    PP_CacheSlideResult result;
    if(!GUI_RenderContinue())result=PP_CACHE_PAUSED;
    else if(err)result=PP_CACHE_BAD_IMAGE;
    else if(PP_FrameCacheStore(&cache,frame,Paint_GetRotate())){
        result=PP_CACHE_CREATED;
        printf("[PRECACHE] saved %s (%lu ms)\r\n",path,
               (unsigned long)((time_us_64()-start)/1000));
    }else result=GUI_RenderContinue()?PP_CACHE_IO_ERROR:PP_CACHE_PAUSED;
    free(frame);
    return result;
}

int EPD_7in3e_display_slide(const char *path,const char *second,bool portrait,float vol)
{
    if (!path || !*path) {
        printf("No playable image in /pic; keeping previous picture.\r\n");
        return -1;
    }
    uint64_t t_begin = time_us_64();
    UBYTE *BlackImage=new_frame();
    if(!BlackImage){
        printf("Failed to allocate framebuffer\r\n");
        return -1;
    }

    // Keep the panel asleep while reading and decoding the image.
    run_mount();
    uint64_t t_read = time_us_64();
    int err=0;
    const char *kind="image";
    PP_FrameCache cache;
    uint16_t cached_rotation=0;
    PP_FrameCachePrepare(&cache,path,second,portrait,&pp_settings);
    bool hit=PP_FrameCacheLoad(&cache,BlackImage,&cached_rotation);
    if(hit){
        Paint_SetRotate(cached_rotation);
        kind="cache";
        printf("[CACHE] HIT %s\r\n",cache.path);
    }else{
    if(cache.valid)printf("[CACHE] MISS %s\r\n",cache.path);
    err=render_frame(path,second,portrait,&kind);
    // Only cache successful full renders, before drawing the battery warning.
    // Avoid optional SD writes when the battery is close to empty.
    if(!err&&cache.valid&&vol>=3.55f)
        printf("[CACHE] %s\r\n",PP_FrameCacheStore(&cache,BlackImage,Paint_GetRotate())?"saved":"write failed (ignored)");
    }
    GUI_ImageTargetClear();GUI_DitherClearViewport();
    run_unmount();
    uint32_t ms_read = (uint32_t)((time_us_64() - t_read) / 1000);

    if (err) {
        printf("[SKIP] %s (%s error %d); keeping previous picture\r\n", path, kind, err);
        free(BlackImage);
        // Advance once, do not try a chain of bad files in the same battery wake.
        updatePathIndex();
        return -1;
    }

    Paint_SetRotate(Paint_GetRotate() == 90 ? ROTATE_270 : ROTATE_180);
    if (vol < 3.3) {
        char strvol[21];
        snprintf(strvol, sizeof strvol, "%f V", vol);
        Paint_DrawString_EN(10, 10, "Low voltage, please charge in time.", &Font16, EPD_7IN3E_BLACK, EPD_7IN3E_WHITE);
        Paint_DrawString_EN(10, 26, strvol, &Font16, EPD_7IN3E_BLACK, EPD_7IN3E_WHITE);
    }

    DEV_SetStage(STAGE_EPD_INIT, 0);
    EPD_7IN3E_Init();
    uint64_t t_disp = time_us_64();
    DEV_SetStage(STAGE_EPD_REFRESH, 0);
    EPD_7IN3E_Display(BlackImage);
    uint32_t ms_disp = (uint32_t)((time_us_64() - t_disp) / 1000);
    EPD_7IN3E_Sleep();
    free(BlackImage);
    printf("[TIME] %s: %s read/decode %lu ms, EPD refresh %lu ms, total %lu ms\r\n",
           path, kind, (unsigned long)ms_read, (unsigned long)ms_disp,
           (unsigned long)((time_us_64() - t_begin) / 1000));

    updatePathIndex();
    return 0;
}

int EPD_7in3e_display_BMP(const char *path,float vol)
{
    return EPD_7in3e_display_slide(path,"",false,vol);
}

int EPD_7in3e_display(float vol)
{
    printf("e-Paper Init and Clear...\r\n");
    EPD_7IN3E_Init();

    //Create a new image cache
    UBYTE *BlackImage;
    UDOUBLE Imagesize = ((EPD_7IN3E_WIDTH % 2 == 0)? (EPD_7IN3E_WIDTH / 2 ): (EPD_7IN3E_WIDTH / 2 + 1)) * EPD_7IN3E_HEIGHT;
    if((BlackImage = (UBYTE *)malloc(Imagesize)) == NULL) {
        printf("Failed to apply for black memory...\r\n");
        return -1;
    }
    printf("Paint_NewImage\r\n");
    Paint_NewImage(BlackImage, EPD_7IN3E_WIDTH, EPD_7IN3E_HEIGHT, 0, EPD_7IN3E_WHITE);
    Paint_SetScale(6);

    printf("Display BMP\r\n");
    Paint_SelectImage(BlackImage);
    Paint_Clear(EPD_7IN3E_WHITE);
    
    Paint_DrawBitMap(Image6color);

    Paint_SetRotate(270);
    char strvol[21] = {0};
    sprintf(strvol, "%f V", vol);
    if(vol < 3.3) {
        Paint_DrawString_EN(10, 10, "Low voltage, please charge in time.", &Font16, EPD_7IN3E_BLACK, EPD_7IN3E_WHITE);
        Paint_DrawString_EN(10, 26, strvol, &Font16, EPD_7IN3E_BLACK, EPD_7IN3E_WHITE);
    }

    printf("EPD_Display\r\n");
    EPD_7IN3E_Display(BlackImage);

    printf("Goto Sleep...\r\n\r\n");
    EPD_7IN3E_Sleep();
    free(BlackImage);
    BlackImage = NULL;

    return 0;
}

int EPD_7in3e_test(void)
{
    printf("e-Paper Init and Clear...\r\n");
    EPD_7IN3E_Init();

    //Create a new image cache
    UBYTE *BlackImage;
    UDOUBLE Imagesize = ((EPD_7IN3E_WIDTH % 2 == 0)? (EPD_7IN3E_WIDTH / 2 ): (EPD_7IN3E_WIDTH / 2 + 1)) * EPD_7IN3E_HEIGHT;
    if((BlackImage = (UBYTE *)malloc(Imagesize)) == NULL) {
        printf("Failed to apply for black memory...\r\n");
        return -1;
    }
    printf("Paint_NewImage\r\n");
    Paint_NewImage(BlackImage, EPD_7IN3E_WIDTH, EPD_7IN3E_HEIGHT, 0, EPD_7IN3E_WHITE);
    Paint_SetScale(6);

#if 1   // Drawing on the image
    //1.Select Image
    printf("SelectImage:BlackImage\r\n");
    Paint_SelectImage(BlackImage);
    Paint_Clear(EPD_7IN3E_WHITE);

    int hNumber, hWidth, vNumber, vWidth;
    hNumber = 20;
	hWidth = EPD_7IN3E_HEIGHT/hNumber; // 800/20
    vNumber = 10;
	vWidth = EPD_7IN3E_WIDTH/vNumber; // 480/10
	
    // 2.Drawing on the image
    printf("Drawing:BlackImage\r\n");
	for(int i=0; i<vNumber; i++) {
		Paint_DrawRectangle(1, 1+i*vWidth, 800, vWidth*(i+1), EPD_7IN3E_GREEN + (i % 5), DOT_PIXEL_1X1, DRAW_FILL_FULL);
	}
	for(int i=0, j=0; i<hNumber; i++) {
		if(i%2) {
			j++;
			Paint_DrawRectangle(1+i*hWidth, 1, hWidth*(1+i), 480, j%2 ? EPD_7IN3E_BLACK : EPD_7IN3E_WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);
		}
	}

    printf("EPD_Display\r\n");
    EPD_7IN3E_Display(BlackImage);
#endif

    printf("Goto Sleep...\r\n");
    EPD_7IN3E_Sleep();
    free(BlackImage);
    BlackImage = NULL;

    return 0;
}

