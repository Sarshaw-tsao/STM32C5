#ifndef STM32C5_COMMON_H
#define STM32C5_COMMON_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* Register map verified in app/bootloader bring-up
 * (RM0522): GPIOA 0x42020000, GPIOC +0x800,
 * RCC 0x44020C00, TIM2 0x40000000. HSI 48 MHz. */
#define RCC_AHB2ENR  (*(volatile uint32_t *)0x44020C8CUL)
#define RCC_APB1LENR (*(volatile uint32_t *)0x44020C9CUL)
#define GPIOA_BASE   0x42020000UL
#define GPIOC_BASE   0x42020800UL
#define GPIO_REG(base,off) (*(volatile uint32_t *)((base)+(off)))
#define TIM2_BASE    0x40000000UL
#define TIM2_REG(off) (*(volatile uint32_t *)(TIM2_BASE+(off)))
#define DEMCR      (*(volatile uint32_t *)0xE000EDFCUL)
#define DWT_CTRL   (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT (*(volatile uint32_t *)0xE0001004UL)
#define SCB_VTOR   (*(volatile uint32_t *)0xE000ED08UL)
#define SIG_PIN 15UL
#define LED_PIN_C5 5UL
#define BTN_PIN_C5 13UL
static inline void __disable_irq(void){__asm volatile("cpsid i":::"memory");}
static inline void __enable_irq(void){__asm volatile("cpsie i":::"memory");}
static inline uint32_t __get_PRIMASK(void){uint32_t v;__asm volatile("mrs %0, primask":"=r"(v));return v;}
static inline void modifyReg32(volatile uint32_t*r,uint32_t c,uint32_t s){*r=(*r&~c)|s;}
void c5_gpio_init(void);
uint8_t c5_button_pressed(void);
void c5_delay_us(uint32_t us);
#endif
