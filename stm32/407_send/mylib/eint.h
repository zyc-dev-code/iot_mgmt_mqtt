#ifndef __EINT_H
#define __EINT_H

#include "stm32f4xx_conf.h"

typedef void(*eint_handler)(void);

extern void eint_init(void);

extern void set_eint_handler(eint_handler h0, eint_handler h1, eint_handler h2);

#endif







