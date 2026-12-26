#include "GUI_ImageTarget.h"
#include "GUI_Paint.h"
static bool region,prepared;
static uint16_t left,top,w,h,cw,ch,rw,rh;
static uint8_t ori=1;
void GUI_ImageTargetClear(void){region=prepared=false;ori=1;}
bool GUI_ImageTargetSet(uint16_t l,uint16_t t,uint16_t width,uint16_t height){
    GUI_ImageTargetClear();
    if(!width||!height||(unsigned)l+width>800||(unsigned)t+height>480)return false;
    region=true;left=l;top=t;w=width;h=height;
    return true;
}
bool GUI_ImageTargetIsRegion(void){return region;}
void GUI_ImageTargetPrepare(uint32_t sw,uint32_t sh,uint8_t orientation,uint16_t *tw,uint16_t *th){
    ori=orientation>=1&&orientation<=8?orientation:1;
    bool swapped=ori>=5;
    bool landscape=swapped?sh>sw:sw>sh;
    // Square images are landscape in new modes; keep legacy square auto rotate.
    if(!region){
        cw=w=landscape?800:480;ch=h=landscape?480:800;
        left=top=0;Paint_SetRotate(landscape?ROTATE_0:ROTATE_90);
    }else{cw=800;ch=480;Paint_SetRotate(ROTATE_0);}
    rw=*tw=swapped?h:w;rh=*th=swapped?w:h;prepared=true;
}
void GUI_ImageTargetPaintPixel(uint16_t x,uint16_t y,uint16_t color){
    if(!prepared){Paint_SetPixel(x,y,color);return;} // standalone dither tests
    if(x>=rw||y>=rh)return;
    if(ori==1){
        Paint_SetPixel(x+cw-left-w,y+ch-top-h,color);return;
    }
    uint16_t u=rw-1-x,v=rh-1-y,a=u,b=v;
    switch(ori){
    case 2:a=rw-1-u;break;
    case 3:a=rw-1-u;b=rh-1-v;break;
    case 4:b=rh-1-v;break;
    case 5:a=v;b=u;break;
    case 6:a=rh-1-v;b=u;break;
    case 7:a=rh-1-v;b=rw-1-u;break;
    case 8:a=v;b=rw-1-u;break;
    default:break;
    }
    Paint_SetPixel(cw-1-left-a,ch-1-top-b,color);
}
