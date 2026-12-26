#include "PP_Settings.h"
#include "GUI_Resize.h"
#include "run_File.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

PP_Settings pp_settings={PP_INTERVAL_DEFAULT,true,false,false,GUI_DITHER_CONFIG_DEFAULT,true,true,PP_PORTRAIT_PAIR,2,true};
#define CONFIG_MAX 2048u

void PP_SettingsDefaults(PP_Settings *s){
    *s=(PP_Settings){PP_INTERVAL_DEFAULT,true,false,false,GUI_DITHER_CONFIG_DEFAULT,true,true,PP_PORTRAIT_PAIR,2,true};
}
static char *trim(char *s){
    while(isspace((unsigned char)*s))s++;
    char *e=s+strlen(s);
    while(e>s && isspace((unsigned char)e[-1]))*--e=0;
    return s;
}
static bool number(const char *s,uint16_t *value){
    unsigned n=0;
    if(!*s)return false;
    while(*s){
        if(*s<'0'||*s>'9')return false;
        n=n*10u+(unsigned)(*s++-'0');
        if(n>PP_INTERVAL_MAX)return false;
    }
    *value=(uint16_t)n;return true;
}
static bool bounded(const char *s,uint16_t *value,unsigned lo,unsigned hi){
    uint16_t n;
    if(!number(s,&n)||n<lo||n>hi)return false;
    *value=n;return true;
}
static bool yesno(const char *s,bool *v){
    if(!strcmp(s,"true"))*v=true;
    else if(!strcmp(s,"false"))*v=false;
    else return false;
    return true;
}
static bool parse_line(PP_Settings *s,char *line){
    char *comment=strpbrk(line,"#;");
    if(comment)*comment=0;
    char *key=trim(line);
    if(!*key)return true;
    char *eq=strchr(key,'=');
    if(!eq)return false;
    *eq=0;
    key=trim(key);char *val=trim(eq+1);
    if(!strcmp(key,"interval_minutes") || !strcmp(key,"refresh_minutes"))
        return number(val,&s->interval_minutes);
    if(!strcmp(key,"profile"))return !strcmp(val,"ink-vivid");
    if(!strcmp(key,"saturation"))return bounded(val,&s->ink.saturation,0,250);
    if(!strcmp(key,"contrast"))return bounded(val,&s->ink.contrast,50,160);
    if(!strcmp(key,"brightness"))return bounded(val,&s->ink.brightness,50,150);
    if(!strcmp(key,"dither_strength"))return bounded(val,&s->ink.dither_strength,0,100);
    if(!strcmp(key,"sharpness"))return bounded(val,&s->ink.sharpness,0,100);
    if(!strcmp(key,"auto_enhance"))return yesno(val,&s->ink.auto_enhance);
    if(!strcmp(key,"detect_preprocessed"))return yesno(val,&s->ink.detect_preprocessed);
    if(!strcmp(key,"image_cache"))return yesno(val,&s->image_cache);
    if(!strcmp(key,"precache_usb"))return yesno(val,&s->precache_usb);
    if(!strcmp(key,"play_order")){
        if(!strcmp(val,"random"))s->random_order=true;
        else if(!strcmp(val,"sequential"))s->random_order=false;
        else return false;
        return true;
    }
    if(!strcmp(key,"image_fit")){
        if(!strcmp(val,"cover"))s->fit=false;
        else if(!strcmp(val,"fit"))s->fit=true;
        else return false;
        return true;
    }
    if(!strcmp(key,"portrait_mode")){
        if(!strcmp(val,"auto"))s->portrait_mode=PP_PORTRAIT_AUTO;
        else if(!strcmp(val,"pair"))s->portrait_mode=PP_PORTRAIT_PAIR;
        else if(!strcmp(val,"skip"))s->portrait_mode=PP_PORTRAIT_SKIP;
        else return false;
        return true;
    }
    if(!strcmp(key,"portrait_divider")){
        uint16_t n;
        if(!number(val,&n)||n>16)return false;
        s->portrait_divider=n;return true;
    }
    if(!strcmp(key,"portrait_divider_color")){
        if(!strcmp(val,"white"))s->portrait_divider_black=false;
        else if(!strcmp(val,"black"))s->portrait_divider_black=true;
        else return false;
        return true;
    }
    if(!strcmp(key,"background")){
        if(!strcmp(val,"white"))s->black_background=false;
        else if(!strcmp(val,"black"))s->black_background=true;
        else return false;
        return true;
    }
    return false;
}
unsigned PP_SettingsParse(PP_Settings *s,char *text){
    unsigned errors=0,line=0;
    if(strlen(text)>=3 && (unsigned char)text[0]==0xef &&
       (unsigned char)text[1]==0xbb && (unsigned char)text[2]==0xbf)text+=3;
    while(*text){
        char *end=strchr(text,'\n');
        if(end)*end=0;
        line++;
        if(!parse_line(s,text)){
            printf("[SETTINGS] line %u ignored (invalid or unknown)\r\n",line);
            errors++;
        }
        if(!end)break;
        text=end+1;
    }
    return errors;
}
/* Read-only, bounded files. No writes or polling during battery sleep. */
static bool read_text(const char *path,char *buf,unsigned capacity){
    FIL fil;
    FRESULT fr=f_open(&fil,path,FA_READ);
    if(fr!=FR_OK)return false;
    UINT n=0;uint64_t size=f_size(&fil);
    bool ok=size<capacity && f_read(&fil,buf,(UINT)size,&n)==FR_OK &&
            n==size && memchr(buf,0,n)==NULL;
    f_close(&fil);
    if(ok)buf[n]=0;
    else printf("[SETTINGS] couldn't read %s (size, I/O or binary data)\r\n",path);
    return ok;
}
void PP_SettingsApply(void){
    GUI_DitherSetConfig(&pp_settings.ink);
    GUI_ResizeSetFit(pp_settings.fit,pp_settings.black_background);
    PlayMode=pp_settings.random_order?3:1;
    printf("[SETTINGS] interval_minutes=%u, play_order=%s, profile=%s, image_fit=%s, background=%s\r\n",
           (unsigned)pp_settings.interval_minutes,pp_settings.random_order?"random":"sequential",
           GUI_DitherModeName(),pp_settings.fit?"fit":"cover",pp_settings.black_background?"black":"white");
    printf("[SETTINGS] saturation=%u, contrast=%u, brightness=%u, dither_strength=%u, sharpness=%u, auto_enhance=%s, detect_preprocessed=%s, image_cache=%s, precache_usb=%s\r\n",
            pp_settings.ink.saturation,pp_settings.ink.contrast,pp_settings.ink.brightness,
            pp_settings.ink.dither_strength,pp_settings.ink.sharpness,
            pp_settings.ink.auto_enhance?"true":"false",pp_settings.ink.detect_preprocessed?"true":"false",
            pp_settings.image_cache?"true":"false",pp_settings.precache_usb?"true":"false");
    printf("[SETTINGS] portrait_mode=%s, portrait_divider=%u, portrait_divider_color=%s\r\n",
        pp_settings.portrait_mode==PP_PORTRAIT_PAIR?"pair":pp_settings.portrait_mode==PP_PORTRAIT_SKIP?"skip":"auto",
        (unsigned)pp_settings.portrait_divider,pp_settings.portrait_divider_black?"black":"white");
}
void PP_SettingsLoad(void){
    PP_SettingsDefaults(&pp_settings);
    static char buf[CONFIG_MAX+1];
    run_mount();
    if(read_text("0:/settings.txt",buf,sizeof buf)){
        PP_SettingsParse(&pp_settings,buf);
    }
    run_unmount();
    PP_SettingsApply();
}
