#ifndef C5_IO_H
#define C5_IO_H
#include "stm32c5_common.h"
void changeToOutput(void);
void changeToInput(void);
void receiveDshotDma(void);
void sendDshotDma(void);
uint8_t getInputPinState(void);
void setInputPullDown(void);
void setInputPullUp(void);
void setInputPullNone(void);
extern volatile char send_telemetry;
extern volatile int16_t degrees_celsius;
extern uint16_t ADC_raw_volts;
extern uint16_t servo_low_threshold;
extern uint16_t servo_high_threshold;
extern uint16_t servo_neutral;
extern uint8_t servo_dead_band;
#endif
