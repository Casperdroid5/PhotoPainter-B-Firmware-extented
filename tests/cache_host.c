#include "PP_FrameCache.h"
#include "ff.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static uint8_t src[PP_FRAME_BYTES],out[PP_FRAME_BYTES];
static void write_image(const char *p,size_t n){
    FILE *f=fopen(p,"wb");assert(f);
    for(size_t i=0;i<n;++i)fputc((int)i&255,f);
    assert(!fclose(f));
}
int main(void){
    assert(f_mkdir("0:")==FR_OK);
    write_image("first.jpg",123);write_image("second.jpg",456);
    PP_Settings s={.image_cache=true,.ink=GUI_DITHER_CONFIG_DEFAULT,.portrait_mode=PP_PORTRAIT_PAIR};
    PP_FrameCache c;uint16_t rot=0;
    for(unsigned i=0;i<sizeof src;i++)src[i]=(uint8_t)(i%7==4?5:i%7)*17;
    assert(PP_FrameCachePrepare(&c,"first.jpg","second.jpg",true,&s));
    assert(!PP_FrameCacheIsCurrent(&c)&&!PP_FrameCacheLoad(&c,out,&rot));
    assert(PP_FrameCacheStore(&c,src,90));
    assert(PP_FrameCacheIsCurrent(&c)&&PP_FrameCacheLoad(&c,out,&rot)&&rot==90&&!memcmp(src,out,sizeof src));
    // v8.0.0 cache header must be rejected even on the fast metadata path.
    FILE *legacy=fopen(c.path,"r+b");assert(legacy);
    const uint8_t prior_version[4]={0x02,0x37,0x46,0x50};
    assert(!fseek(legacy,PP_FRAME_BYTES+8,SEEK_SET));
    assert(fwrite(prior_version,1,sizeof prior_version,legacy)==sizeof prior_version);
    assert(!fclose(legacy));
    assert(!PP_FrameCacheIsCurrent(&c)&&!PP_FrameCacheLoad(&c,out,&rot));
    assert(PP_FrameCacheStore(&c,src,90));
    puts("PASS: v8.0.0 frame cache invalidated");
    PP_FrameCache d;
    s.ink.saturation++;
    assert(PP_FrameCachePrepare(&d,"first.jpg","second.jpg",true,&s));
    assert(!strcmp(c.path,d.path)&&c.signature!=d.signature&&!PP_FrameCacheIsCurrent(&d)&&!PP_FrameCacheLoad(&d,out,&rot));
    assert(PP_FrameCacheStore(&d,src,0)&&PP_FrameCacheLoad(&d,out,&rot)&&rot==0);
    write_image("second.jpg",457);
    assert(PP_FrameCachePrepare(&c,"first.jpg","second.jpg",true,&s)&&!PP_FrameCacheLoad(&c,out,&rot));
    assert(PP_FrameCacheStore(&c,src,0));
    FILE *f=fopen(c.path,"r+b");assert(f);assert(!fseek(f,100,SEEK_SET));fputc(255,f);fclose(f);
    assert(PP_FrameCacheIsCurrent(&c)&&!PP_FrameCacheLoad(&c,out,&rot)); // header fast path is not a payload integrity check
    write_image(c.path,8);assert(!PP_FrameCacheIsCurrent(&c)&&!PP_FrameCacheLoad(&c,out,&rot));
    write_image("0:/cache/writing.tmp",17);
    assert(PP_FrameCacheStore(&c,src,0)&&PP_FrameCacheLoad(&c,out,&rot));
    assert(!PP_FrameCachePrepare(&d,"gone.jpg","",false,&s));
    s.image_cache=false;assert(!PP_FrameCachePrepare(&d,"first.jpg","",false,&s));
    puts("PASS: hit/miss, rotation, exact bytes, settings/source invalidation, corrupted/truncated cache, stale temporary file, opt out");
}
