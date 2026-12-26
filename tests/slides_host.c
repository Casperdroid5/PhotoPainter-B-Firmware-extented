#include "PP_Slides.h"
#include "PP_SlideCache.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char list[16][PP_SLIDE_LINE_MAX];static unsigned count;
static bool emit(void *user,const char *a,const char *b,bool portrait){
    (void)user;assert(count<16);
    snprintf(list[count++],sizeof list[0],portrait?"%s|%s":"%s",a,b);
    return true;
}
static void check(const char *s,unsigned i){assert(!strcmp(s,list[i]));}
int main(void){
    PP_SlideBuilder b;
    PP_SlideBuilderInit(&b,PP_PORTRAIT_AUTO,emit,NULL);
    PP_SlideAdd(&b,"p1.jpg",true);PP_SlideAdd(&b,"l1.jpg",false);PP_SlideAdd(&b,"p2.png",true);
    PP_SlideFinish(&b);assert(count==3);check("p1.jpg",0);check("l1.jpg",1);check("p2.png",2);
    count=0;PP_SlideBuilderInit(&b,PP_PORTRAIT_PAIR,emit,NULL);
    PP_SlideAdd(&b,"p1.jpg",true);PP_SlideAdd(&b,"l1.jpg",false);PP_SlideAdd(&b,"p2.png",true);
    PP_SlideAdd(&b,"p3.bmp",true);PP_SlideAdd(&b,"l2.png",false);PP_SlideFinish(&b);
    assert(count==4);check("l1.jpg",0);check("p1.jpg|p2.png",1);check("l2.png",2);check("p3.bmp|",3);
    char a[PP_SLIDE_PATH_MAX],c[PP_SLIDE_PATH_MAX];bool portrait;
    assert(PP_SlideParse(list[1],a,c,&portrait)&&portrait&&!strcmp(a,"p1.jpg")&&!strcmp(c,"p2.png"));
    assert(PP_SlideParse(list[3],a,c,&portrait)&&portrait&&!strcmp(a,"p3.bmp")&&!*c);
    assert(PP_SlideParse(list[0],a,c,&portrait)&&!portrait&&!strcmp(a,"l1.jpg"));
    count=0;PP_SlideBuilderInit(&b,PP_PORTRAIT_SKIP,emit,NULL);
    PP_SlideAdd(&b,"p1.jpg",true);PP_SlideAdd(&b,"p2.png",true);PP_SlideFinish(&b);assert(count==0);
    PP_SlideAdd(&b,"l1.jpg",false);assert(count==1);check("l1.jpg",0);
    for(unsigned d=0;d<=16;d++){
        PP_SlideRect a,c;assert(PP_SlideRects(true,d,&a,&c));
        assert(a.width+c.width+d==800&&a.left==0&&c.left==a.width+d&&a.height==480&&c.height==480);
    }
    uint64_t h=PP_HashBytes(PP_HASH_INIT,"hello",5);
    assert(h==0xa430d84680aabd0bull);
    assert(PP_HashBytes(PP_HashBytes(PP_HASH_INIT,"he",2),"llo",3)==h);
    PP_SlideCache cache={h,42,PP_CACHE_MAGIC,123};
    assert(PP_CacheMatches(&cache,h,42,123));
    assert(!PP_CacheMatches(&cache,h+1,42,123)&&!PP_CacheMatches(&cache,h,43,123)&&!PP_CacheMatches(&cache,h,42,122));
    puts("PASS: auto, pair, odd singleton, skip all portraits, divider geometry 0..16");
    return 0;
}
