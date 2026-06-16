#include "eint.h"

eint_handler handler0, handler1, handler2;

void eint_init(void)
{
	GPIO_InitTypeDef Gpio_Value;
	NVIC_InitTypeDef Nvic_Value;
	EXTI_InitTypeDef Exti_Value;
	
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOF, ENABLE);//使能GPIOF的时钟(按键接到了GPIOF组)
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);//使能SYSCFG的时钟(当选择EXTI触发管脚)
	
	Gpio_Value.GPIO_Mode = GPIO_Mode_IN;//把GPIO配制成输入模式
	Gpio_Value.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_8 | GPIO_Pin_7;//选择GPIO管脚
	Gpio_Value.GPIO_PuPd = GPIO_PuPd_NOPULL;//无上拉无下拉
	GPIO_Init(GPIOF, &Gpio_Value);//按照上述配置来初始化GPIOF
	
	SYSCFG_EXTILineConfig(EXTI_PortSourceGPIOF, EXTI_PinSource9);//为EXTI选择触发的GPIO管脚
	SYSCFG_EXTILineConfig(EXTI_PortSourceGPIOF, EXTI_PinSource8);
	SYSCFG_EXTILineConfig(EXTI_PortSourceGPIOF, EXTI_PinSource7);
	
	Nvic_Value.NVIC_IRQChannel = EXTI9_5_IRQn;//选择中断号
	Nvic_Value.NVIC_IRQChannelCmd = ENABLE;//使能中断
	Nvic_Value.NVIC_IRQChannelPreemptionPriority = 2;//配置组优先级
	Nvic_Value.NVIC_IRQChannelSubPriority = 2;//配置子优先级
	NVIC_Init(&Nvic_Value);//按照上述配置来初始化NVIC
	
	Exti_Value.EXTI_Line = EXTI_Line9 | EXTI_Line8 | EXTI_Line7;//选择外部中断号
	Exti_Value.EXTI_LineCmd = ENABLE;//使能外部中断
	Exti_Value.EXTI_Mode = EXTI_Mode_Interrupt;//选择中断模式
	Exti_Value.EXTI_Trigger = EXTI_Trigger_Falling;//选择下降沿触发
	EXTI_Init(&Exti_Value);//按照上述配置来初始化EXTI
}

void EXTI9_5_IRQHandler(void)//.s(异常向量表)
{
	if(EXTI_GetITStatus(EXTI_Line9) == SET)//判断是否是外部中断9触发的中断
	{
		handler0();//调用中断触发之后的函数
		EXTI_ClearITPendingBit(EXTI_Line9);//清除相应的中断标志位
	}
	if(EXTI_GetITStatus(EXTI_Line8) == SET)
	{
		handler1();
		EXTI_ClearITPendingBit(EXTI_Line8);
	}
	if(EXTI_GetITStatus(EXTI_Line7) == SET)
	{
		handler2();
		EXTI_ClearITPendingBit(EXTI_Line7);
	}
}

/*
把中断触发之后需要处理的函数传递
*/
void set_eint_handler(eint_handler h0, eint_handler h1, eint_handler h2)
{
	handler0 = h0;
	handler1 = h1;
	handler2 = h2;
}











