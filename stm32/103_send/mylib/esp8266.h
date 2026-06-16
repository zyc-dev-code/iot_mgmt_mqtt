#ifndef __ESP8266_H__
#define __ESP8266_H__

#include "stm32f10x.h"

// 接收数据的回调函数类型
typedef void (*wifi_recv_handler)(char *data, int len);

// 设置接收回调
extern void set_wifi_recv_handler(wifi_recv_handler h);

// 初始化 ESP8266
extern void esp8266_init(void);

// 连接 WiFi
extern void esp8266_link_wifi(char *ssid, char *passwd);

// UDP 配置（单播模式，发送到指定服务器）
extern void esp8266_udp_config(char *ip, char *port);

// UDP 发送数据
extern void esp8266_udp_send(char *msg, int len);

// 关闭 UDP 连接
extern void esp8266_udp_close(void);

// 数据包处理函数（在串口接收中断中调用）
extern void dataHandler(unsigned char c);

#endif


