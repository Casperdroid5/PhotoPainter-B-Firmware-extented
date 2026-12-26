#ifndef __GUI_PAINT_H
#define __GUI_PAINT_H
#include "DEV_Config.h"
#define ROTATE_0 0
#define ROTATE_90 90
void Paint_SetRotate(uint16_t rotation);
void Paint_SetPixel(uint16_t x,uint16_t y,uint16_t color);
#endif
