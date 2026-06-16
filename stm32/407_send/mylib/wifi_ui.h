#ifndef __WIFI_UI_H
#define __WIFI_UI_H

#include "stm32f4xx.h"

// 显示 Wi-Fi 列表并让用户选择，成功返回 1，ssid_buf 存储 SSID；取消返回 0
extern int wifi_select_ap(char *ssid_buf, int buf_size);

// 输入密码，成功返回 1（密码存入 pass_buf），取消返回 0
extern int wifi_input_password(char *pass_buf, int max_len, const char *ssid);

#endif

