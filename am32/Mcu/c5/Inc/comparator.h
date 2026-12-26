#ifndef C5_COMPARATOR_H
#define C5_COMPARATOR_H
#include "stm32c5_common.h"
void initComp0(void);
void initComp1(void);
void enableComparator(void);
void disableComparators(void);
uint8_t getCompOutputLevel(void);
void maskPhaseInterrupts(void);
void enableCompInterrupts(void);
void changeCompInput(void);
extern volatile char rising;
extern char step;
#endif
