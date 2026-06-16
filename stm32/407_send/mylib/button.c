#include "button.h"
#include "bitband.h"

void button_init(void)
{
	GPIO_InitTypeDef Button_Value;
	
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOF, ENABLE);
	
	Button_Value.GPIO_Mode = GPIO_Mode_IN;
	Button_Value.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_8 | GPIO_Pin_7;
	Button_Value.GPIO_PuPd = GPIO_PuPd_NOPULL;
	
	GPIO_Init(GPIOF, &Button_Value);
}

int button_status(int nu)
{
	int ret = 0;
	
	switch(nu)
	{
		case 0 : ret = PFIn(9); break;
		case 1 : ret = PFIn(8); break;
		case 2 : ret = PFIn(7); break;
	}
	
	return !ret;
}







