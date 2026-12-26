#ifndef __MAIN_H
#define __MAIN_H
#include "stm32c5_common.h"
#include <targets.h>
#include "ADC.h"
#include "comparator.h"
#include "DMA.h"
#include "flexpwm.h"
#include "IO.h"
#include "phaseouts.h"
#include "serial_telemetry.h"
#include "timers.h"
#include "apa102.h"
#include "led0.h"
#ifdef USE_ADC_INPUT
#define ADCDataDMA_size 5
#else
#define ADCDataDMA_size 4
#endif
#ifndef NVIC_PRIORITYGROUP_0
#define NVIC_PRIORITYGROUP_0 ((uint32_t)0x00000007)
#define NVIC_PRIORITYGROUP_1 ((uint32_t)0x00000006)
#define NVIC_PRIORITYGROUP_2 ((uint32_t)0x00000005)
#define NVIC_PRIORITYGROUP_3 ((uint32_t)0x00000004)
#define NVIC_PRIORITYGROUP_4 ((uint32_t)0x00000003)
#endif
#endif
