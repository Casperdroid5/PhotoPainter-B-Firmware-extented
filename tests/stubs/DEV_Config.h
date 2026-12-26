#ifndef DEV_CONFIG_STUB_H
#define DEV_CONFIG_STUB_H
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
enum {STAGE_PNG_DECODE,STAGE_JPG_DECODE,STAGE_BMP_READ,STAGE_EPD_INIT,STAGE_EPD_REFRESH,STAGE_PRECACHE};
static inline void DEV_SetStage(int a,int b){(void)a;(void)b;}
#endif
