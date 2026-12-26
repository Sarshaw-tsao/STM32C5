#ifndef C5_PERIPHERALS_H
#define C5_PERIPHERALS_H
#include "stm32c5_common.h"
void initAfterJump(void);
void initCorePeripherals(void);
void SystemInit(void);
void SystemClock_Config(void);
void initGPIO(void);
void initSPI(void);
void enableCorePeripherals(void);
#endif
