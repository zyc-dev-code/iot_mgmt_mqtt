#include "uart.h"

usart1_handler handler;

void usart_init(void)
{
	GPIO_InitTypeDef Gpio_Value;
	USART_InitTypeDef Usart_Value;
	NVIC_InitTypeDef Nvic_Value;
	
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);//使能GPIOA的时钟
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);//使能USART1的时钟
	
	Gpio_Value.GPIO_Mode = GPIO_Mode_AF;//选择复用功能
	Gpio_Value.GPIO_OType = GPIO_OType_PP;//推挽输出
	Gpio_Value.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;//PA9 PA10
	Gpio_Value.GPIO_PuPd = GPIO_PuPd_NOPULL;//无上拉无下拉
	Gpio_Value.GPIO_Speed = GPIO_Speed_50MHz;//输出速度50MHz
	GPIO_Init(GPIOA, &Gpio_Value);//按照上述配置初始化GPIOA
	
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_USART1);//为相应的管脚选择复用功能
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);
	
	Usart_Value.USART_BaudRate = 115200;//设置波特率
	Usart_Value.USART_HardwareFlowControl = USART_HardwareFlowControl_None;//关闭硬件流控
	Usart_Value.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;//选择发送和接收模式
	Usart_Value.USART_Parity = USART_Parity_No;//没有奇偶校验位
	Usart_Value.USART_StopBits = USART_StopBits_1;//1个停止位
	Usart_Value.USART_WordLength = USART_WordLength_8b;//8个数据位
	USART_Init(USART1, &Usart_Value);//按照上述配置初始化USART1
	
	Nvic_Value.NVIC_IRQChannel = USART1_IRQn;//选择中断号
	Nvic_Value.NVIC_IRQChannelCmd = ENABLE;//使能NVIC
	Nvic_Value.NVIC_IRQChannelPreemptionPriority = 2;//组优先级
	Nvic_Value.NVIC_IRQChannelSubPriority = 2;//子优先级
	NVIC_Init(&Nvic_Value);//按照上述配置初始化NVIC
	
	USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);//选择由接收触发中断
	
	USART_Cmd(USART1, ENABLE);//使能USART1
}

void usart_send_byte(unsigned char c)
{
	USART_SendData(USART1, c);//发送数据
	while(USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET);//等待发送成功
	USART_ClearFlag(USART1, USART_FLAG_TC);//清除发送状态
}

void usart_send_data(unsigned char *s)
{
	while(*s)
	{
		usart_send_byte(*s);
		s++;
	}
}

void USART1_IRQHandler(void)
{
	if(USART_GetITStatus(USART1, USART_IT_RXNE) == SET)//检查是否是接收触发的中断
	{
		handler(USART_ReceiveData(USART1));//调用处理函数handler
		USART_ClearITPendingBit(USART1, USART_IT_RXNE);//清除中断标志位
	}
}

void set_usart1_handler(usart1_handler h)
{
	handler = h;
}






