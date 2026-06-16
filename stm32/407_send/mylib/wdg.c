#include "wdg.h"

void wdg_init(int ms)
{
	IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);//开启写访问(关闭写保护)
	IWDG_SetPrescaler(IWDG_Prescaler_32);//设置32分频
	IWDG_SetReload(ms);//设置重载值
	IWDG_ReloadCounter();//重载计数
	IWDG_Enable();//使能看门狗
}

void feed_dog(void)
{
	IWDG_ReloadCounter();
}








