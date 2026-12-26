/* Native SD-to-panel PNG rendering. No persistent cache, no full RGB image. */
#include "GUI_PNGfile.h"
#include "GUI_RenderControl.h"
#include "GUI_Paint.h"
#include "GUI_Dither.h"
#include "GUI_Resize.h"
#include "GUI_ImageTarget.h"
#include "ff.h"
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include <stdio.h>
#include <stdlib.h>

#define PNG_BUDGET_US 60000000ull
typedef struct {
    FIL fil;
    uint64_t start;
    uint32_t num, den, x0, y0;
    uint16_t tw, th, next_y;
    uint16_t sx[800];
    uint32_t rw,rh,cropx,cropy,left,top,content_w,content_h;
    unsigned palette;
    bool candidate_miss;
    GUI_Resize *resize;
    uint8_t *source_rgb;
    uint8_t rgb[800*3];
    int16_t errors[2][(800+GUI_DITHER_ROW_PAD)*3];
    int16_t *ec, *en;
} png_render;

static bool read_sd(void *user, void *out, size_t count) {
    png_render *c = user;
    UINT br = 0;
    if(!GUI_RenderContinue())return false;
    return f_read(&c->fil, out, (UINT)count, &br) == FR_OK && br == count;
}
static bool tick(void *user) {
    png_render *c = user;
    if (!GUI_RenderContinue() || time_us_64() - c->start >= PNG_BUDGET_US) return false;
    watchdog_update();
    return true;
}
static bool png_resize_row(void *user,uint16_t y,const uint8_t *rgb) {
    png_render *c=user;
    if(y!=c->next_y)return false;
    GUI_DitherRow(c->tw,c->th,y,rgb,c->ec,c->en);
    int16_t *tmp=c->ec;c->ec=c->en;c->en=tmp;
    DEV_SetStage(STAGE_PNG_DECODE,++c->next_y);
    return tick(c);
}
static bool row(void *user, const pp_png_info *i, uint32_t y, const uint8_t *src) {
    png_render *c = user;
    if (!y) {
        GUI_ImageTargetPrepare(i->width,i->height,1,&c->tw,&c->th);
        if ((uint32_t)c->tw*i->height >= (uint32_t)c->th*i->width) {
            c->num = i->width; c->den = c->tw;
            uint32_t vh = (uint32_t)c->th*i->width/c->tw;
            c->y0 = (i->height > vh) ? (i->height-vh)/2 : 0;
        } else {
            c->num = i->height; c->den = c->th;
            uint32_t vw = (uint32_t)c->tw*i->height/c->th;
            c->x0 = (i->width > vw) ? (i->width-vw)/2 : 0;
        }
        for (unsigned x=0; x<c->tw; x++) {
            uint32_t sx = c->x0 + x*c->num/c->den;
            c->sx[x] = (uint16_t)(sx < i->width ? sx : i->width-1);
        }
        c->ec = c->errors[0]; c->en = c->errors[1];
        printf("[PNG] %lux%lu, type %u, depth %u -> %ux%u\r\n",
            (unsigned long)i->width,(unsigned long)i->height,i->type,i->depth,c->tw,c->th);
        GUI_DitherClearViewport();
        c->source_rgb=malloc(i->width*3u);
        if(c->source_rgb)c->resize=GUI_ResizeCreate(i->width,i->height,c->tw,c->th,png_resize_row,tick,c);
        if(c->resize){
            GUI_Viewport v=GUI_ResizeViewport(c->resize);
            GUI_DitherSetViewport(c->tw,c->th,v.left,v.top,v.width,v.height,v.black);
        }else{
            free(c->source_rgb);c->source_rgb=NULL;
            if(GUI_ResizeIsFit()){
                printf("[PNG] fit resize unavailable; image skipped rather than cropped\r\n");
                return false;
            }
        }
        printf("[PNG] resize: %s\r\n",c->resize?"bicubic":"nearest fallback (memory/geometry)");
        if(!tick(c))return false;
    }
    if(c->resize){
        if(!GUI_ResizeNeedsRow(c->resize,y))return true;
        for(uint32_t x=0;x<i->width;x++)
            if(!pp_png_rgb(i,src,x,c->source_rgb+3*x))return false;
        return GUI_ResizePush(c->resize,y,c->source_rgb)&&tick(c);
    }
    while (c->next_y < c->th) {
        uint32_t sy = c->y0 + (uint32_t)c->next_y*c->num/c->den;
        if (sy >= i->height) sy = i->height-1;
        if (sy > y) break;
        if (sy < y) return false;
        for (unsigned x=0; x<c->tw; x++) {
            if (!pp_png_rgb(i, src, c->sx[x], &c->rgb[x*3])) return false;
        }
        GUI_DitherRow(c->tw, c->th, c->next_y, c->rgb, c->ec, c->en);
        int16_t *tmp = c->ec; c->ec = c->en; c->en = tmp;
        DEV_SetStage(STAGE_PNG_DECODE, ++c->next_y);
        if (!tick(c)) return false;
    }
    return true;
}
/* Exact palette recognition. Do not dither a PNG already prepared for
 * this six-ink panel. One candidate pass, no full RGB frame. A regular
 * small PNG falls back immediately when its first non-palette pixel appears.
 * Source rows are validated even if cropped away. */
