/* Ink-vivid: original neutral/cool output plus continuous warm-ink mixing.
 * Runtime is integer-only; the warm table is generated offline from a
 * reference panel, not a measurement of every individual screen. */
#include "GUI_Dither.h"
#include "GUI_ImageTarget.h"
#include "GUI_WarmLUT.h"
#include <string.h>

static uint16_t vl,vt,vw,vh,cw,ch,dx,dy;
static bool view_active,view_black;
void GUI_DitherClearViewport(void){view_active=false;dx=dy=0;}
void GUI_DitherSetViewport(uint16_t canvas_w,uint16_t canvas_h,uint16_t left,
                           uint16_t top,uint16_t width,uint16_t height,bool black){
    GUI_DitherClearViewport();
    if(!width||!height||(unsigned)left+width>canvas_w||(unsigned)top+height>canvas_h)return;
    vw=width;vh=height;vl=left;vt=top;cw=canvas_w;ch=canvas_h;view_black=black;
    view_active=width!=canvas_w || height!=canvas_h;
}
void GUI_DitherPaintPixel(uint16_t x,uint16_t y,uint16_t color){
    GUI_ImageTargetPaintPixel(x+dx,y+dy,color);
}
static const uint8_t codes[6]={0,1,2,3,5,6};
static const uint8_t ink_virtual[6][3]={
    {0,0,0},{255,255,255},{255,245,0},{225,22,10},{15,60,220},{35,180,50}
};
static GUI_DitherConfig cfg=GUI_DITHER_CONFIG_DEFAULT;
static uint8_t tone_lut[256];
static bool lut_ready;
static uint8_t luma_rows[2][800]; // 1600 bytes, re-used between images
/* Additional warm-only area-coverage error rows: 9,624 bytes. Three
 * independent components; red is inferred from the conserved total.
 * Baseline RGB error remains separate so cooler pixels stay unchanged. */
