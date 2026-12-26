#include "GUI_ImageProbe.h"
#include <stdio.h>
int main(int argc,char **argv){
    if(argc!=2)return 1;
    GUI_ImageInfo i;
    if(!GUI_ImageProbe(argv[1],&i))return 2;
    printf("%u %u %u %u\n",(unsigned)i.width,(unsigned)i.height,(unsigned)i.orientation,(unsigned)GUI_ImagePortrait(&i));
    return 0;
}
