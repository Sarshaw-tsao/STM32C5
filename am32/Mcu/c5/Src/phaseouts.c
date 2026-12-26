#include "main.h"
/* Gate pins undecided: all phase outputs are safe
 * no-ops. Do NOT connect motor power. */
void allOff(void){}
void comStep(char s){(void)s;}
void fullBrake(void){}
void allpwm(void){}
void proportionalBrake(void){}
void twoChannelForward(void){}
void twoChannelReverse(void){}
