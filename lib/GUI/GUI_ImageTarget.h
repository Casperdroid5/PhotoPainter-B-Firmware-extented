#ifndef GUI_IMAGE_TARGET_H
#define GUI_IMAGE_TARGET_H
#include <stdint.h>
#include <stdbool.h>
void GUI_ImageTargetClear(void);
bool GUI_ImageTargetSet(uint16_t left,uint16_t top,uint16_t width,uint16_t height);
bool GUI_ImageTargetIsRegion(void);
void GUI_ImageTargetPrepare(uint32_t sw,uint32_t sh,uint8_t orientation,uint16_t *tw,uint16_t *th);
void GUI_ImageTargetPaintPixel(uint16_t x,uint16_t y,uint16_t color);
#endif
