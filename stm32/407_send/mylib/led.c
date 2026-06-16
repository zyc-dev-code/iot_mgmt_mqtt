#include "led.h"
#include "bitband.h"

void led_init(void)
{
	GPIO_InitTypeDef Led_Value;
	
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE | RCC_AHB1Periph_GPIOG, ENABLE);
	
	Led_Value.GPIO_Mode = GPIO_Mode_OUT;
	Led_Value.GPIO_OType = GPIO_OType_PP;
	Led_Value.GPIO_Pin = GPIO_Pin_9;
	Led_Value.GPIO_PuPd = GPIO_PuPd_NOPULL;
	Led_Value.GPIO_Speed = GPIO_Speed_50MHz;
	
	GPIO_Init(GPIOG, &Led_Value);
	PGOut(9) = 1;
	
	Led_Value.GPIO_Pin = GPIO_Pin_3 | GPIO_Pin_4;
	GPIO_Init(GPIOE, &Led_Value);
	PEOut(4) = 1;
	PEOut(3) = 1;
}

void led_on(int nu)
{
	switch(nu)
	{
		case 0 : PGOut(9) = 0; break;
		case 1 : PEOut(4) = 0; break;
		case 2 : PEOut(3) = 0; break;
	}
}

void led_off(int nu)
{
	switch(nu)
	{
		case 0 : PGOut(9) = 1; break;
		case 1 : PEOut(4) = 1; break;
		case 2 : PEOut(3) = 1; break;
	}
}









