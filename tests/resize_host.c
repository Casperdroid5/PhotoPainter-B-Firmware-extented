#include "GUI_Resize.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
typedef struct {unsigned tw,next;} State;
static bool out(void *u,uint16_t y,const uint8_t *rgb){
    State *s=u;if(y!=s->next++)return false;
    return fwrite(rgb,1,s->tw*3,stdout)==s->tw*3;
}
int main(int argc,char **argv){
    if(argc!=5 && argc!=6)return 1;
    if(argc==6)GUI_ResizeSetFit(true,!strcmp(argv[5],"black"));
    unsigned sw=atoi(argv[1]),sh=atoi(argv[2]),tw=atoi(argv[3]),th=atoi(argv[4]);
    State state={tw,0};GUI_Resize *s=GUI_ResizeCreate(sw,sh,tw,th,out,NULL,&state);
    if(!s)return 2;
    unsigned char *rgb=malloc(sw*3);assert(rgb);
    for(unsigned y=0;y<sh;y++){
        assert(fread(rgb,1,sw*3,stdin)==sw*3);
        if(!GUI_ResizePush(s,y,rgb))return 3;
    }
    assert(GUI_ResizeComplete(s)&&state.next==th);
    GUI_ResizeFree(s);free(rgb);return 0;
}
