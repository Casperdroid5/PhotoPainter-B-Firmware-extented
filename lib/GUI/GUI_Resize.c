/* Streaming separable bicubic, Catmull-Rom a=-0.5. Uses the same pixel-centre
 * geometry, support widening for reduction, edge normalization and horizontal
 * before vertical order as Pillow RGB resize, with Q14 coefficients rather
 * than Pillow's Q22 to keep RP2350 memory use bounded.
 */
#include "GUI_Resize.h"
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#define Q 16384
#define SUM_SLOTS 5
#define ROW_SLOTS 4
#define MAX_AXIS_TAPS 48000u
typedef struct { uint32_t first, count, offset; } Span;
typedef struct { Span *sp; int16_t *weights; } Axis;
struct GUI_Resize {
    uint32_t sw,sh;
    uint16_t tw,th,next,canvas_w,canvas_h,output_y;
    GUI_Viewport viewport;
    uint8_t *pad;
    Axis x,y;
    bool down_y, passthrough;
    uint8_t *horizontal,*out;
    int32_t *sums;
    uint8_t *rows;
    GUI_ResizeOutput output;
    void *user;
};
static bool fit_mode,black_border;
void GUI_ResizeSetFit(bool fit,bool black){fit_mode=fit;black_border=black;}
bool GUI_ResizeIsFit(void){return fit_mode;}
bool GUI_ResizeBlackBorder(void){return black_border;}
GUI_Viewport GUI_ResizeViewport(const GUI_Resize *s){
    return s?s->viewport:(GUI_Viewport){0,0,0,0,false};
}
/* Fit mode writes padding rows and the centered content as a streaming row.
 * No full source or destination image, and no SD writes. */
