#ifndef IOT_LINUX_H
#define IOT_LINUX_H

/**
 * 物联网云平台上传模块 (Linux 版本)
 * 功能: 通过 HTTP POST 将传感器数据上传到云平台
 * 使用标准 TCP socket，无第三方依赖
 */

 // 上传单个传感器数据
 // ip: 云平台服务器 IP 地址或域名
 // device: 设备标识
 // sensor: 传感器标识
 // id: 设备 ID (会进行 Base64 编码)
 // data: 传感器数据 (浮点数)
 // 返回值: 成功返回 0, 失败返回 -1
int upload_sensor_data(const char *ip, const char *device,
                       const char *sensor, const char *id, double data);

// 上传传感器状态 (字符串类型数据)
// ip: 云平台服务器 IP 地址或域名
// device: 设备标识
// sensor: 传感器标识
// id: 设备 ID (会进行 Base64 编码)
// status: 状态字符串
// 返回值: 成功返回 0, 失败返回 -1
int upload_sensor_status(const char *ip, const char *device,
                         const char *sensor, const char *id, const char *status);

// 批量上传多个传感器数据
// ip: 云平台服务器 IP 地址或域名
// device: 设备标识
// id: API 密钥 (会进行 Base64 编码)
// sensor_id_array: 传感器 ID 数组
// sensor_data_array: 传感器数据数组
// size: 数组大小
// 返回值: 成功返回 0, 失败返回 -1
int upload_device_datas(const char *ip, const char *device, const char *id,
                        int sensor_id_array[], double sensor_data_array[], int size);

// 下载传感器状态 (从云平台获取)
// ip: 云平台服务器 IP 地址或域名
// device: 设备标识
// sensor: 传感器标识
// id: 设备 ID (会进行 Base64 编码)
// 返回值: 成功返回 0, 失败返回 -1
int download_sensor_status(const char *ip, const char *device,
                           const char *sensor, const char *id);

#endif // IOT_LINUX_H