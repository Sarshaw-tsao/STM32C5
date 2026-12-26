#ifndef C5_APA102_H
#define C5_APA102_H
#include "stm32c5_common.h"
void init_apa102(void);
void send_LED_RGB(uint8_t r,uint8_t g,uint8_t b);
#endif
