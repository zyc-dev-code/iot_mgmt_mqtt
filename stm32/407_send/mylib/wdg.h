#ifndef __WDG_H
#define __WDG_H

#include "stm32f4xx_conf.h"

extern void wdg_init(int ms);

extern void feed_dog(void);

#endif




