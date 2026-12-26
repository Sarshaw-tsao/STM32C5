#ifndef C5_LED0_H
#define C5_LED0_H
#include "stm32c5_common.h"
void init_led0(void);
void set_led0(uint8_t on);
void toggle_led0(void);
void init_rgb_led(void);
void set_rgb_led(uint8_t r,uint8_t g,uint8_t b);
#endif