static int16_t warm_errors[2][(800+GUI_DITHER_ROW_PAD)*3];
static inline int clamp255(int v){return v<0?0:v>255?255:v;}
static inline int clampi(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static inline int abs_i(int a){return a<0?-a:a;}
static inline int luma8(const uint8_t *p){return (77*p[0]+150*p[1]+29*p[2]+128)>>8;}
static int base_tone(int v){
    int boost=(v*(255-v)+512)/1024;
    int contrast=(v*(255-v)*(v-128))/65536;
    return clamp255(v+boost+contrast);
}
GUI_DitherConfig GUI_DitherDefaults(void){return (GUI_DitherConfig)GUI_DITHER_CONFIG_DEFAULT;}
static void make_lut(void){
    for(int v=0;v<256;++v){
        int z=base_tone(v);
        z=128+(z-128)*(int)cfg.contrast/100;
        z=(z*(int)cfg.brightness+50)/100;
        tone_lut[v]=(uint8_t)clamp255(z);
    }
    // Preserve literal black and white endpoints even at other settings.
    tone_lut[0]=0;tone_lut[255]=255;
    lut_ready=true;
}
void GUI_DitherSetConfig(const GUI_DitherConfig *config){
    if(config){
        cfg=*config;
        cfg.saturation=clampi(cfg.saturation,0,250);
        cfg.contrast=clampi(cfg.contrast,50,160);
        cfg.brightness=clampi(cfg.brightness,50,150);
        cfg.dither_strength=clampi(cfg.dither_strength,0,100);
        cfg.sharpness=clampi(cfg.sharpness,0,100);
    }else cfg=GUI_DitherDefaults();
    make_lut();
}
const GUI_DitherConfig *GUI_DitherGetConfig(void){return &cfg;}
const char *GUI_DitherModeName(void){return "ink-vivid";}
/* Exact equivalent of weighted squared distances: remove the common v^2
 * term. The dot products use constant coefficients, avoiding 18 squares. */
static const struct {int r,g,b,bias;} ink_score[6]={
    {0,0,0,0},
    {1530,2040,1530,650250},
    {1530,1960,0,435175},
    {1350,176,60,154111},
    {90,480,1320,160275},
    {210,1440,300,140775}
};
static unsigned ink_match(const int v[3],unsigned mask){
    unsigned best=0;int bests=-2147483647;
    for(unsigned i=0;i<6;++i){
        if(!(mask&(1u<<i)))continue;
        int s=ink_score[i].r*v[0]+ink_score[i].g*v[1]+ink_score[i].b*v[2]-ink_score[i].bias;
        if(s>bests){bests=s;best=i;}
    }
    return best;
}
static inline int ink_residual(int e,unsigned gain,unsigned deadband){
    int a=abs_i(e);
    if(a<=(int)deadband)return 0;
    a-=(int)deadband;
    if(a>112)a=112;
    a=(a*(int)gain+50)/100;
    return e<0?-a:a;
}
/* Tetrahedral interpolation on the 17^3 grid: four vertices, integer
 * weights summing to 16. The last grid coordinate is the 255 endpoint. */
static void warm_lookup(const int rgb[3],int w[4]){
    static const unsigned stride[3]={289,17,1};
    unsigned frac[3],order[3]={0,1,2},idx=0;
    for(unsigned k=0;k<3;++k){
        unsigned x=(unsigned)rgb[k];
        idx+=(x>>4)*stride[k];
        frac[k]=x==255?16:x&15u;
    }
    for(unsigned a=0;a<2;++a)for(unsigned b=a+1;b<3;++b)
        if(frac[order[b]]>frac[order[a]]){
            unsigned t=order[a];order[a]=order[b];order[b]=t;
        }
    unsigned f0=frac[order[0]],f1=frac[order[1]],f2=frac[order[2]];
    const uint8_t *a=warm_lut[idx];
    idx+=stride[order[0]];const uint8_t *b=warm_lut[idx];
    idx+=stride[order[1]];const uint8_t *c=warm_lut[idx];
    idx+=stride[order[2]];const uint8_t *d=warm_lut[idx];
    int total=0;
    for(unsigned k=0;k<3;++k){
        w[k]=(int)((a[k]*(16-f0)+b[k]*(f0-f1)+c[k]*(f1-f2)+d[k]*f2+8)>>4);
        total+=w[k];
    }
    /* Independent rounding can exceed 255 by one. Correct the largest
     * component so the total remains exact and red is never negative. */
    if(total>255){
        unsigned k=0;
        for(unsigned j=1;j<3;++j)if(w[j]>w[k])k=j;
        w[k]-=total-255;total=255;
    }
    w[3]=255-total;
}
static inline int min_i(int a,int b){return a<b?a:b;}
/* 0..255 linear transition between two channel thresholds. */
static inline int ramp(int v,int lo,int hi){
    if(v<=lo)return 0;
    if(v>=hi)return 255;
    return (v-lo)*255/(hi-lo);
}
/* Blend towards an almost-native pigment or the baseline near the neutral
 * boundary. Preserve solid red/yellow graphics without hard hue switches.
 * Each operation conserves the total coverage of 255. */
static inline void warm_blend(int w[4],unsigned ink,int amount){
    if(amount<=0)return;
    if(amount>=255){
        for(unsigned i=0;i<4;++i)w[i]=i==ink?255:0;
        return;
    }
    int total=0;
    for(unsigned i=0;i<3;++i){
        w[i]=(w[i]*(255-amount)+(i==ink?255*amount:0)+127)/255;
        total+=w[i];
    }
    if(total>255){
        unsigned k=0;
        for(unsigned j=1;j<3;++j)if(w[j]>w[k])k=j;
        w[k]-=total-255;total=255;
    }
    w[3]=255-total;
}
static unsigned warm_match(const uint8_t *p,int delta,int chroma,
                           unsigned baseline,unsigned gain,
                           int16_t *cur,int16_t *next,int x,int dir){
    /* Default 168 is the legacy saturation control; warmth now targets
     * unboosted source colours, so the existing default maps to 100%.
     * Contrast/brightness and optional local detail remain adjustable. */
    int sat=((int)cfg.saturation*100+84)/168;
    int mid2=(int)p[0]+p[2];
    int rgb[3],w[4];
    for(unsigned k=0;k<3;++k){
        int z=(mid2*100+(2*(int)p[k]-mid2)*sat+100)/200;
        z=clamp255(z);
        z=128+(z-128)*(int)cfg.contrast/100;
        z=(z*(int)cfg.brightness+50)/100;
        rgb[k]=clamp255(z+delta);
    }
    warm_lookup(rgb,w);
    int red=min_i(ramp(rgb[0],200,220),min_i(255-ramp(rgb[1],35,65),255-ramp(rgb[2],35,65)));
    int yellow=min_i(ramp(rgb[0],190,220),ramp(rgb[1],165,190));
    yellow=min_i(yellow,min_i(255-ramp(rgb[2],35,65),255-ramp(abs_i(rgb[0]-rgb[1]),50,80)));
    if(red)warm_blend(w,3,red);
    if(yellow)warm_blend(w,2,yellow);
    if(chroma<40)warm_blend(w,baseline,255-ramp(chroma,18,40));

    /* Error diffusion in area-coverage space, not in sRGB. Three stored
     * errors imply a fourth equal-and-opposite error, maintaining the sum.
     * Default 72 uses full coverage diffusion. Settings below 72 reduce
     * feedback; 0 selects the greatest desired pigment with no diffusion.
     * Bound residuals to +/-255, so a row slot receives at most
     * 16*255=4080 in either direction and cannot overflow int16_t. */
    int v[4],sum=0;unsigned best=0;
    for(unsigned k=0;k<3;++k){
        v[k]=w[k]+cur[3*(x+1)+k]/16;sum+=v[k];
        if(v[k]>v[best])best=k;
    }
    v[3]=255-sum;
    if(v[3]>v[best])best=3;
    unsigned strength=(gain*100+36)/72;
    if(strength>100)strength=100;
    if(strength)for(unsigned k=0;k<3;++k){
        int e=clampi(v[k]-(best==k?255:0),-255,255);
        if(strength!=100)e=e*(int)strength/100;
        cur[3*(x+1+dir)+k]+=7*e;
        next[3*(x+1-dir)+k]+=3*e;
        next[3*(x+1)+k]+=5*e;
        next[3*(x+1+dir)+k]+=e;
    }
    return best;
}
/* Automatic local tone/detail adaptation, not a second image histogram pass.
 * Luminance-only high boost from left, right and preceding row; bounded
 * shadow lift and less chromatic diffusion over nearly flat regions. */
static void ink_row(uint16_t tw,uint16_t th,uint16_t y,const uint8_t *rgb,
                    int16_t *ec,int16_t *en){
    if(!lut_ready)make_lut();
    bool local=cfg.auto_enhance||cfg.sharpness;
    uint8_t *lum=luma_rows[y&1],*above=luma_rows[(y&1)^1];
    if(local)for(unsigned x=0;x<tw;++x)lum[x]=(uint8_t)luma8(rgb+3*x);
    memset(en,0,(tw+2u)*3*sizeof(int16_t));
    int16_t *wc=warm_errors[y&1],*wn=warm_errors[(y&1)^1];
    if(y==0 && tw<=800)memset(wc,0,(tw+2u)*3*sizeof(int16_t));
    if(tw<=800)memset(wn,0,(tw+2u)*3*sizeof(int16_t));
    int dir=(y&1)?-1:1;
    for(int step=0;step<tw;++step){
        int x=dir>0?step:tw-1-step;
        const uint8_t *p=rgb+3*x;
        int lo=p[0],hi=p[0];
        for(unsigned k=1;k<3;++k){if(p[k]<lo)lo=p[k];if(p[k]>hi)hi=p[k];}
        int luma=local?lum[x]:luma8(p);
        int delta=0;
        unsigned gain=cfg.dither_strength;
        if(local){
            int l=x?lum[x-1]:luma;
            int r=x+1<tw?lum[x+1]:luma;
            int u=y?above[x]:luma;
            int detail=(abs_i(luma-l)+abs_i(luma-r)+abs_i(luma-u)+1)/3;
            if(cfg.sharpness){
                int avg=(l+r+u+1)/3;
                delta=clampi((luma-avg)*(int)cfg.sharpness/100,-18,18);
            }
            if(cfg.auto_enhance){
                // Mild lift of non-black shadows, fades smoothly to zero
                // in highlights. No per-line histogram brightness jumps.
                int lift=luma<64?luma*12/64:luma<160?(160-luma)*12/96:0;
                delta+=lift;
                // Don't amplify extremely fine background grain.
                if(detail<=5)gain=(gain*90+50)/100;
            }
        }
        bool gray=hi-lo<=18 || cfg.saturation==0 ||
                  (cfg.saturation<100&&(hi-lo)*(int)cfg.saturation<=1800);
        int v[3],er[3];
        int16_t *cur=ec+3*(x+1);
        unsigned best;
        bool improve_warm=false;
        if(gray){
            int tone=clamp255(tone_lut[luma]+delta);
            int level=(tone*tone+127)/255;
            if(luma<=24)level=0;
            if(luma>=240)level=255;
            int carry=(77*cur[0]+150*cur[1]+29*cur[2])/256;
            int g=clamp255(level+carry/16);
            best=g>=128?1:0;
            // Keep the baseline neutral response (95% at gain=72).
            unsigned gg=(cfg.dither_strength*95+36)/72;
            if(gg>100)gg=100;
            int e=ink_residual(g-(best?255:0),gg,2);
            er[0]=er[1]=er[2]=e;
        }else{
            bool warm=p[0]>=p[1]&&p[1]>=p[2];
            improve_warm=warm && tw<=800;
            int sat=cfg.saturation;
            if(warm&&hi-lo<115&&sat>100)sat=100+(sat-100)*28/68;
            int mid2=lo+hi;
            int cap=(mid2<=255?mid2:510-mid2)*100;
            if(sat*(hi-lo)>cap)sat=cap/(hi-lo);
            for(unsigned k=0;k<3;++k){
                int z=(mid2*100+(2*(int)p[k]-mid2)*sat+100)/200;
                v[k]=clamp255((int)tone_lut[clamp255(z)]+delta+cur[k]/16);
            }
            /* Keep this baseline calculation solely for its RGB error
             * propagation: existing cooler/neutral output is identical.
             * Warm output below uses the new continuous four-ink mix. */
            bool warm_muted=warm && hi-lo<125 && 5*(p[1]-p[2])<3*(hi-lo);
            best=ink_match(v,warm_muted?0x0bu:warm?0x0fu:0x3fu);
            for(unsigned k=0;k<3;++k)
                er[k]=ink_residual(v[k]-ink_virtual[best][k],gain,6);
        }
        unsigned display_ink=improve_warm?
            warm_match(p,delta,hi-lo,best,gain,wc,wn,x,dir):best;
        GUI_DitherPaintPixel(tw-1-x,th-1-y,codes[display_ink]);
        if(cfg.dither_strength)for(unsigned k=0;k<3;++k){
            int e=er[k];
            ec[(x+1+dir)*3+k]+=7*e;
            en[(x+1-dir)*3+k]+=3*e;
            en[(x+1)*3+k]+=5*e;
            en[(x+1+dir)*3+k]+=e;
        }
    }
}

void GUI_DitherRow(uint16_t tw, uint16_t th, uint16_t oy, const uint8_t *rgb,
                   int16_t *ec, int16_t *en) {
    dx=dy=0;
    if(view_active && tw==cw && th==ch){
        uint16_t color=view_black?0:1;
        if(oy<vt || oy>=(unsigned)vt+vh){
            for(unsigned x=0;x<tw;x++)GUI_ImageTargetPaintPixel(tw-1-x,th-1-oy,color);
            return;
        }
        for(unsigned x=0;x<vl;x++)GUI_ImageTargetPaintPixel(tw-1-x,th-1-oy,color);
        for(unsigned x=vl+vw;x<tw;x++)GUI_ImageTargetPaintPixel(tw-1-x,th-1-oy,color);
        dx=tw-vl-vw;dy=th-vt-vh;
        rgb+=vl*3u;
        tw=vw;th=vh;oy-=vt;
    }
    ink_row(tw,th,oy,rgb,ec,en);
}
