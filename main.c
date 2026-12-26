#include "EPD_Test.h"   // Examples
#include "run_File.h"

#include "led.h"
#include "waveshare_PCF85063.h" // RTC
#include "DEV_Config.h"
#include "usb_disk.h"   // USB disk mode (SD card as a USB drive)

#include "PP_Settings.h"
#include "PP_Interval.h"
#include "PP_BulkCache.h"

extern const char *fileList;
static PP_BulkCache bulk;
static bool bulk_input_pending,bulk_power_lost,bulk_long_press;
static uint64_t bulk_press_start;

// VBUS means external USB power, not necessarily an active charging cycle.
// Latch an interruption so a short NEXT press or power drop isn't lost
// while an image is being decoded or while an SD write is finishing.
static bool bulk_continue(void){
    if(!DEV_Digital_Read(VBUS))bulk_power_lost=true;
    if(!DEV_Digital_Read(BAT_STATE)){
        uint64_t now=time_us_64();
        if(!bulk_press_start)bulk_press_start=now;
        bulk_input_pending=true;
        if(now-bulk_press_start>=(uint64_t)USB_DISK_HOLD_MS*1000u)bulk_long_press=true;
    }else bulk_press_start=0;
    return !bulk_power_lost&&!bulk_input_pending;
}
static float bulk_voltage(void){
    return adc_read()*(3.3f/(1<<12))*3.0f;
}

// S1 OFF: manual-only hardware route. S1 ON: RTC wake on BAT_STATE.
/*
Mode 0: Automatically get pic folder names and sort them
Mode 1: Automatically get pic folder names but not sorted
Mode 2: pic folder name is not automatically obtained, users need to create fileList.txt file and write the picture name in TF card by themselves
Mode 3: Automatically get pic folder names and play randomly
*/
int PlayMode = 3;


float measureVBAT(void)
{
    float Voltage=0.0;
    const float conversion_factor = 3.3f / (1 << 12);
    uint16_t result = adc_read();
    Voltage = result * conversion_factor * 3;
    printf("Raw value: 0x%03x, voltage: %f V\n", result, Voltage);
    return Voltage;
}

void chargeState_callback() 
{
    if(DEV_Digital_Read(VBUS)) {
        if(!DEV_Digital_Read(CHARGE_STATE)) {  // is charging
            ledCharging();
        }
        else {  // charge complete
            ledCharged();
        }
    }
}

static void rearm_refresh(void)
{
    Time_data base,alarm;
    if(!PP_IntervalPlan(pp_settings.interval_minutes,&base,&alarm)){
        PCF85063_alarm_Time_Disable();
        PCF85063_clear_alarm_flag();
        printf("[RTC] automatic refresh disabled (manual NEXT only)\r\n");
        return;
    }
    rtcRunAlarm(base,alarm);
    printf("[RTC] next automatic wake in %u minutes (day %u %02u:%02u:%02u)\r\n",
           (unsigned)pp_settings.interval_minutes,(unsigned)alarm.days,
           (unsigned)alarm.hours,(unsigned)alarm.minutes,(unsigned)alarm.seconds);
}

static void run_display(char hasCard)
{
    // Do not let an old RTC event assert BAT_STATE during the display.
    PCF85063_alarm_Time_Disable();
    PCF85063_clear_alarm_flag();
    if(hasCard) {
        setFilePath();
        EPD_7in3e_display_slide(pathName,secondPathName,portraitSlide,measureVBAT());
    } else {
        printf("led_ON_PWR...\r\n");
        EPD_7in3e_display(measureVBAT());
    }
    DEV_Delay_ms(100);
    rearm_refresh();
}

