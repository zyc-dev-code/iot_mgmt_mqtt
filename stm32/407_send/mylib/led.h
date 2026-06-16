#ifndef __LED_H
#define __LED_H
/*
LED0		PG9
LED1		PE4
LED2		PE3
0	ON	
1	OFF
*/
#include "stm32f4xx_conf.h"

extern void led_init(void);

extern void led_on(int nu);

extern void led_off(int nu);

#endif









