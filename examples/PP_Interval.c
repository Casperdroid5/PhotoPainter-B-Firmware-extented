#include "PP_Interval.h"
bool PP_IntervalPlan(uint16_t minutes,Time_data *base,Time_data *alarm){
    if(!base || !alarm || minutes==0 || minutes>10080)return false;
    *base=(Time_data){24,1,1,0,0,0};
    *alarm=(Time_data){24,1,(uint16_t)(1+minutes/1440),
                       (uint16_t)((minutes/60)%24),(uint16_t)(minutes%60),0};
    return true;
}
