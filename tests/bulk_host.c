/* Host scheduler test, no actual hardware or render calls. */
#include "PP_BulkCache.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool powered=true,button=false,mounted=false,break_render=false;
static unsigned calls, mounts;
static bool guard(void){return powered&&!button;}
void run_mount(void){assert(!mounted);mounted=true;mounts++;}
void run_unmount(void){assert(mounted);mounted=false;}
PP_CacheSlideResult EPD_7in3e_cache_slide(const char *p,const char *q,bool portrait){
    assert(mounted&&GUI_RenderContinue());calls++;
    if(break_render){break_render=false;powered=false;assert(!GUI_RenderContinue());return PP_CACHE_PAUSED;}
    if(!strcmp(p,"bad.png"))return PP_CACHE_BAD_IMAGE;
    if(!strcmp(p,"fail.png"))return PP_CACHE_IO_ERROR;
    if(!strcmp(p,"portrait.jpg")){assert(portrait&&!strcmp(q,"second.jpg"));return PP_CACHE_CREATED;}
    assert(!portrait);
    return PP_CACHE_HIT;
}
int main(void){
    PP_Settings s={.image_cache=true,.precache_usb=true};
    PP_BulkCache b={0};
    FILE *f=fopen("fileList.txt","w");assert(f);
    fputs("first.jpg\r\nportrait.jpg|second.jpg\r\nbad.png\r\n",f);fclose(f);
    powered=false;assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&mounts==0);
    powered=true;s.precache_usb=false;assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&mounts==0);
    s.precache_usb=true;s.image_cache=false;assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&mounts==0);
    s.image_cache=true;button=true;assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&mounts==0);
    button=false;
    assert(PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&b.hits==1&&b.visited==1&&!mounted);
    unsigned old=b.offset;
    break_render=true;assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&b.offset==old&&!mounted);
    assert(GUI_RenderContinue()); // guard cleared outside step
    assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard));
    powered=true;
    assert(PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&b.created==1&&b.visited==2);
    assert(PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&b.skipped==1&&b.visited==3);
    assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&b.done);
    unsigned prev=mounts;assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",3,guard)&&mounts==prev);
    f=fopen("fileList.txt","w");assert(f);fputs("fail.png\nfirst.jpg\n",f);fclose(f);
    b=(PP_BulkCache){0};assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",2,guard)&&b.done&&!b.visited);
    b=(PP_BulkCache){0};f=fopen("fileList.txt","w");assert(f);
    for(int i=0;i<5000;i++)fprintf(f,"first.jpg\r\n");
    fclose(f);
    for(int i=0;i<5000;i++)assert(PP_BulkCacheStep(&b,&s,"fileList.txt",5000,guard));
    assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",5000,guard)&&b.done&&b.visited==5000&&b.hits==5000);
    // Overlong malformed rows are skipped as one entry, final line can lack LF.
    b=(PP_BulkCache){0};f=fopen("fileList.txt","w");assert(f);
    for(int i=0;i<300;i++)fputc('a',f);
    fputs("\nfirst.jpg",f);fclose(f);
    assert(PP_BulkCacheStep(&b,&s,"fileList.txt",2,guard)&&b.skipped==1);
    assert(PP_BulkCacheStep(&b,&s,"fileList.txt",2,guard)&&b.hits==1);
    assert(!PP_BulkCacheStep(&b,&s,"fileList.txt",2,guard)&&b.done);
    puts("PASS: external-power/enable gates, button interruption, resume, EOF, I/O stop, 5000 slides, malformed lines");
}
