#ifndef __BITBAND_H
#define __BITBAND_H

#include "stm32f4xx_conf.h"

#define BIT_BAND(addr, bitnum)	((addr & 0xF0000000) + 0x2000000 + ((addr & 0xFFFFF) << 5) + (bitnum << 2))
#define MEM_ADDR(addr)	(*(volatile unsigned int *)(addr))
#define BITBAND(addr, bitnum)		MEM_ADDR(BIT_BAND(addr, bitnum))

#define GPIOA_ODR_ADDR	(GPIOA_BASE + 0x14)
#define GPIOB_ODR_ADDR	(GPIOB_BASE + 0x14)
#define GPIOC_ODR_ADDR	(GPIOC_BASE + 0x14)
#define GPIOD_ODR_ADDR	(GPIOD_BASE + 0x14)
#define GPIOE_ODR_ADDR	(GPIOE_BASE + 0x14)
#define GPIOF_ODR_ADDR	(GPIOF_BASE + 0x14)
#define GPIOG_ODR_ADDR	(GPIOG_BASE + 0x14)
#define GPIOH_ODR_ADDR	(GPIOH_BASE + 0x14)

#define GPIOA_IDR_ADDR	(GPIOA_BASE + 0x10)
#define GPIOB_IDR_ADDR	(GPIOB_BASE + 0x10)
#define GPIOC_IDR_ADDR	(GPIOC_BASE + 0x10)
#define GPIOD_IDR_ADDR	(GPIOD_BASE + 0x10)
#define GPIOE_IDR_ADDR	(GPIOE_BASE + 0x10)
#define GPIOF_IDR_ADDR	(GPIOF_BASE + 0x10)
#define GPIOG_IDR_ADDR	(GPIOG_BASE + 0x10)
#define GPIOH_IDR_ADDR	(GPIOH_BASE + 0x10)

#define PAOut(n)	BITBAND(GPIOA_ODR_ADDR, n)
#define PAIn(n)		BITBAND(GPIOA_IDR_ADDR, n)

#define PBOut(n)	BITBAND(GPIOB_ODR_ADDR, n)
#define PBIn(n)		BITBAND(GPIOB_IDR_ADDR, n)

#define PCOut(n)	BITBAND(GPIOC_ODR_ADDR, n)
#define PCIn(n)		BITBAND(GPIOC_IDR_ADDR, n)

#define PDOut(n)	BITBAND(GPIOD_ODR_ADDR, n)
#define PDIn(n)		BITBAND(GPIOD_IDR_ADDR, n)

#define PEOut(n)	BITBAND(GPIOE_ODR_ADDR, n)
#define PEIn(n)		BITBAND(GPIOE_IDR_ADDR, n)

#define PFOut(n)	BITBAND(GPIOF_ODR_ADDR, n)
#define PFIn(n)		BITBAND(GPIOF_IDR_ADDR, n)

#define PGOut(n)	BITBAND(GPIOG_ODR_ADDR, n)
#define PGIn(n)		BITBAND(GPIOG_IDR_ADDR, n)

#define PHOut(n)	BITBAND(GPIOH_ODR_ADDR, n)
#define PHIn(n)		BITBAND(GPIOH_IDR_ADDR, n)

#endif