static bool emit_row(GUI_Resize *s,uint16_t y,const uint8_t *rgb){
    if(!s->pad){
        if(!s->output(s->user,y,rgb))return false;
        s->output_y++;return true;
    }
    unsigned n=s->canvas_w*3u;
    unsigned target=s->viewport.top+y;
    memset(s->pad,s->viewport.black?0:255,n);
    while(s->output_y<target){
        if(!s->output(s->user,s->output_y,s->pad))return false;
        s->output_y++;
    }
    memcpy(s->pad+s->viewport.left*3u,rgb,s->tw*3u);
    if(!s->output(s->user,s->output_y,s->pad))return false;
    s->output_y++;
    if(y+1==s->th){
        memset(s->pad,s->viewport.black?0:255,n);
        while(s->output_y<s->canvas_h){
            if(!s->output(s->user,s->output_y,s->pad))return false;
            s->output_y++;
        }
    }
    return true;
}
static double kernel(double x) {
    if (x<0) x=-x;
    if (x<1) return ((1.5*x-2.5)*x)*x+1;
    if (x<2) return (((-0.5*x+2.5)*x-4)*x)+2;
    return 0;
}
static bool make_axis(Axis *a,uint32_t src,uint32_t scaled,uint32_t crop,uint16_t target,GUI_ResizeTick tick,void *user) {
    a->sp=calloc(target,sizeof(Span));
    if(!a->sp || !src || !scaled)return false;
    double scale=(double)src/scaled, fs=scale>1?scale:1, support=2*fs;
    uint32_t total=0;
    for(uint32_t o=0;o<target;o++){
        if(tick && (o%16==0) && !tick(user))return false;
        double center=(crop+o+0.5)*scale;
        int64_t lo=(int64_t)(center-support+0.5), hi=(int64_t)(center+support+0.5);
        if(lo<0)lo=0;
        if(hi>src)hi=src;
        if(hi<=lo || (uint64_t)(hi-lo)>MAX_AXIS_TAPS-total)return false;
        a->sp[o]=(Span){(uint32_t)lo,(uint32_t)(hi-lo),total};
        total+=(uint32_t)(hi-lo);
    }
    a->weights=malloc(total*sizeof(int16_t));
    if(!a->weights)return false;
    for(uint32_t o=0;o<target;o++){
        if(tick && (o%16==0) && !tick(user))return false;
        Span p=a->sp[o];
        double center=(crop+o+0.5)*scale;
        double sum=0;
        for(uint32_t k=0;k<p.count;k++)sum+=kernel((p.first+k-center+0.5)/fs);
        if(sum<=0)return false;
        for(uint32_t k=0;k<p.count;k++){
            double w=Q*kernel((p.first+k-center+0.5)/fs)/sum;
            a->weights[p.offset+k]=(int16_t)(w<0?w-0.5:w+0.5);
        }
    }
    return true;
}
static uint8_t quantize(int32_t sum) {
    sum+=Q/2;
    if(sum<=0)return 0;
    if(sum>=255*Q)return 255;
    return (uint8_t)(sum/Q);
}
GUI_Resize *GUI_ResizeCreate(uint32_t sw,uint32_t sh,uint16_t tw,uint16_t th,
                            GUI_ResizeOutput output,GUI_ResizeTick tick,void *user) {
    if(!sw||!sh||!tw||!th||tw>800||th>800||!output)return NULL;
    GUI_Resize *s=calloc(1,sizeof *s);
    if(!s)return NULL;
    s->sw=sw;s->sh=sh;s->canvas_w=tw;s->canvas_h=th;s->output=output;s->user=user;
    s->viewport=(GUI_Viewport){0,0,tw,th,black_border};
    uint64_t rw,rh;
    if(fit_mode){
        if((uint64_t)tw*sh<=(uint64_t)th*sw){
            rw=tw;rh=(uint64_t)sh*tw/sw;if(!rh)rh=1;
        }else{
            rh=th;rw=(uint64_t)sw*th/sh;if(!rw)rw=1;
        }
        s->viewport=(GUI_Viewport){(uint16_t)((tw-rw)/2),(uint16_t)((th-rh)/2),
                                  (uint16_t)rw,(uint16_t)rh,black_border};
        if(rw!=tw || rh!=th){
            s->pad=malloc(tw*3u);
            if(!s->pad)goto fail;
        }
        tw=(uint16_t)rw;th=(uint16_t)rh;
    }else if((uint64_t)tw*sh>=(uint64_t)th*sw){
        rw=tw;rh=(uint64_t)sh*tw/sw;
    }else{
        rh=th;rw=(uint64_t)sw*th/sh;
    }
    s->tw=tw;s->th=th;
    if(sw==tw && sh==th){s->passthrough=true;return s;}
    if(rw<tw || rh<th || rw>UINT32_MAX || rh>UINT32_MAX)goto fail;
    /* Python floor division of a negative paste offset corresponds to ceil crop.
     * Fit has no crop and independently rounds content dimensions to pixels. */
    if(!make_axis(&s->x,sw,(uint32_t)rw,(uint32_t)((rw-tw+1)/2),tw,tick,user) ||
       !make_axis(&s->y,sh,(uint32_t)rh,(uint32_t)((rh-th+1)/2),th,tick,user))goto fail;
    s->down_y=sh>=rh;
    s->horizontal=malloc(tw*3u);
    s->out=malloc(tw*3u);
    if(s->down_y)s->sums=calloc(SUM_SLOTS*tw*3u,sizeof(int32_t));
    else s->rows=malloc(ROW_SLOTS*tw*3u);
    if(!s->horizontal||!s->out||(!s->sums&&!s->rows))goto fail;
    return s;
fail:
    GUI_ResizeFree(s);return NULL;
}
bool GUI_ResizeNeedsRow(const GUI_Resize *s,uint32_t y) {
    return s && s->next<s->th && (s->passthrough || y>=s->y.sp[s->next].first);
}
static void horizontal(GUI_Resize *s,const uint8_t *rgb) {
    for(unsigned x=0;x<s->tw;x++){
        Span p=s->x.sp[x];const int16_t *w=s->x.weights+p.offset;
        int32_t v[3]={0,0,0};
        const uint8_t *in=rgb+3u*p.first;
        for(uint32_t k=0;k<p.count;k++,in+=3){
            int a=w[k];
            v[0]+=a*in[0];v[1]+=a*in[1];v[2]+=a*in[2];
        }
        for(unsigned c=0;c<3;c++)s->horizontal[3*x+c]=quantize(v[c]);
    }
}
bool GUI_ResizePush(GUI_Resize *s,uint32_t y,const uint8_t *rgb) {
    if(!s||y>=s->sh)return false;
    if(!GUI_ResizeNeedsRow(s,y))return true;
    if(!rgb)return false;
    if(s->passthrough){
        if(y!=s->next || !emit_row(s,s->next,rgb))return false;
        s->next++;return true;
    }
    horizontal(s,rgb);
    unsigned n=s->tw*3u;
    if(s->down_y){
        unsigned initial=s->next;
        for(unsigned oy=initial;oy<s->th;oy++){
            Span p=s->y.sp[oy];
            if(p.first>y)break;
            if(oy-initial>=SUM_SLOTS || y>=p.first+p.count)return false;
            int32_t *acc=s->sums+(oy%SUM_SLOTS)*n;
            if(y==p.first)memset(acc,0,n*sizeof(int32_t));
            int w=s->y.weights[p.offset+y-p.first];
            if(w)for(unsigned k=0;k<n;k++)acc[k]+=w*s->horizontal[k];
            if(y==p.first+p.count-1){
                if(oy!=s->next)return false;
                for(unsigned k=0;k<n;k++)s->out[k]=quantize(acc[k]);
                if(!emit_row(s,(uint16_t)oy,s->out))return false;
                s->next++;
            }
        }
    }else{
        memcpy(s->rows+(y%ROW_SLOTS)*n,s->horizontal,n);
        while(s->next<s->th){
            Span p=s->y.sp[s->next];
            if(p.first+p.count-1>y)break;
            if(p.count>ROW_SLOTS || y-p.first>=ROW_SLOTS)return false;
            for(unsigned k=0;k<n;k++){
                int32_t v=0;
                for(uint32_t j=0;j<p.count;j++)
                    v+=s->y.weights[p.offset+j]*s->rows[((p.first+j)%ROW_SLOTS)*n+k];
                s->out[k]=quantize(v);
            }
            if(!emit_row(s,s->next,s->out))return false;
            s->next++;
        }
    }
    return true;
}
bool GUI_ResizeComplete(const GUI_Resize *s){return s&&s->next==s->th&&s->output_y==s->canvas_h;}
void GUI_ResizeFree(GUI_Resize *s){
    if(!s)return;
    free(s->x.sp);free(s->x.weights);free(s->y.sp);free(s->y.weights);
    free(s->pad);free(s->horizontal);free(s->out);free(s->sums);free(s->rows);free(s);
}
