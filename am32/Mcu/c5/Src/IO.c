#include "main.h"
volatile char send_telemetry; volatile int16_t degrees_celsius;
uint16_t ADC_raw_volts; uint16_t servo_low_threshold=1100;
uint16_t servo_high_threshold=1900; uint16_t servo_neutral=1500;
uint8_t servo_dead_band=25;
void changeToOutput(void){GPIO_REG(GPIOA_BASE,0x00)=(GPIO_REG(GPIOA_BASE,0x00)&~(3UL<<30))|(1UL<<30);}
void changeToInput(void){GPIO_REG(GPIOA_BASE,0x00)&=~(3UL<<30);}
void receiveDshotDma(void){changeToInput();}
void sendDshotDma(void){/* bidir TX stage TBD, PA15 USART1_TX AF11 */}
uint8_t getInputPinState(void){return (GPIO_REG(GPIOA_BASE,0x10)>>SIG_PIN)&1UL;}
static void pull(uint32_t v){GPIO_REG(GPIOA_BASE,0x0C)=(GPIO_REG(GPIOA_BASE,0x0C)&~(3UL<<30))|(v<<30);}
void setInputPullDown(void){pull(2);}
void setInputPullUp(void){pull(1);}
void setInputPullNone(void){pull(0);}
