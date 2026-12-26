#ifndef C5_PHASEOUTS_H
#define C5_PHASEOUTS_H
#include "stm32c5_common.h"
void allOff(void);
void comStep(char newStep);
void fullBrake(void);
void allpwm(void);
void proportionalBrake(void);
void twoChannelForward(void);
void twoChannelReverse(void);
#endif
