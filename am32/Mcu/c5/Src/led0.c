#include "main.h"
void init_led0(void){c5_gpio_init();}
void set_led0(uint8_t on){GPIO_REG(GPIOA_BASE,0x18)=on?(1UL<<LED_PIN_C5):(1UL<<(LED_PIN_C5+16));}
void toggle_led0(void){static uint8_t s;s=!s;set_led0(s);}
void init_rgb_led(void){init_led0();}
void set_rgb_led(uint8_t r,uint8_t g,uint8_t b){set_led0(r||g||b);}
