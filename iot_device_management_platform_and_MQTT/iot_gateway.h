#ifndef IOT_GATEWAY_H
#define IOT_GATEWAY_H

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <pthread.h>
#include <shadow.h>
#include <crypt.h>
#include <time.h>
#include <stdarg.h>

// 配置宏
#define MAX_CLIENTS 100                      // 最大 TCP 客户端数量
#define BUF_SIZE 4096                        // 读写缓冲区大小
#define TCP_PORT 3322                        // TCP 服务端口
#define UDP_PORT 2233                        // UDP 服务端口
#define MAX_EVENTS 1024                      // poll 监听的最大描述符数量
#define CONFIG_FILE "./iot_gateway.conf"     // 配置文件路径
#define PID_FILE "/var/run/iot_gateway.pid"  // PID 文件路径
#define LOG_DIR "./log"                      // 日志目录

// 云平台
#define CLOUD_IP "119.29.98.16"          // 云平台 IP
#define CLOUD_DEVICE "5862"              // 设备编号
#define API_KEY "eyJpYXQiOjE3NzMyODA5NjEsImV4cCI6MjA4ODY0MDk2MSwiYWxnIjoiSFMyNTYifQ.eyJpZCI6NTc0OH0.GD23nld3ap5ZFowPx1bAcqpOTDhJxJIp4s4p8MoM3xg:"
#define NODE_1_TEMP_SENSOR_ID 16559      // node1 温度传感器
#define NODE_1_HUMI_SENSOR_ID 16556      // node1 湿度传感器
#define NODE_2_TEMP_SENSOR_ID 16836      // node2 温度传感器
#define NODE_2_HUMI_SENSOR_ID 16835      // node2 湿度传感器
#define NODE_3_TEMP_SENSOR_ID 16838      // node3 温度传感器
#define NODE_3_HUMI_SENSOR_ID 16837      // node3 湿度传感器

// 日志级别
typedef enum
{
    LOG_FATAL,  // 0 系统不可用
    LOG_ERROR,  // 1 错误日志  
    LOG_WARN,   // 2 警告日志  
    LOG_INFO,   // 3 信息日志  
    LOG_DEBUG   // 4 调试日志  
}log_level_t;

// 全局配置结构体
typedef struct
{
    int tcp_port;           // TCP 监听端口
    int udp_port;           // UDP 端口
    int max_clients;        // 最大客户端数
    char log_path[256];     // 日志文件路径
    int log_level;          // 日志级别 (0-4)
    char admin_user[64];    // 管理员用户名 (用于 shadow 认证)
    int token_cps;          // 令牌桶速率 (令牌/秒)
    int token_burst;        // 令牌桶容量
    int thread_pool_size;   // 线程池大小
    int process_pool_size;  // 进程池大小

    char cloud_ip[64];      // 云平台 IP
    char cloud_device[64];  // 设备编号
    char api_key[256];      // API 密钥（Base64 编码后的）

    // 6 个传感器 ID
    int node1_temp_id;
    int node1_humi_id;
    int node2_temp_id;
    int node2_humi_id;
    int node3_temp_id;
    int node3_humi_id;

    // MQTT 配置
    char mqtt_broker[128];    // MQTT Broker IP 或域名
    int  mqtt_port;           // MQTT 端口（通常是 1883，WebSocket 是 8083）
    char mqtt_topic[128];     // 发布主题，如 "longlong/sensor/SHT30"
    char mqtt_client_id[64];  // 客户端标识，可设为 "gateway_xxx"
    int  mqtt_qos;            // QoS 等级 0/1/2
} gateway_config_t;

// 全局外部变量声明
extern gateway_config_t g_config;
extern int g_shutdown_flag;  // 退出标志
extern int g_signal_pipe[2];  // 信号管道

