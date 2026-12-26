#include "ink_config_host.h"
#include "GUI_Dither.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <assert.h>
static unsigned tw,th;
static uint8_t *frame;
void Paint_SetRotate(uint16_t rotation){(void)rotation;}
void Paint_SetPixel(uint16_t x,uint16_t y,uint16_t color) {
    assert(x<tw && y<th && color<=6 && color!=4);
    unsigned idx=(th-1-y)*tw+(tw-1-x);
    assert(frame[idx]==255); frame[idx]=(uint8_t)color;
}
int main(int argc,char **argv) {
    if(argc!=4)return 1;
    tw=atoi(argv[1]);th=atoi(argv[2]);
    if(!tw||tw>800||!th||th>800||strcmp(argv[3],"ink-vivid"))return 2;
    test_cfg();
    frame=malloc(tw*th);
    uint8_t *rgb=malloc(tw*3);
    int16_t *er[2]={calloc((tw+GUI_DITHER_ROW_PAD)*3,2),calloc((tw+GUI_DITHER_ROW_PAD)*3,2)};
    assert(frame&&rgb&&er[0]&&er[1]);
    for(unsigned i=0;i<tw*th;i++)frame[i]=255;
    for(unsigned y=0;y<th;y++){
       assert(fread(rgb,1,tw*3,stdin)==tw*3);
       GUI_DitherRow(tw,th,y,rgb,er[y%2],er[(y+1)%2]);
    }
    assert(fwrite(frame,1,tw*th,stdout)==tw*th);
    free(frame);free(rgb);for(int i=0;i<2;i++)free(er[i]);
}
