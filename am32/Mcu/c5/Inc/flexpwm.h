#ifndef C5_FLEXPWM_H
#define C5_FLEXPWM_H
#include "stm32c5_common.h"
#define SET_PRESCALER_PWM(p) do{(void)(p);}while(0)
#define SET_ACTUAL_PRESCALER_PWM(p) do{(void)(p);}while(0)
#define SET_AUTO_RELOAD_PWM(v) do{(void)(v);}while(0)
#define SET_DUTY_CYCLE_ALL(v) do{(void)(v);}while(0)
void initFlexPWM(void);
void enableFlexPWM(void);
void setPWMCompare1(uint16_t v);
void setPWMCompare2(uint16_t v);
void setPWMCompare3(uint16_t v);
void generatePwmTimerEvent(void);
#endif
