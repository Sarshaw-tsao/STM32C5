#ifndef C5_DMA_H
#define C5_DMA_H
#include "stm32c5_common.h"
void initDMA_DshotPWM(void);
void initDMA_ADC(void);
void initDMA_UART(void);
void enableDMA_DshotPWM(void);
void enableDMA_ADC(void);
void enableDMA_UART(void);
void doDshotCorrection(void);
#endif
