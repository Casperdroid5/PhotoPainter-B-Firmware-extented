#ifndef GUI_DITHER_H
#define GUI_DITHER_H
#include <stdint.h>
#include <stdbool.h>

/* One ink-first converter. Values are percentages, sharpness 0..100. */
typedef struct {
    uint16_t saturation,contrast,brightness,dither_strength,sharpness;
    bool auto_enhance,detect_preprocessed;
} GUI_DitherConfig;
#define GUI_DITHER_CONFIG_DEFAULT {168,100,100,72,0,false,true}
GUI_DitherConfig GUI_DitherDefaults(void);
void GUI_DitherSetConfig(const GUI_DitherConfig *config);
const GUI_DitherConfig *GUI_DitherGetConfig(void);
const char *GUI_DitherModeName(void);
void GUI_DitherSetViewport(uint16_t canvas_w,uint16_t canvas_h,
                           uint16_t left,uint16_t top,uint16_t width,uint16_t height,bool black);
void GUI_DitherClearViewport(void);
void GUI_DitherPaintPixel(uint16_t x,uint16_t y,uint16_t color);
#define GUI_DITHER_ROW_PAD 2
/* Two error rows only; caller swaps after each output row. */
void GUI_DitherRow(uint16_t tw,uint16_t th,uint16_t oy,const uint8_t *rgb,
                   int16_t *ec,int16_t *en);
#endif
