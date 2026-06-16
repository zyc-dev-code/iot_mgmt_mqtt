#include "esp8266.h"
#include "usart.h"
#include "delay.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

static int scan_mode = 0;      // 扫描模式标志
static int scan_count = 0;     // 扫描到的 AP 数量
static char scan_ssid[20][32]; // 存储 SSID
static char scan_line[128];    // 行缓存
static int scan_line_idx = 0;
static int scan_complete = 0;  // 扫描完成标志



#define O_F			1
#define K_F			2
static int flag = O_F;
static int ok_flag = 0;
static int len;

//tcp pc ---- stm32-tcp客户端 ---uart---esp8266    pc-TCP调试助手
// wifi  connect send
//+IPD,13:1234567890abc
#define ADD_S		0
#define I_S			1
#define P_S			2
#define D_S			3
#define H_S			4
#define LEN_S		5
#define DATA_S	6
static int data_flag = ADD_S;

wifi_recv_handler wifi_handler;

void set_wifi_recv_handler(wifi_recv_handler h)
{
	wifi_handler = h;
}

void dataHandler(unsigned char c)
{
    static char len_buf[5];
	static int i = 0;
	static char data_buf[512];
    
    
     // ---------- 扫描模式解析----------
    if (scan_mode)
    {
        if (c == '\r' || c == '\n') {
            if (scan_line_idx > 0) {
                scan_line[scan_line_idx] = '\0';
                // 解析 +CWLAP:...
                if (strstr(scan_line, "+CWLAP:") != NULL) {
                    char *p = strchr(scan_line, '\"');
                    if (p) {
                        char *q = strchr(p+1, '\"');
                        if (q) {
                            int len = q - (p+1);
                            if (len > 31) len = 31;
                            strncpy(scan_ssid[scan_count], p+1, len);
                            scan_ssid[scan_count][len] = '\0';
                            scan_count++;
                        }
                    }
                }
                scan_line_idx = 0;
            }
        } else {
            if (scan_line_idx < sizeof(scan_line)-1)
                scan_line[scan_line_idx++] = c;
        }
        // 检测到 OK 则结束扫描
        if (c == 'K' && scan_line_idx >=2 && scan_line[scan_line_idx-2]=='O' && scan_line[scan_line_idx-1]=='K') {
            scan_complete = 1;
            scan_mode = 0;
            ok_flag = 1; 
        }
        // 扫描模式下继续往下执行，以保留原有 OK 检测
    }
    
		
		switch (data_flag) {
			case ADD_S:
					if (c == '+') {
						data_flag = I_S;
					}
					break;
			case I_S:
					if (c == 'I') {
						data_flag = P_S;
					} else {
						data_flag = ADD_S;
					}
					break;
			case P_S:
					if (c == 'P') {
						data_flag = D_S;
					} else {
						data_flag = ADD_S;
					}
					break;
			case D_S:
					if (c == 'D') {
						data_flag = H_S;
					} else {
						data_flag = ADD_S;
					}
					break;
			case H_S:
					if (c == ',') {
						data_flag = LEN_S;
					} else {
						data_flag = ADD_S;
					}
					break;
			case LEN_S:
				if (c == ':') {
					len_buf[i] = '\0';
					len = atoi(len_buf);
					data_flag = DATA_S;
					i = 0;
					break;
				} else {
					len_buf[i] = c;
				}
				i++;	
				break;
			case DATA_S:
				data_buf[i] = c;
				i++;
				if (i == len) {
					i = 0;
					data_flag = ADD_S;
					wifi_handler(data_buf, len);
					break;
				}
				break;
			default:
				break;
		}
		
		if (c == '>') {
			ok_flag = 1;
		}
		if (ok_flag == 0) {
			switch (flag) {
				case O_F:
					if (c == 'O') {
						flag = K_F;
					} else {
						goto end;
					}
					break;
				case K_F:
					if (c == 'K') {
						flag = O_F;
						ok_flag = 1;
					} else {
						flag = O_F;
					}
					break;
				default:
					break;
			}
		}
	end:
	return;
}

void esp8266_init(void)
{
	usart_init();
}