int main(void)
{
    char isCard = 0;

    // USB disk mode: hold NEXT for 3 s while on USB (or while plugging in USB)
    usb_disk_boot_t bootMode = usb_disk_boot_check();
    if(bootMode == USB_DISK_BOOT_ENTER) {
        usb_disk_run(); // never returns
    }
  
    printf("Init...\r\n");
    if(DEV_Module_Init() != 0) {  // DEV init
        return -1;
    }
    
    DEV_SetStage(STAGE_BOOT, 0);
    watchdog_enable(8*1000, 1);   // 8s
    DEV_Delay_ms(1000);
    PCF85063_init();    // RTC init
    PCF85063_alarm_Time_Disable();
    PCF85063_clear_alarm_flag();
    gpio_set_irq_enabled_with_callback(CHARGE_STATE, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true, chargeState_callback);

    if(measureVBAT() < 3.1) {   // battery power is low
        printf("low power ...\r\n");
        PCF85063_alarm_Time_Disable();
        ledLowPower();  // LED flash for Low power
        powerOff(); // BAT off
        return 0;
    }
    else {
        printf("work ...\r\n");
        ledPowerOn();
    }

    DEV_SetStage(STAGE_SD_SCAN, 0);
    const char *lastExit = usb_disk_last_exit();
    if(lastExit) {
        printf("%s\r\n", lastExit);
    }

    if(!sdTest()) 
    {
        isCard = 1;
        PP_SettingsLoad();
        if(lastExit) {
            sdAppendLog(lastExit);
        }
        if(PlayMode == 0)
        {
            printf("Mode 0\r\n");
            sdScanDir(bootMode==USB_DISK_BOOT_REFRESH);
            file_sort();
        }
        if(PlayMode == 1 || PlayMode == 3)
        {
            printf("Mode %d\r\n", PlayMode);
            sdScanDir(bootMode==USB_DISK_BOOT_REFRESH);
        }
        if(PlayMode == 2)
        {
            printf("Mode 2\r\n");
            file_cat();
        }
        
    }
    else 
    {
        isCard = 0;
        PP_SettingsDefaults(&pp_settings);
        PP_SettingsApply();
    }

    if(!DEV_Digital_Read(VBUS)) {    // no charge state
        run_display(isCard);
    }
    else {  // charge state
        chargeState_callback();
        if(bootMode == USB_DISK_BOOT_REFRESH) {    // just left USB disk mode: show the new pictures
            printf("back from USB disk mode\r\n");
            run_display(isCard);
        } else {
            rearm_refresh();
        }
    }

    uint64_t bulk_retry_after=0;
    bool bulk_low_reported=false;
    while(true) {
        DEV_SetStage(STAGE_IDLE, 0);
        while(DEV_Digital_Read(VBUS)) {
            if(bulk_input_pending||!DEV_Digital_Read(BAT_STATE)) {  // NEXT or RTC with S1 ON
                bool observed=bulk_input_pending;
                bool long_seen=bulk_long_press;
                bulk_input_pending=bulk_long_press=false;
                // RTC asserts a level until AF is cleared. Do not interpret an
                // RTC event as a three-second NEXT hold and enter USB storage.
                // With S1 OFF, RTC_INT is low instead, and NEXT stays manual.
                if(pp_settings.interval_minutes && DEV_Digital_Read(RTC_INT) && PCF85063_get_alarm_flag()){
                    bulk_press_start=0;
                    printf("[RTC] timed refresh while on USB\r\n");
                    run_display(isCard);
                    DEV_SetStage(STAGE_IDLE,0);
                    continue;
                }
                // short press: next picture; long press: USB disk mode
                int heldMs=long_seen?USB_DISK_HOLD_MS:0;
                if(observed&&bulk_press_start&&!DEV_Digital_Read(BAT_STATE)){
                    uint64_t elapsed=(time_us_64()-bulk_press_start)/1000u;
                    heldMs=elapsed>=USB_DISK_HOLD_MS?USB_DISK_HOLD_MS:(int)elapsed;
                }
                bulk_press_start=0;
                while(DEV_Digital_Read(VBUS)&&!DEV_Digital_Read(BAT_STATE) && heldMs < USB_DISK_HOLD_MS) {
                    DEV_Delay_ms(20);
                    heldMs += 20;
                }
                if(!DEV_Digital_Read(VBUS))break;
                if(heldMs >= USB_DISK_HOLD_MS) {
                    usb_disk_request_and_reboot();  // never returns
                }
                printf("key interrupt\r\n");
                run_display(isCard);
                DEV_SetStage(STAGE_IDLE, 0);
            }
            // Only NORMAL charging mode owns the SD filesystem here.
            // USB mass-storage mode is a separate boot path, never concurrent.
            // Refresh/button events above take priority over bulk conversion.
            if(isCard&&pp_settings.image_cache&&pp_settings.precache_usb&&
                !bulk.done&&scanFileNum>0&&time_us_64()>=bulk_retry_after&&
                DEV_Digital_Read(VBUS)){
                if(bulk_voltage()<3.55f){
                    if(!bulk_low_reported)printf("[PRECACHE] waiting for battery >= 3.55 V\r\n");
                    bulk_low_reported=true;
                    bulk_retry_after=time_us_64()+5000000ull;
                }else{
                    bulk_low_reported=false;
                    bulk_power_lost=false;
                    DEV_SetStage(STAGE_PRECACHE,(UWORD)bulk.visited);
                    bool progressed=PP_BulkCacheStep(&bulk,&pp_settings,fileList,
                                                     (unsigned)scanFileNum,bulk_continue);
                    DEV_SetStage(STAGE_IDLE,0);
                    // Do not wait between cached slides; always return to input
                    // and VBUS handling before beginning another slide.
                    if(progressed||bulk_input_pending||bulk_power_lost)continue;
                }
            }
            DEV_Delay_ms(200);  // responsive normal idle
        }

        printf("power off ...\r\n");
        powerOff(); // BAT off: on battery this cuts our own power

        // Still running: USB was plugged in meanwhile (e.g. during the e-paper
        // refresh) and is powering the board. Don't return from main() (the
        // firmware would stop and the key would do nothing); re-latch the
        // battery and go back to the charging loop instead.
        DEV_Delay_ms(500);
        if(DEV_Digital_Read(VBUS)) {
            printf("USB plugged in during power off, staying on\r\n");
            DEV_Digital_Write(BAT_OFF, 1);
            chargeState_callback();
            // The rare USB reconnect during shutdown starts a fresh scan.
            // Completed cache entries are quickly skipped.
            bulk=(PP_BulkCache){0};
            bulk_input_pending=bulk_power_lost=bulk_long_press=false;
            bulk_retry_after=bulk_press_start=0;
        }
    }

    return 0;
}
