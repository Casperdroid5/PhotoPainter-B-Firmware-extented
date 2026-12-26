#include "ink_config_host.h"
#include "GUI_JPGfile.h"
#include "GUI_PNGfile.h"
#include "GUI_Dither.h"
#include "GUI_Resize.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
static uint8_t frame[800*480];
static unsigned tw,th,n;
void Paint_SetRotate(uint16_t rotation){
    assert(rotation==0||rotation==90);
    tw=rotation==0?800:480;th=800*480/tw;
}
void Paint_SetPixel(uint16_t x,uint16_t y,uint16_t color){
    assert(x<tw&&y<th&&color<7&&color!=4);
    unsigned i=(th-1-y)*tw+(tw-1-x);
    if(frame[i]==255)n++;frame[i]=color;
}
int main(int argc,char **argv){
    if(argc!=5 && argc!=6)return 1;
    if(argc==6)GUI_ResizeSetFit(true,!strcmp(argv[5],"black"));
    if(strcmp(argv[2],"ink-vivid"))return 2;
    test_cfg();
    memset(frame,255,sizeof frame);
    int rc=!strcmp(argv[1],"png")?GUI_ReadPng_RGB_6Color(argv[3]):GUI_ReadJpg_RGB_6Color(argv[3]);
    if(rc)return rc;
    assert(n==sizeof frame);
    FILE *f=fopen(argv[4],"wb");assert(f);
    assert(fwrite(frame,1,sizeof frame,f)==sizeof frame);fclose(f);
    printf("PAINT: %ux%u, %u pixels\n",tw,th,n);
    return 0;
}
