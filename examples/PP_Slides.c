#include "PP_Slides.h"
#include <string.h>
void PP_SlideBuilderInit(PP_SlideBuilder *b,PP_PortraitMode mode,PP_SlideEmit emit,void *user){
    *b=(PP_SlideBuilder){.mode=mode,.emit=emit,.user=user};
}
bool PP_SlideAdd(PP_SlideBuilder *b,const char *path,bool portrait){
    if(!path||!*path||strlen(path)>=PP_SLIDE_PATH_MAX||strchr(path,'|'))return false;
    if(!portrait||b->mode==PP_PORTRAIT_AUTO)return b->emit(b->user,path,"",false);
    if(b->mode==PP_PORTRAIT_SKIP)return true;
    if(!b->pending[0]){strcpy(b->pending,path);return true;}
    bool ok=b->emit(b->user,b->pending,path,true);b->pending[0]=0;return ok;
}
bool PP_SlideFinish(PP_SlideBuilder *b){
    if(!b->pending[0])return true;
    bool ok=b->emit(b->user,b->pending,"",true);b->pending[0]=0;return ok;
}
bool PP_SlideParse(char *line,char first[PP_SLIDE_PATH_MAX],char second[PP_SLIDE_PATH_MAX],bool *portrait){
    first[0]=second[0]=0;*portrait=false;
    size_t n=strlen(line);
    while(n && (unsigned char)line[n-1]<=' ')line[--n]=0;
    char *bar=strchr(line,'|');
    if(bar){*bar++=0;if(strchr(bar,'|')||strlen(bar)>=PP_SLIDE_PATH_MAX)return false;}
    if(!line[0]||strlen(line)>=PP_SLIDE_PATH_MAX)return false;
    strcpy(first,line);
    if(bar){*portrait=true;strcpy(second,bar);}
    return true;
}
bool PP_SlideRects(bool two,uint16_t divider,PP_SlideRect *a,PP_SlideRect *b){
    if(!a||!b||divider>16)return false;
    if(!two){*a=(PP_SlideRect){0,0,800,480};*b=(PP_SlideRect){0,0,0,0};return true;}
    uint16_t left=(800-divider)/2;
    *a=(PP_SlideRect){0,0,left,480};
    *b=(PP_SlideRect){(uint16_t)(left+divider),0,(uint16_t)(800-left-divider),480};
    return true;
}
