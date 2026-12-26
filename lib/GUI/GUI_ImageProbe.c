#include "GUI_ImageProbe.h"
#include "GUI_RenderControl.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include <string.h>
#include <ctype.h>
#define MAX_JPEG_HEADER (2u*1024u*1024u)
static bool get(FIL *f,void *buf,unsigned n){
    UINT got=0;return GUI_RenderContinue() && f_read(f,buf,n,&got)==FR_OK && got==n;
}
static bool at(FIL *f,uint32_t pos,void *buf,unsigned n){
    return (uint64_t)pos+n<=f_size(f)&&f_lseek(f,pos)==FR_OK&&get(f,buf,n);
}
static uint16_t u16(const uint8_t *p,bool le){
    return le?(uint16_t)(p[0]|(p[1]<<8)):(uint16_t)((p[0]<<8)|p[1]);
}
static uint32_t u32(const uint8_t *p,bool le){
    return le?((uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24)):
           (((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3]);
}
/* EXIF IFD0 orientation. Only inspect bytes within this APP1 segment. */
static uint8_t exif(FIL *f,uint32_t pos,uint32_t len){
    uint8_t h[14];
    if(len<14||!at(f,pos,h,14)||memcmp(h,"Exif\0\0",6))return 1;
    bool le=h[6]=='I'&&h[7]=='I';
    if(!le && !(h[6]=='M'&&h[7]=='M'))return 1;
    if(u16(h+8,le)!=42)return 1;
    uint32_t off=u32(h+10,le),base=pos+6,size=len-6;
    if(off>size || size-off<2)return 1;
    uint8_t nbuf[2];if(!at(f,base+off,nbuf,2))return 1;
    unsigned count=u16(nbuf,le);off+=2;
    if(count>(size-off)/12 || count>512)return 1;
    for(unsigned i=0;i<count;i++){
        uint8_t e[12];
        if(!at(f,base+off+12*i,e,12))break;
        if(u16(e,le)==0x112 && u16(e+2,le)==3 && u32(e+4,le)==1){
            unsigned o=u16(e+8,le);return o>=1&&o<=8?o:1;
        }
        watchdog_update();
    }
    return 1;
}
bool GUI_ProbeJpeg(FIL *f,GUI_ImageInfo *i){
    *i=(GUI_ImageInfo){0,0,1};
    uint8_t b[6];
    if(!at(f,0,b,2)||b[0]!=0xff||b[1]!=0xd8)return false;
    uint32_t pos=2;uint64_t start=time_us_64();
    for(unsigned markers=0;markers<256 && pos<MAX_JPEG_HEADER;markers++){
        if(time_us_64()-start>2000000ull)return false;
        watchdog_update();
        if(!at(f,pos++,b,1)||b[0]!=0xff)return false;
        unsigned fill=0;
        do{
            if(++fill>64 || pos>=MAX_JPEG_HEADER || !at(f,pos++,b,1))return false;
        }while(b[0]==0xff);
        uint8_t marker=b[0];
        if(marker==0xd9||marker==0xda||marker==0||marker==0xd8)return false;
        if(marker==0x01||(marker>=0xd0&&marker<=0xd7))continue;
        if(!at(f,pos,b,2))return false;
        uint32_t segment=u16(b,false);
        if(segment<2 || (uint64_t)pos+segment>f_size(f))return false;
        uint32_t data=pos+2,len=segment-2;
        if(marker==0xe1 && i->orientation==1)i->orientation=exif(f,data,len);
        // Baseline JPEG only, consistent with TJpgDec.
        if(marker==0xc0){
            if(len<6||!at(f,data,b,6)||b[0]!=8)return false;
            i->height=u16(b+1,false);i->width=u16(b+3,false);
            return i->width&&i->height&&(uint64_t)i->width*i->height<=24u*1024u*1024u;
        }
        pos+=segment;
    }
    return false;
}
static bool ext(const char *path,const char *suffix){
    size_t n=strlen(path),m=strlen(suffix);
    if(n<=m)return false;
    for(unsigned k=0;k<m;k++)if(tolower((unsigned char)path[n-m+k])!=suffix[k])return false;
    return true;
}
bool GUI_ImageProbe(const char *path,GUI_ImageInfo *i){
    *i=(GUI_ImageInfo){0,0,1};
    static FIL f; // one synchronous metadata probe, no nested calls
    if(f_open(&f,path,FA_READ)!=FR_OK)return false;
    bool ok=false;uint8_t b[54];
    if(f_size(&f)>64u*1024u*1024u){f_close(&f);return false;}
    if(ext(path,".jpg")||ext(path,".jpeg")){
        ok=GUI_ProbeJpeg(&f,i);
    }else if(ext(path,".png")){
        static const uint8_t sig[8]={137,80,78,71,13,10,26,10};
        if(at(&f,0,b,33)&&!memcmp(b,sig,8)&&u32(b+8,false)==13&&!memcmp(b+12,"IHDR",4)){
            i->width=u32(b+16,false);i->height=u32(b+20,false);
            ok=i->width&&i->height&&i->width<=8192&&i->height<=8192&&
                (uint64_t)i->width*i->height<=24u*1024u*1024u && b[26]==0&&b[27]==0&&b[28]==0;
        }
    }else if(ext(path,".bmp")){
        if(at(&f,0,b,54)&&b[0]=='B'&&b[1]=='M'&&u32(b+14,true)>=40&&
            u16(b+26,true)==1&&u16(b+28,true)==24&&u32(b+30,true)==0){
            i->width=u32(b+18,true);i->height=u32(b+22,true);
            uint64_t stride=((uint64_t)i->width*3+3)&~3ull;
            uint32_t offset=u32(b+10,true);
            ok=i->width&&i->height&&i->width<=800&&i->height<=800&&
               offset>=54&&(uint64_t)offset+stride*i->height<=f_size(&f);
        }
    }
    f_close(&f);return ok;
}
