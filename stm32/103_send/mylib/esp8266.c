#include "esp8266.h"
#include "usart2.h"
#include "delay.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

#define O_F	1    //  O 的状态
#define K_F	2    //  K 的状态
static int flag = O_F;
static int ok_flag = 0;
static int len = 0;    //  保存数据长度的整数

// "+IPD,13:1234567890ABC"
#define ADD_S 	0  // + 的状态
#define I_S		1  // I 的状态
#define P_S		2  // P 的状态
#define D_S		3  // D 的状态
#define H_S		4  // , 的状态
#define LEN_S	5  // 长度的状态
#define DATA_S	6  // 数据的状态
static int data_flag = ADD_S;  // 默认是+的状态
wifi_recv_handler wifi_handler = NULL;

void set_wifi_recv_handler(wifi_recv_handler h)  // 设置wifi接收到数据的回调函数
{
	wifi_handler = h;
}

void dataHandler(unsigned char c)  // 处理接收到的数据
{
    static char len_buf[5];  // 接收到数据的字节数
    static int i = 0;  // 循环变量
    static char data_buf[512];  // 存储接收到的数据
    
    // 处理 +IPD 数据接收
    switch(data_flag)
    {
        case ADD_S :
            if(c == '+')
                data_flag = I_S;
            break;
        case I_S :
            if(c == 'I')
                data_flag = P_S;
            else
                data_flag = ADD_S;
            break;
        case P_S :
            if(c == 'P')
                data_flag = D_S;
            else
                data_flag = ADD_S;
            break;
        case D_S :
            if(c == 'D')
                data_flag = H_S;
            else
                data_flag = ADD_S;
            break;
        case H_S :
            if(c == ',')
                data_flag = LEN_S;
            else
                data_flag = ADD_S;
            break;
        case LEN_S :  // +IPD,13:1234567890ABC
            if(c == ':')
            {
                len_buf[i] = '\0';
                len = atoi(len_buf);
                data_flag = DATA_S;
                i = 0;  // 重置i，准备接收数据
                memset(data_buf, 0, sizeof(data_buf));  // 清空数据缓冲区
                break;
            }
            else
            {
                if(i < 4)  // 防止缓冲区溢出 - len_buf[5]最多存4个字符+1个\0
                {
                    len_buf[i] = c;
                    i++;
                }
            }
            break;
        case DATA_S:
            if(i < 512)  // 防止缓冲区溢出
            {
                data_buf[i] = c;
                i++;
                if(i == len)
                {
                    data_buf[i] = '\0';  // 添加字符串结束符
                    i = 0;
                    data_flag = ADD_S;
                    len = 0;
                    memset(len_buf, 0, sizeof(len_buf));  // 清空长度缓冲区
                    if(wifi_handler)
                        wifi_handler(data_buf, len);
                    break;
                }
            }
            break;
    }
    
    // 单独处理 ">" 和 "OK" 的检测
    static int ok_detect_flag = O_F;
    static int got_arrow = 0;
    
    // 检测 ">"
    if(c == '>')
    {
        got_arrow = 1;
        ok_flag = 1;  // 用于 AT+CIPSEND 后的检测
    }
    
    // 检测 "OK" 字符串
    if(got_arrow == 0)  // 如果还没有收到 ">", 才检测 "OK"
    {
        switch(ok_detect_flag)
        {
            case O_F : 
                if(c == 'O')
                    ok_detect_flag = K_F;
                else
                    ok_detect_flag = O_F;
                break;
            case K_F : 
                if(c == 'K')
                {
                    ok_detect_flag = O_F;
                    ok_flag = 1;  // 收到 "OK"
                }
                else
                    ok_detect_flag = O_F;
                break;
        }
    }
    else
    {
        // 如果已经收到 ">", 重置 OK 检测状态
        ok_detect_flag = O_F;
    }
}

void esp8266_init(void)  // 初始化的函数(初始化串口)
{
	usart2_init();
}

void esp8266_link_wifi(char *ssid, char *passwd)  // 连接路由(需要路由的名称和路由的密码)
{
	// AT+RST\r\n 重启无线模块
	usart2_send_data((u8 *)"AT+RST\r\n");
	delay_ms(2000);  // 重启之后延时两秒
	
	// AT+CWMODE=1\r\n 选择wifi模式
	ok_flag = 0;
	usart2_send_data((u8 *)"AT+CWMODE=1\r\n");  // 选择模式
	while(ok_flag == 0);  // 等待esp8266的OK
	
	// AT+CWJAP="SSID","password"\r\n 连接路由
	ok_flag = 0;
	usart2_send_data((u8 *)"AT+CWJAP=");
	usart2_send_byte('"');
	usart2_send_data((u8 *)ssid);
	usart2_send_byte('"');
	usart2_send_byte(',');
	usart2_send_byte('"');
	usart2_send_data((u8 *)passwd);
	usart2_send_byte('"');
	usart2_send_data((u8 *)"\r\n");
	while(ok_flag == 0);
	
	// AT+CIFSR\r\n 查询分配到的IP地址(必须要查一下,否则无法建立连接)
	usart2_send_data((u8 *)"AT+CIFSR\r\n");
}

// 配置 UDP 传输模式（单播，发送到指定服务器IP和端口）
void esp8266_udp_config(char *ip, char *port)
{
    // 设置多连接模式（UDP 需要 CIPMUX=1）
    ok_flag = 0;
    usart2_send_data((u8 *)"AT+CIPMUX=1\r\n");
    while(ok_flag == 0);
    
    // 创建 UDP 连接（id=0）
    ok_flag = 0;
    usart2_send_data((u8 *)"AT+CIPSTART=0,\"UDP\",\"");
    usart2_send_data((u8 *)ip);
    usart2_send_byte('"');
    usart2_send_byte(',');
    usart2_send_data((u8 *)port);
    usart2_send_data((u8 *)",1111,0\r\n");  // 本地端口1111，不设置远程端口
    while(ok_flag == 0);
}

void esp8266_disconnect(void)  // 断开TCP连接
{
	// AT+CIPCLOSE\r\n 断开TCP连接
	usart2_send_data((u8 *)"AT+CIPCLOSE\r\n");
	// 注意:有可能回复有可能不回复,所以不检测closed ok
}

static int wait_ok(int timeout_ms)
{
    int cnt = 0;
    while (ok_flag == 0 && cnt < timeout_ms / 10) {
        delay_ms(10);
        cnt++;
    }
    if (ok_flag == 0) return -1; // 超时
    ok_flag = 0;
    return 0;
}

// UDP 发送数据（无需等待 > 提示）
void esp8266_udp_send(char *msg, int len)
{
    char len_str[8];
    sprintf(len_str, "%d", len);
    
    // AT+CIPSEND=0,长度\r\n
    ok_flag = 0;
    usart2_send_data((u8 *)"AT+CIPSEND=0,");
    usart2_send_data((u8 *)len_str);
    usart2_send_data((u8 *)"\r\n");
    if (wait_ok(2000) != 0) return;  // 等待 OK，2秒超时
    
    ok_flag = 0;
    usart2_send_data((u8 *)msg);
    if (wait_ok(3000) != 0) return;  // 等待 SEND OK，3秒超时
}

// 关闭 UDP 连接
void esp8266_udp_close(void)
{
    usart2_send_data((u8 *)"AT+CIPCLOSE=0\r\n");
    delay_ms(200);
}

