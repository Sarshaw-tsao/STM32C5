#ifndef C5_SERIAL_TELEMETRY_H
#define C5_SERIAL_TELEMETRY_H
#include "stm32c5_common.h"
void telem_UART_Init(void);
void enable_telem_UART(void);
void send_telem_DMA(uint8_t bytes);
void telem_UART_Init_CH4(void);
void send_telem_DMA_CH4(void);
#endif