static int native_color(uint32_t rgb,unsigned *pal){
    unsigned p=1;int code;
    switch(rgb){
        case 0x000000:code=0;break;case 0xffffff:code=1;break;
        case 0xffff00:code=2;break;case 0xff0000:code=3;break;
        case 0x0000ff:code=5;break;case 0x00ff00:code=6;break;
        case 0x020202:p=2;code=0;break;case 0xbec8c8:p=2;code=1;break;
        case 0xcdca00:p=2;code=2;break;case 0x871300:p=2;code=3;break;
        case 0x05409e:p=2;code=5;break;case 0x27663c:p=2;code=6;break;
        default:return -1;
    }
    if(*pal&&*pal!=p)return -1;
    *pal=p;return code;
}
static bool prepared_row(void *user,const pp_png_info *i,uint32_t y,const uint8_t *src){
    png_render *c=user;
    if(i->width>800||i->height>800){c->candidate_miss=true;return false;}
    for(unsigned x=0;x<i->width;x++){
        uint8_t rgb[3];
        if(!pp_png_rgb(i,src,x,rgb))return false;
        int n=native_color(((uint32_t)rgb[0]<<16)|((uint32_t)rgb[1]<<8)|rgb[2],&c->palette);
        if(n<0){c->candidate_miss=true;return false;}
        c->rgb[x]=(uint8_t)n;
    }
    if(!y){
        GUI_ImageTargetPrepare(i->width,i->height,1,&c->tw,&c->th);
        GUI_DitherClearViewport();
        bool fit=GUI_ResizeIsFit();
        if(((uint32_t)c->tw*i->height >= (uint32_t)c->th*i->width) != fit){
            c->rw=c->tw;c->rh=i->height*c->tw/i->width;
        }else{c->rh=c->th;c->rw=i->width*c->th/i->height;}
        if(!c->rw)c->rw=1;if(!c->rh)c->rh=1;
        c->cropx=fit?0:(c->rw-c->tw+1)/2;
        c->cropy=fit?0:(c->rh-c->th+1)/2;
        c->left=fit?(c->tw-c->rw)/2:0;c->top=fit?(c->th-c->rh)/2:0;
        c->content_w=fit?c->rw:c->tw;c->content_h=fit?c->rh:c->th;
        for(unsigned x=c->left;x<c->left+c->content_w;x++){
            unsigned sx=((2*(c->cropx+x-c->left)+1)*i->width)/(2*c->rw);
            c->sx[x]=sx<i->width?sx:i->width-1;
        }
    }
    while(c->next_y<c->th){
        unsigned oy=c->next_y;
        bool content=oy>=c->top&&oy<c->top+c->content_h;
        if(content){
            unsigned sy=((2*(c->cropy+oy-c->top)+1)*i->height)/(2*c->rh);
            if(sy>=i->height)sy=i->height-1;
            if(sy>y)break;
            if(sy<y)return false;
        }
        uint8_t bg=GUI_ResizeBlackBorder()?0:1;
        for(unsigned x=0;x<c->tw;x++){
            uint8_t code=content&&x>=c->left&&x<c->left+c->content_w?c->rgb[c->sx[x]]:bg;
            GUI_ImageTargetPaintPixel(c->tw-1-x,c->th-1-oy,code);
        }
        DEV_SetStage(STAGE_PNG_DECODE,++c->next_y);
        if(!tick(c))return false;
    }
    return true;
}
static unsigned be32(const uint8_t *p){
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}
static bool check_small_png(png_render *c){
    uint8_t h[24];UINT n;
    bool ok=f_read(&c->fil,h,sizeof h,&n)==FR_OK&&n==sizeof h&&
        be32(h)==0x89504e47u&&be32(h+4)==0x0d0a1a0au&&
        be32(h+8)==13&&be32(h+12)==0x49484452u&&
        be32(h+16)>0&&be32(h+16)<=800&&be32(h+20)>0&&be32(h+20)<=800;
    return f_lseek(&c->fil,0)==FR_OK&&ok;
}
int GUI_ReadPng_RGB_6Color(const char *path) {
    png_render *c = calloc(1, sizeof(*c));
    if (!c) return PP_PNG_NOMEM;
    c->start = time_us_64();
    DEV_SetStage(STAGE_PNG_DECODE, 0);
    printf("[PNG] open %s\r\n", path);
    if (f_open(&c->fil, path, FA_READ) != FR_OK) { free(c); return PP_PNG_IO; }
    bool candidate=GUI_DitherGetConfig()->detect_preprocessed&&check_small_png(c);
    pp_png_io io = {c, read_sd, tick, candidate?prepared_row:row};
    pp_png_result ret = pp_png_decode(&io, f_size(&c->fil));
    if(candidate&&c->candidate_miss&&GUI_RenderContinue()){
        if(f_lseek(&c->fil,0)==FR_OK){
            c->next_y=0;c->tw=c->th=0;
            io.row=row;
            ret=pp_png_decode(&io,f_size(&c->fil));
        }else ret=PP_PNG_IO;
    }else if(candidate&&ret==PP_PNG_OK){
        printf("[PNG] prepared six-colour palette %u: direct rendering\r\n",c->palette);
    }
    if (ret == PP_PNG_OK && (!c->th || c->next_y != c->th || (c->resize && !GUI_ResizeComplete(c->resize)))) ret = PP_PNG_RENDER;
    f_close(&c->fil);
    printf("[PNG] %s; %u/%u output rows, %lu ms\r\n", pp_png_error(ret),
        c->next_y, c->th, (unsigned long)((time_us_64()-c->start)/1000));
    GUI_ResizeFree(c->resize);
    free(c->source_rgb);
    free(c);
    return ret;
}
