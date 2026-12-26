#include "main.h"
#include "peripherals.h"
void c5_delay_us(uint32_t us){uint32_t t0=DWT_CYCCNT;while((uint32_t)(DWT_CYCCNT-t0)<us*48U){}}
void c5_gpio_init(void){
 RCC_AHB2ENR|=(1UL<<0)|(1UL<<2);
 /* PA4 analog (C532EB multibond), PA5 LED output, PA15 input */
 GPIO_REG(GPIOA_BASE,0x00)=(GPIO_REG(GPIOA_BASE,0x00)&~((3UL<<8)|(3UL<<10)|(3UL<<30)))|(3UL<<8)|(1UL<<10);
#ifndef STM32C532EB
 GPIO_REG(GPIOC_BASE,0x00)&=~(3UL<<(BTN_PIN_C5*2));
 GPIO_REG(GPIOC_BASE,0x0C)=(GPIO_REG(GPIOC_BASE,0x0C)&~(3UL<<(BTN_PIN_C5*2)))|(1UL<<(BTN_PIN_C5*2));
#endif
}
uint8_t c5_button_pressed(void){
#ifdef STM32C532EB
 return 0;
#else
 return ((GPIO_REG(GPIOC_BASE,0x10)>>BTN_PIN_C5)&1UL)==0;
#endif
}
void SystemInit(void){SCB_VTOR=0x08004000UL;DEMCR|=(1UL<<24);DWT_CTRL|=1UL;}
void SystemClock_Config(void){/* HSI reset SYSCLK 48 MHz, verified */}
void initGPIO(void){c5_gpio_init();}
void initSPI(void){}
void initAfterJump(void){SystemInit();c5_gpio_init();}
void initCorePeripherals(void){SystemInit();c5_gpio_init();}
void enableCorePeripherals(void){}
