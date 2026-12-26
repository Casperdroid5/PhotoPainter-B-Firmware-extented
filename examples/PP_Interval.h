#ifndef PP_INTERVAL_H
#define PP_INTERVAL_H
#include <stdbool.h>
#include <stdint.h>
#include "waveshare_PCF85063.h"
/* Valid range 1..10080 min; 0 = no automatic wake-up. */
bool PP_IntervalPlan(uint16_t minutes,Time_data *base,Time_data *alarm);
#endif
