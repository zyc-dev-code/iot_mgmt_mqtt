#ifndef __UART_H
#define __UART_H
/*
USART1_TX		PA9
USART1_RX		PA10
*/
#include "stm32f4xx_conf.h"

typedef void(*usart1_handler)(unsigned char);

extern void usart_init(void);

extern void usart_send_byte(unsigned char c);

extern void usart_send_data(unsigned char *s);

extern void set_usart1_handler(usart1_handler h);

#endif
/*
1.发送字符串
2.发送结构体
3.接收字符串	ON	OFF
温度
湿度
PM2.5
有害气体浓度
struct data
{
	int value1;
	int value2;
	int value3;
	char buf[32];
};

struct data D;//	44

usart_send_struct(void *data, int size)
{
	char *p = data;
	int i;
	
	for(i =0; i < size; i++)
		usart_send_byte(p[i]);
}

*/




