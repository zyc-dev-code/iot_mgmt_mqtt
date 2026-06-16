#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include <stdbool.h>

// 初始化 MQTT 客户端（连接 Broker）
int init_mqtt_client(void);

// 发布温湿度数据（格式: "温度_湿度"）
int publish_temp_humi(float temp, float humi, int id);

// 断开 MQTT 连接并释放资源
void cleanup_mqtt_client(void);

#endif

