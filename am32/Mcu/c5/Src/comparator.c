#include "main.h"
/* Comparator pins undecided: safe stubs. */
volatile char rising; char step;
void initComp0(void){}
void initComp1(void){}
void enableComparator(void){}
void disableComparators(void){}
uint8_t getCompOutputLevel(void){return 0;}
void maskPhaseInterrupts(void){}
void enableCompInterrupts(void){}
void changeCompInput(void){}
