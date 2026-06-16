#ifndef __BUTTON_H
#define __BUTTON_H
/*
KEY0		PF9
KEY1		PF8
KEY2		PF7
0		DOWN
1		UP
*/
#include "stm32f4xx_conf.h"

extern void button_init(void);

extern int button_status(int nu);

#endif





