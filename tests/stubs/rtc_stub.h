#include <stdint.h>
#include <stdio.h>
#define UBYTE uint8_t
#define UWORD uint16_t
#define UDOUBLE uint32_t
uint8_t I2C_Read_Byte(uint8_t);
void I2C_Write_Byte(uint8_t,uint8_t);
void DEV_Delay_ms(uint32_t);
