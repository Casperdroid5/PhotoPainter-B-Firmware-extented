#include "GUI_Dither.h"
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
static void test_cfg(void){
    GUI_DitherConfig c=GUI_DitherDefaults();
    const char *v=getenv("PP_TEST_CONFIG");
    if(v){
        unsigned a,b,d,e,f,g,h;
        assert(sscanf(v,"%u,%u,%u,%u,%u,%u,%u",&a,&b,&d,&e,&f,&g,&h)==7);
        c=(GUI_DitherConfig){a,b,d,e,f,g!=0,h!=0};
    }
    GUI_DitherSetConfig(&c);
}