int esp8266_link_wifi(char *ssid, char *passwd)
{
    int timeout = 0;
    uint8_t key = 0;
    
	// 重启模块
	usart_send_data("AT+RST\r\n");//默认在AT指令之后加\r和\n
	delay_ms(2000);
	
	// 关闭回显
    // 如果不关闭回显通过串口给esp8266发送任何字符串esp8266都会给回复一样的字符串
	ok_flag = 0;
	usart_send_data("ATE0\r\n");
	while (ok_flag == 0);
	
	// 选择模式
	ok_flag = 0;
	usart_send_data("AT+CWMODE=1\r\n");//AP模式
	while (ok_flag == 0);
	
	// 链接wifi
	ok_flag = 0;
	usart_send_data("AT+CWJAP=");
	usart_send(34); // "
	usart_send_data(ssid);
	usart_send(34); // "
	usart_send(44); //,
	usart_send(34); // "
	usart_send_data(passwd);
	usart_send(34); // "
	usart_send_data("\r\n");
    
	// 等待连接完成（超时 15 秒，因为连接可能需要较长时间）
    while (ok_flag == 0 && timeout < 1500) {
        delay_ms(10);
        timeout++;
        key = matrix_keypad_scan();
        if (key == 15)  // S16 取消
            return -2;  // 用户取消
    }
    if (ok_flag == 0) {
        return -1;   // 连接超时失败
    }
    
    // 查询 IP（可选）
    usart_send_data("AT+CIFSR\r\n");
    delay_ms(200);
    return 0;
}

uint32_t esp8266_connect(char *ip, char *port)
{
	ok_flag = 0;
	usart_send_data("AT+CIPSTART=");
	usart_send(34); // "
	usart_send_data("TCP");
	usart_send(34); // "
	usart_send(44); //,
	usart_send(34); // "
	usart_send_data(ip);
	usart_send(34); // "
	usart_send(44); //,
	usart_send_data(port);
	usart_send_data("\r\n");
	while (ok_flag == 0);
		
	return 0;
}

uint32_t esp8266_disconnect(void)
{	
	usart_send_data("AT+CIPCLOSE\r\n");
	
	return 0;
}

uint32_t esp8266_send(char *msg, char *len)
{
	ok_flag = 0;
	usart_send_data("AT+CIPSEND=");
	usart_send_data(len);
	usart_send_data("\r\n");	
	while (ok_flag == 0); // OK
	
	ok_flag = 0;
	while (ok_flag == 0); // >

	ok_flag = 0;
	usart_send_data(msg); // SEND OK
	while (ok_flag == 0);
	
	return 0;
}

// 配置 UDP 传输模式（单播，发送到指定服务器IP和端口）
void esp8266_udp_config(char *ip, char *port)
{
    // 设置多连接模式（UDP 需要 CIPMUX=1）
    ok_flag = 0;
    usart_send_data("AT+CIPMUX=1\r\n");
    while(ok_flag == 0);
    
    // 创建 UDP 连接（id=0）
    ok_flag = 0;
    usart_send_data("AT+CIPSTART=0,\"UDP\",\"");
    usart_send_data(ip);
    usart_send('"');
    usart_send(',');
    usart_send_data(port);
    usart_send_data(",1111,0\r\n");  // 本地端口1111，不设置远程端口
    while(ok_flag == 0);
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
    usart_send_data("AT+CIPSEND=0,");
    usart_send_data(len_str);
    usart_send_data("\r\n");
    if (wait_ok(2000) != 0) return;  // 等待 OK，2秒超时
    
    ok_flag = 0;
    usart_send_data(msg);
    if (wait_ok(3000) != 0) return;  // 等待 SEND OK，3秒超时
}

// 关闭 UDP 连接
void esp8266_udp_close(void)
{
    usart_send_data("AT+CIPCLOSE=0\r\n");
    delay_ms(200);
}

// 扫描 wifi 函数
int esp8266_scan_ap(char ssid_list[][32], int max_ap)
{
    // 准备扫描
    uint8_t key = 0;
    int timeout = 0;
    int i, cnt;
    scan_mode = 1;
    scan_count = 0;
    scan_line_idx = 0;
    ok_flag = 0;


    // 发送 AT+CWLAP 命令
   usart_send_data("AT+CWLAP\r\n");

    // 等待扫描完成（OK 标志出现，超时 10 秒）

    while (ok_flag == 0 && timeout < 1500)  // 等待最多 15 秒
    {  
        delay_ms(10);
        timeout++;
        // 检测按键，若按下 S16 (KEY_CANCEL) 则主动返回失败
        key = matrix_keypad_scan();
        if (key == 15)  // S16 取消
            return -2;  // 用户取消
    }
    ok_flag = 0;   // 清除标志
    scan_mode = 0;

    cnt = (scan_count > max_ap) ? max_ap : scan_count;
    for (i = 0; i < cnt; i++) 
    {
        strcpy(ssid_list[i], scan_ssid[i]);
    }
    return cnt;
}


