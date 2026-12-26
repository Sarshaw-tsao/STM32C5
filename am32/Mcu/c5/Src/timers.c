#include "main.h"
/* TIM2 dual capture PA15 AF1 (app v0.11): CCR1 rising,
 * CCR2 falling same TI1. DMA capture stage TBD. */
void initDshotPWMTimer(void){
 RCC_APB1LENR|=(1UL<<0);
 GPIO_REG(GPIOA_BASE,0x00)=(GPIO_REG(GPIOA_BASE,0x00)&~(3UL<<30))|(2UL<<30);
 GPIO_REG(GPIOA_BASE,0x24)=(GPIO_REG(GPIOA_BASE,0x24)&~(0xFUL<<28))|(1UL<<28);
 TIM2_REG(0x18)=(1UL<<0)|(2UL<<8);
 TIM2_REG(0x20)=(1UL<<0)|(1UL<<4)|(1UL<<5);
 TIM2_REG(0x28)=0; TIM2_REG(0x2C)=0xFFFFFFFFUL;
 TIM2_REG(0x14)=1UL; TIM2_REG(0x00)|=1UL;
}
void resetInputCaptureTimer(void){TIM2_REG(0x24)=0;}
void MX_IWDG_Init(void){}
void initComTimer(void){}
void initIntervalTimer(void){}
void initSystickTimer(void){}
void initDelayTimer(void){}
void initTenKHzTimer(void){}
void enableDshotPWMTimer(void){TIM2_REG(0x00)|=1UL;}
void enableComTimer(void){}
void enableIntervalTimer(void){}
void enableSystickTimer(void){}
void enableTenKHzTimer(void){}
