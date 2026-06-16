#include "sht30.h"
#include "gpio_iic.h"
#include "stdio.h"

/*
    删除所有 while(IIC_Wait_Ack());

    增加 sht_send_byte 辅助函数：发送字节后检查 ACK，失败则停止总线并返回错误。

    每个发送步骤都判断返回值：失败立即 return，避免继续执行。

    sht_read_data 同样处理地址发送的 ACK
*/

// 辅助函数：发送字节并检查 ACK，失败返回 1
static uint8_t sht_send_byte(uint8_t data)
{
    IIC_Send_Byte(data);
    if (IIC_Wait_Ack()) {
        IIC_Stop();
        return 1;  // 失败
    }
    return 0;
}

// 初始化 SHT30
void sht_init(void)
{
    IIC_Init();
}

// 设置周期采样模式
void sht_write_mode(void)
{
    IIC_Start();
    if (sht_send_byte(SLAVE_ADDR << 1 | 0)) return;
    if (sht_send_byte(PERIODIC_MODE_HIGH >> 8)) return;
    if (sht_send_byte(PERIODIC_MODE_HIGH & 0xFF)) return;
    IIC_Stop();
}

// 发送读取数据命令
void sht_write_read_cmd(void)
{
    IIC_Start();
    if (sht_send_byte(SLAVE_ADDR << 1 | 0)) return;
    if (sht_send_byte(FETCH_DATA >> 8)) return;
    if (sht_send_byte(FETCH_DATA & 0xFF)) return;
    IIC_Stop();
}

// 读取数据并转换为温湿度，返回值 0=成功，1=失败
u8 sht_read_data(double sht_data[2])
{
    u8 i;
    u8 buf[6] = {0};
    uint16_t temp, hum;

    IIC_Start();
    if (sht_send_byte(SLAVE_ADDR << 1 | 1)) return 1;

    for (i = 0; i < 6; i++) {
        buf[i] = IIC_Recv_Byte(i == 5 ? 0 : 1);
    }
    IIC_Stop();

    temp = (buf[0] << 8) | buf[1];
    hum  = (buf[3] << 8) | buf[4];

    sht_data[0] = -45.0 + 175.0 * (double)temp / 65535.0;
    sht_data[1] = 100.0 * (double)hum / 65535.0;
    return 0;
}


