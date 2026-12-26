#include "ink_config_host.h"
#include "GUI_JPGfile.h"
#include "GUI_PNGfile.h"
#include "GUI_BMPfile.h"
#include "GUI_Dither.h"
#include "GUI_Resize.h"
#include "GUI_ImageTarget.h"
#include "PP_Slides.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
static uint8_t frame[800*480];
static unsigned n;
void Paint_SetRotate(uint16_t rotation){assert(rotation==0);}
void Paint_SetPixel(uint16_t x,uint16_t y,uint16_t color){
    assert(x<800&&y<480&&color<7&&color!=4);
    unsigned i=(479-y)*800+799-x;
    if(frame[i]==255)n++;frame[i]=color;
}
static int decode(const char *path,PP_SlideRect r){
    assert(GUI_ImageTargetSet(r.left,r.top,r.width,r.height));
    GUI_DitherClearViewport();
    const char *e=strrchr(path,'.');assert(e);
    if(!strcmp(e,".png"))return GUI_ReadPng_RGB_6Color(path);
    if(!strcmp(e,".bmp"))return GUI_ReadBmp_RGB_6Color(path,0,0);
    return GUI_ReadJpg_RGB_6Color(path);
}
int main(int argc,char **argv){
    if(argc!=8)return 1;
    assert(!strcmp(argv[1],"ink-vivid"));test_cfg();
    unsigned d=atoi(argv[2]);unsigned border=atoi(argv[3]);
    bool two=strcmp(argv[6],"-")!=0;
    GUI_ResizeSetFit(!two||!strcmp(argv[4],"fit"),false);
    PP_SlideRect a,b;assert(PP_SlideRects(two,d,&a,&b));
    memset(frame,255,sizeof frame);
    int rc=decode(argv[5],a);if(rc)return rc;
    if(two){
        rc=decode(argv[6],b);if(rc)return rc;
        for(unsigned y=0;y<480;y++)for(unsigned x=a.width;x<b.left;x++)Paint_SetPixel(799-x,479-y,border);
    }
    assert(n==sizeof frame);
    FILE *f=fopen(argv[7],"wb");assert(f);assert(fwrite(frame,1,sizeof frame,f)==sizeof frame);fclose(f);
    return 0;
}
