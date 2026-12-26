#include "png_stream.h"
#include <stdio.h>
#include <stdlib.h>
typedef struct {FILE *in; unsigned long pixels; unsigned rows; unsigned tick;} test_ctx;
static bool rd(void *ctx,void *out,size_t n){return fread(out,1,n,((test_ctx*)ctx)->in)==n;}
static bool tick(void *ctx){((test_ctx*)ctx)->tick++;return true;}
static bool row(void *ctx,const pp_png_info *info,uint32_t y,const uint8_t *p){
    test_ctx *c=ctx;
    if(y!=c->rows++)return false;
    for(unsigned x=0;x<info->width;x++){
        uint8_t rgb[3];
        if(!pp_png_rgb(info,p,x,rgb))return false;
        if(fwrite(rgb,1,3,stdout)!=3)return false;
        c->pixels++;
    }
    return true;
}
int main(int argc,char **argv){
    if(argc!=2)return 100;
    FILE *f=fopen(argv[1],"rb");if(!f)return 101;
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    test_ctx c={.in=f};
    pp_png_io io={&c,rd,tick,row};
    pp_png_result r=pp_png_decode(&io,(size_t)n);
    fclose(f);
    fprintf(stderr,"%d %s; %u rows, %lu pixels\n",r,pp_png_error(r),c.rows,c.pixels);
    return r;
}
