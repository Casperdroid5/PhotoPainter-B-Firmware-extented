#include "PP_Settings.h"
#include "PP_Interval.h"
#include "GUI_Resize.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int PlayMode;
void run_mount(void){}
void run_unmount(void){}
void Paint_SetRotate(uint16_t rotation){(void)rotation;}
void Paint_SetPixel(uint16_t x,uint16_t y,uint16_t c){(void)x;(void)y;(void)c;}
static uint8_t regs[256];
uint8_t I2C_Read_Byte(uint8_t reg){return regs[reg];}
void I2C_Write_Byte(uint8_t reg,uint8_t v){
    if(reg>=SECOND_ALARM_REG && reg<=WEEKDAY_ALARM_REG && !(v&0x80))
        assert(!(regs[CONTROL_2_REG]&0x80)); // alarm interrupt disabled while programming
    regs[reg]=v;
}
void DEV_Delay_ms(uint32_t ms){(void)ms;}
int main(int argc,char **argv){
    PP_Settings s;PP_SettingsDefaults(&s);
    assert(s.interval_minutes==720 && s.random_order && !s.fit && !s.black_background);
    assert(s.ink.saturation==168 && s.ink.contrast==100 && s.ink.brightness==100 &&
        s.ink.dither_strength==72 && s.ink.sharpness==0 && !s.ink.auto_enhance && s.ink.detect_preprocessed);
    assert(s.image_cache && s.precache_usb && s.portrait_mode==PP_PORTRAIT_PAIR &&
        s.portrait_divider==2 && s.portrait_divider_black);
    if(argc==2){
        // The SD settings shipped with the release must parse to the firmware defaults.
        PP_Settings file;PP_SettingsDefaults(&file);
        FILE *f=fopen(argv[1],"r");assert(f);
        char buf[2049];size_t n=fread(buf,1,sizeof(buf)-1,f);
        assert(!ferror(f)&&feof(f));fclose(f);buf[n]=0;
        assert(PP_SettingsParse(&file,buf)==0);
        assert(file.interval_minutes==s.interval_minutes && file.random_order==s.random_order &&
            file.fit==s.fit && file.black_background==s.black_background &&
            file.ink.saturation==s.ink.saturation && file.ink.contrast==s.ink.contrast &&
            file.ink.brightness==s.ink.brightness && file.ink.dither_strength==s.ink.dither_strength &&
            file.ink.sharpness==s.ink.sharpness && file.ink.auto_enhance==s.ink.auto_enhance &&
            file.ink.detect_preprocessed==s.ink.detect_preprocessed &&
            file.image_cache==s.image_cache && file.precache_usb==s.precache_usb &&
            file.portrait_mode==s.portrait_mode && file.portrait_divider==s.portrait_divider &&
            file.portrait_divider_black==s.portrait_divider_black);
        puts("PASS: release SD file matches compiled-in defaults");
    }
    char a[]="\xef\xbb\xbf# example\r\n interval_minutes = 75 ; test\r\nplay_order=sequential\nprofile=ink-vivid\nimage_fit=fit\nbackground=black";
    assert(PP_SettingsParse(&s,a)==0);
    assert(s.interval_minutes==75 && !s.random_order && s.fit && s.black_background);
    GUI_DitherSetConfig(&s.ink);assert(!strcmp(GUI_DitherModeName(),"ink-vivid"));
    char b[]="interval_minutes=-1\nrefresh_minutes=10081\ninterval_minutes=99999999999999\ninterval_minutes=2.5\nplay_order=unknown\nprofile=oops\nimage_fit=unknown\nbackground=red\nnoequals";
    assert(PP_SettingsParse(&s,b)==9);assert(s.interval_minutes==75 && !s.random_order && s.fit && s.black_background);
    char c[]="interval_minutes=0\ninterval_minutes=1\ninterval_minutes=10080";
    assert(PP_SettingsParse(&s,c)==0&&s.interval_minutes==10080);
    char portraits[]="portrait_mode=pair\nportrait_divider=5\nportrait_divider_color=white";
    assert(PP_SettingsParse(&s,portraits)==0&&s.portrait_mode==PP_PORTRAIT_PAIR&&s.portrait_divider==5&&!s.portrait_divider_black);
    char bad_portraits[]="portrait_mode=oops\nportrait_divider=17\nportrait_divider_color=red";
    assert(PP_SettingsParse(&s,bad_portraits)==3&&s.portrait_mode==PP_PORTRAIT_PAIR&&s.portrait_divider==5&&!s.portrait_divider_black);
    char ink[]="saturation=165\ncontrast=110\nbrightness=105\ndither_strength=72\nsharpness=10\nauto_enhance=true\ndetect_preprocessed=false\nimage_cache=false";
    assert(PP_SettingsParse(&s,ink)==0&&s.ink.saturation==165&&s.ink.contrast==110&&s.ink.brightness==105&&s.ink.sharpness==10&&s.ink.auto_enhance&&!s.ink.detect_preprocessed&&!s.image_cache);
    char bad_ink[]="saturation=251\ncontrast=49\nbrightness=151\ndither_strength=101\nsharpness=-1\nauto_enhance=yes\nimage_cache=off";
    assert(PP_SettingsParse(&s,bad_ink)==7);
    char cache_on[]="image_cache=true\nprecache_usb=true";
    assert(PP_SettingsParse(&s,cache_on)==0 && s.image_cache && s.precache_usb);
    char bulk[]="precache_usb=false";assert(PP_SettingsParse(&s,bulk)==0&&!s.precache_usb);
    char bad_bulk[]="precache_usb=maybe";assert(PP_SettingsParse(&s,bad_bulk)==1&&!s.precache_usb);
    Time_data base,alarm;
    assert(!PP_IntervalPlan(0,&base,&alarm) && !PP_IntervalPlan(10081,&base,&alarm));
    for(unsigned m=1;m<=10080;m++){
        assert(PP_IntervalPlan(m,&base,&alarm));
        assert(base.days==1 && base.hours==0 && base.minutes==0 && base.seconds==0);
        assert(alarm.months==1 && alarm.years==base.years);
        assert((alarm.days-1)*1440u+alarm.hours*60u+alarm.minutes==m);
        assert(alarm.hours<24 && alarm.minutes<60 && alarm.seconds==0);
        regs[CONTROL_2_REG]=0xc0; // previous alarm asserted
        rtcRunAlarm(base,alarm);
        assert(regs[WEEKDAY_ALARM_REG]==0x80 && regs[CONTROL_2_REG]==0x80);
        assert(BcdToDec(regs[DAY_ALARM_REG])==alarm.days);
        assert(BcdToDec(regs[HOUR_ARARM_REG])==alarm.hours);
        assert(BcdToDec(regs[MINUTES_ALARM_REG])==alarm.minutes);
        assert(BcdToDec(regs[SECOND_ALARM_REG])==0);
        PCF85063_alarm_Time_Disable();
        assert(!(regs[CONTROL_2_REG]&0xc0));
        for(unsigned r=SECOND_ALARM_REG;r<=WEEKDAY_ALARM_REG;r++)assert(regs[r]&0x80);
    }
    puts("PASS: valid/bad settings, BOM/CRLF/comments, all 10080 minute intervals, simulated RTC registers and disable");
    return 0;
}
