#ifndef C5_TIMERS_H
#define C5_TIMERS_H
#include "stm32c5_common.h"
#define RELOAD_WATCHDOG_COUNTER() do{}while(0)
#define SET_AND_ENABLE_COM_INT(time) do{(void)(time);}while(0)
#define ENABLE_COM_TIMER_INT() do{}while(0)
#define DISABLE_COM_TIMER_INT() do{}while(0)
#define COM_TIMER_RELOAD_VALUE (0U)
#define START_COM_TIMER_PERIODIC(time) do{(void)(time);}while(0)
#define STOP_COM_TIMER_PERIODIC(time) do{(void)(time);}while(0)
#define SET_INTERVAL_TIMER_COUNT(t) do{(void)(t);}while(0)
#define INTERVAL_TIMER_COUNT (DWT_CYCCNT/48U)
void MX_IWDG_Init(void);
void initDshotPWMTimer(void);
void initComTimer(void);
void initIntervalTimer(void);
void initSystickTimer(void);
void initDelayTimer(void);
void initTenKHzTimer(void);
void enableDshotPWMTimer(void);
void enableComTimer(void);
void enableIntervalTimer(void);
void enableSystickTimer(void);
void enableTenKHzTimer(void);
void resetInputCaptureTimer(void);
#endif
