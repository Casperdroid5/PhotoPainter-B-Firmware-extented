#ifndef PP_SETTINGS_H
#define PP_SETTINGS_H
#include <stdbool.h>
#include <stdint.h>
#include "GUI_Dither.h"
#include "PP_Slides.h"
#define PP_INTERVAL_DEFAULT 720u
#define PP_INTERVAL_MAX 10080u
typedef struct {
    uint16_t interval_minutes;
    bool random_order;
    bool fit;
    bool black_background;
    GUI_DitherConfig ink;
    bool image_cache;
    bool precache_usb;
    PP_PortraitMode portrait_mode;
    uint16_t portrait_divider;
    bool portrait_divider_black;
} PP_Settings;
extern PP_Settings pp_settings;
void PP_SettingsDefaults(PP_Settings *s);
/* Mutable text: # or ; comments, LF/CRLF, optional UTF-8 BOM.
 * Bad lines preserve the existing value. Returns count of rejected lines. */
unsigned PP_SettingsParse(PP_Settings *s, char *text);
void PP_SettingsLoad(void);
void PP_SettingsApply(void);
#endif
