#ifndef PICO_STDLIB_STUB_H
#define PICO_STDLIB_STUB_H
#include <stdint.h>
#include <time.h>
static inline uint64_t time_us_64(void){struct timespec t;timespec_get(&t,TIME_UTC);return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;}

#endif
