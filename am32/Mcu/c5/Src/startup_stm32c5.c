#include "stm32c5_common.h"
extern uint32_t _estack,_sdata,_edata,_sidata,_sbss,_ebss;
int main(void);
void SystemInit(void);
void Reset_Handler(void){
 uint32_t *s=&_sidata,*d=&_sdata;
 while(d<&_edata) *d++=*s++;
 for(d=&_sbss;d<&_ebss;d++) *d=0;
 SystemInit(); main(); for(;;){}
}
void Default_Handler(void){for(;;){}}
__attribute__((section(".isr_vector"),used))
static const void *vectors[]={
 &_estack,Reset_Handler,Default_Handler,Default_Handler,
 Default_Handler,Default_Handler,Default_Handler,0,0,0,0,
 Default_Handler,Default_Handler,0,Default_Handler,Default_Handler,
};
__attribute__((section(".file_name"),used))
static const char file_name[32]="STM32C5";
__attribute__((section(".app_version"),used))
static const char app_version[]="AM32_STM32C5_V0.1";
