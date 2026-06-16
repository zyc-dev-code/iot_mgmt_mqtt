#include "led.h"
#include "buzzer.h"
#include "delay.h"
#include "usart2.h"
#include "stdio.h"
#include "stdlib.h"
#include "esp8266.h"
#include "string.h"
#include "oled.h"
#include "sht30.h"


// 服务器配置 (与服务端 UDP 端口 2233 对应)
#define SERVER_IP "234.2.3.4"
#define SERVER_PORT "2233"
#define DEVICE_ID 2  // 设备ID: 第一块开发板设为 1, 第二块设为 2

int main(void)
{	
    char send_buf[64];
    char id_buf[64];
    double sht30_data[2] = {0};  // 存储 SHT30 的温度湿度
	u8* temp_buf[64];  // 存储显示在 OLED 上的 SHT30 的温度数据
	u8* hum_buf[64];   // 存储显示在 OLED 上的 SHT30 的湿度数据

	led_init();  // 初始化 led
	buzzer_init();  // 初始化蜂鸣器                                                      
	delay_init();  // 初始化延时函数
	usart2_init();  // 初始化 USART2
	esp8266_init();  // 初始化 esp8266
    OLED_Init();  // 初始化 OLED
	sht_init();  // 初始化 SHT30
	
	//set_wifi_recv_handler(recv_handler);
    
    OLED_Clear();  // 清屏
	
    sprintf(id_buf, "SHT30 Node %d", DEVICE_ID);
    OLED_ShowString(0, 0, (unsigned char *)id_buf, strlen(id_buf));
    
    sht_write_mode();  // 设置 SHT30 的采用频率
	
	led_on(0);  // 点亮 LED0
	esp8266_link_wifi("xinming", "2243274325");  // 连接路由器
	delay_ms(2000);  // 延时 2s
	led_off(0);  // 关闭 LED0
	
	led_on(1);  // 点亮 LED1
    esp8266_udp_config(SERVER_IP, SERVER_PORT);  // 配置 UDP 连接到服务器
	delay_ms(2000);  // 延时 2s
	led_off(1);  // 关闭 LED1

	while(1)
    {
        int temp_int = 0;
        int humi_int  = 0;
        sht_write_read_cmd();  // 发送获取 SHT30 数据的指令
        sht_read_data(sht30_data);  // 获取 SHT30 采集的数据
        
        // 在OLED上显示
		sprintf((char *)temp_buf, "Temp:%.2f C", sht30_data[0] );
		sprintf((char *)hum_buf, "Humi:%.2f %%RH", sht30_data[1]);
        OLED_ShowString(0, 2, (unsigned char *)temp_buf, 16);
        OLED_ShowString(0, 4, (unsigned char *)hum_buf, 16);

        
		// 发送 JSON 文本格式
        temp_int = (int)(sht30_data[0] * 100);   // 如 29.50 → 2950
        humi_int = (int)(sht30_data[1] * 100);   // 如 44.00 → 4400
         sprintf(send_buf, "{\"id\":%d,\"temp\":%d,\"humi\":%d}", 
                DEVICE_ID, temp_int, humi_int);
        
        esp8266_udp_send(send_buf, strlen(send_buf));  // 发送数据

        // LED3 指示灯闪烁表示发送成功
        led_on(2);
        delay_ms(200);
        led_off(2);
        
		delay_ms(2000);  // 每 2s 发送一次
	}
}

