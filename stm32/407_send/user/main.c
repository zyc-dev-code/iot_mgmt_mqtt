#include "led.h"
#include "buzzer.h"
#include "switch.h"
#include "button.h"
#include "delay.h"
#include "eint.h"
#include "wdg.h"
#include "lcd.h"
#include "dht.h"
#include "string.h"
#include "stdio.h"
#include "esp8266.h"
#include "usart.h"
#include "matrix_keypad.h"
#include "wifi_ui.h"

// 服务器配置 (与服务端 UDP 端口 2233 对应)
#define SERVER_IP "234.2.3.4"
#define SERVER_PORT "2233"
#define DEVICE_ID 3  // 设备ID

int main(void)
{	
    char send_buf[64];
    char lcd_buf[64];
    char dht_buf[5] = {0};
    float temp = 0.0f, humi = 0.0f;
    
    char selected_ssid[32];
 
    // 初始化
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	led_init();
	buzzer_init();
	switch_init();
	button_init();
	delay_init();
	eint_init();
	usart_init();
	LCD_Init();
    dht_init();
    esp8266_init();
    matrix_keypad_init();

	BRUSH_COLOR = BLACK;
	BACK_COLOR = BLACK;
	LCD_Clear(BACK_COLOR);
    
    
    // ---------- Wi-Fi 选择与连接交互 ----------
    LCD_DisplayString_color(50, 100, 24, (u8*)"Wait...", GREEN, BLACK);
    delay_ms(1000);
    LCD_Clear(BACK_COLOR);
    
    while (1)
    {
        char password[32];
        
        LCD_Clear(BACK_COLOR);

        // 选择 AP
       if (!wifi_select_ap(selected_ssid, sizeof(selected_ssid)))
        {
            LCD_DisplayString_color(30, 210, 16, (u8*)"Please select again", YELLOW, BLACK);
            delay_ms(1500);
            continue;
        }
        
        // 输入密码
        if (wifi_input_password(password, sizeof(password), selected_ssid) == 0)
            continue;   // 取消，重新选择
        
        // 尝试连接
        led_on(0);
        LCD_Clear(BACK_COLOR);
        LCD_DisplayString_color(50, 100, 24, (u8*)"Connecting...", BLUE, BLACK);
        
        if (esp8266_link_wifi(selected_ssid, password) == 0)
        {
            // 连接成功
            led_off(0);
            led_on(1);
            LCD_Clear(BACK_COLOR);
            LCD_DisplayString_color(10, 100, 24, (u8*)"Wi-Fi Connected!", GREEN, BLACK);
            delay_ms(1000);
            
            esp8266_udp_config(SERVER_IP, SERVER_PORT);
            delay_ms(2000);
            led_off(1);
            break;   // 跳出循环，进入数据采集
        }
        else
        {
            // 连接失败
            led_off(0);
            LCD_Clear(BACK_COLOR);
            LCD_DisplayString_color(10, 100, 24, (u8*)"Connection Failed!", RED, BLACK);
            delay_ms(1500);
            // 继续循环，重新选择 AP
        }
    }

    

     // ---------- 正常数据采集发送 ----------
    
    // TODO 扫描附近Wi-Fi, 用矩阵键盘选择Wi-Fi后, 输入密码连接
    
//    led_on(0);  // 点亮 LED0
//	esp8266_link_wifi("xinming", "2243274325");  // 连接路由器
//	delay_ms(2000);  // 延时 2s
//	led_off(0);  // 关闭 LED0
    
//    led_on(1);  // 点亮 LED1
//    esp8266_udp_config(SERVER_IP, SERVER_PORT);  // 配置 UDP 连接到服务器
//	delay_ms(2000);  // 延时 2s
//	led_off(1);  // 关闭 LED1
    
    LCD_Clear(BACK_COLOR);
    LCD_DisplayString_color(80, 50, 24, (u8*)"DHT11 Sensor", GREEN, BLACK);
    

	while(1)
	{  
        int temp_int = 0;
        int humi_int  = 0;
        
        // 获取 DHT11 数据
        dht_get_data(dht_buf);
        
        // 校验数据
        if ((dht_buf[0] + dht_buf[1] + dht_buf[2] + dht_buf[3]) == dht_buf[4])
        {
            // DHT11 的小数部分通常为 0，但为了通用性保留一位小数
            humi = (float)dht_buf[0] + (float)dht_buf[1] / 10.0f;
            temp = (float)dht_buf[2] + (float)dht_buf[3] / 10.0f;
        }
        else
        {
            // 校验失败，可设置默认值或跳过本次发送
            humi = 0.0f;
            temp = 0.0f;
        }
        
        // 显示 DHT11 数据

        LCD_DisplayString_color(20, 120, 24, (u8*)"DHT11:", CYAN, BLACK);

        // 使用整数方式构造显示字符串
        temp_int = (int)(temp * 100);
        humi_int = (int)(humi * 100);
        sprintf((char*)lcd_buf, "Temp: %d.%02d C", temp_int / 100, temp_int % 100);
        LCD_DisplayString_color(30, 150, 24, (u8 *)lcd_buf, RED, BLACK);

        sprintf((char*)lcd_buf, "Humi: %d.%02d %%RH", humi_int / 100, humi_int % 100);
        LCD_DisplayString_color(30, 180, 24, (u8 *)lcd_buf, RED, BLACK);

        LCD_DisplayString_color(20, 230, 24, (u8*)"Send Success!", GREEN, BLACK);
       
        
        // 发送 JSON 文本格式
        temp_int = (int)(temp * 100);   // 如 29.50 → 2950
        humi_int = (int)(humi * 100);   // 如 44.00 → 4400
        sprintf(send_buf, "{\"id\":%d,\"temp\":%d,\"humi\":%d}", 
                DEVICE_ID, temp_int, humi_int);
        
        // 通过 UDP 发送到服务器
        esp8266_udp_send(send_buf, strlen(send_buf));
        
		delay_ms(2000);  // 每 2s 发送一次
	}
}






