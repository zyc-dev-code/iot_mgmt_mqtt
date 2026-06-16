#ifndef __SWITCH_H
#define __SWITCH_H
/*
SWITCH0		PB7
SWITCH1		PB6
SWITCH2		PG7
1	ON	
0	OFF
*/
#include "stm32f4xx_conf.h"

extern void switch_init(void);

extern void switch_on(int nu);

extern void switch_off(int nu);

#endif