// 模块初始化函数声明
int init_config(const char *conf_file, int must_exist);
int init_log(void);
int init_daemon(void);
int init_pid_file(void);
int init_signal_pipe(void);
int init_password_auth(void);
int init_process_pool(void);
int init_network_sockets(int *tcp_fd, int *udp_fd);
int init_poll_loop(int tcp_fd, int udp_fd);
void cleanup_all(void);

#endif

/*

运行:
    sudo ./iot_gateway ./iot_gateway.conf      // 调试模式
    sudo ./iot_gateway ./iot_gateway.conf -d   // 守护进程模式

退出服务:
    因为是守护进程, 脱离了终端控制, 所有无法用 Ctrl + C 退出
    
    make stop

查看日志:
    tail -f 日志名

查看进程:
    ps aux | grep iot_gateway 或者 ps ajx | grep iot_gateway
    或者
    ps -e -o user,pid,ppid,pgid,sid,stat,start,command | grep iot_gateway

    stat 进程状态  start 进程启动时间

    xinming@07_iot_device_management_platform$ ps -e -o user,pid,ppid,pgid,sid,stat,start,command | grep iot_gateway
    root       12620    1682   12619   12619 Sl   17:15:24 ./iot_gateway ./iot_gateway.conf -d
    root       12625   12620   12619   12619 S    17:15:24 ./iot_gateway ./iot_gateway.conf -d
    root       12626   12620   12619   12619 S    17:15:24 ./iot_gateway ./iot_gateway.conf -d
    root       12627   12620   12619   12619 S    17:15:24 ./iot_gateway ./iot_gateway.conf -d
    root       12628   12620   12619   12619 S    17:15:24 ./iot_gateway ./iot_gateway.conf -d
    xinming    12634    3596   12633    3596 S+   17:15:30 grep --color=auto iot_gateway
    xinming@07_iot_device_management_platform$


    sudo lsof -i :3322
    sudo lsof -i :2233

    xinming@log$ sudo lsof -i :2233
    COMMAND     PID USER   FD   TYPE DEVICE SIZE/OFF NODE NAME
    iot_gatew 29872 root   12u  IPv4 295704      0t0  UDP *:2233

    xinming@log$ sudo lsof -i :3322
    COMMAND     PID USER   FD   TYPE DEVICE SIZE/OFF NODE NAME
    iot_gatew 29872 root   11u  IPv4 295703      0t0  TCP *:3322 (LISTEN)

---------------------------------------------------------------------------------

测试 UDP:
    echo "hello2233" | nc -u 127.0.0.1 2233

日志中打印:
    [2026-04-14 22:47:42] [INFO] io_multiplexing.c:115 UDP recv: hello2233

---------------------------------------------------------------------------------

测试 TCP:
    telnet 127.0.0.1 3322

退出命令:
    Ctrl+], 出现 telnet> 提示符
    输入 quit 并回车, 即可退出 telnet 连接

控制台打印:
   xinming@log$ telnet 127.0.0.1 3322
    Trying 127.0.0.1...
    Connected to 127.0.0.1.
    Escape character is '^]'.
    leesin
    AUTH_OK
    nihao tcpaaa 
    ECHO: nihao tcpaaa
    Connection closed by foreign host.
    xinming@log$ 

日志中打印:
    [2026-04-14 23:10:39] [INFO] io_multiplexing.c:98 TCP recv: nihao tcpaaa


在服务端使用 tcpdump 抓包确认是否有 UDP 包到达:
    
    sudo tcpdump -i ens33 udp port 2233 -n

    xinming@07_iot_device_management_platform$ sudo tcpdump -i ens33 udp port 2233 -n
    tcpdump: verbose output suppressed, use -v[v]... for full protocol decode
    listening on ens33, link-type EN10MB (Ethernet), snapshot length 262144 bytes
    10:06:52.284923 IP 10.25.140.6.1111 > 10.25.140.233.2233: UDP, length 32
    10:06:54.468392 IP 10.25.140.6.1111 > 10.25.140.233.2233: UDP, length 32
*/