#ifndef __BUZZER_H
#define __BUZZER_H
/*
BUZZER		PD7
1	ON
0	OFF
*/
#include "stm32f4xx_conf.h"

extern void buzzer_init(void);

extern void buzzer_on(void);

extern void buzzer_off(void);

#endif







