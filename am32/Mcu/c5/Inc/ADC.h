#ifndef C5_ADC_H
#define C5_ADC_H
#include "stm32c5_common.h"
uint32_t LPADC_GetGainConvResult(float gainAdjustment);
void calibADC(void);
void enableADC(void);
void initADC(void);
void startADCConversion(void);
void ADC_DMA_Callback(void);
int16_t computeTemperature(uint16_t a,uint16_t b);
#endif
