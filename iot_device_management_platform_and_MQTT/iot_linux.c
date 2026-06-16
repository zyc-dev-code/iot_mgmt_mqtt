#define _GNU_SOURCE
#include "iot_linux.h"
#include "base64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>
#include <fcntl.h>

#define HTTP_PORT       80    // HTTP 默认端口
#define BUFFER_SIZE     4096  // 缓冲区大小
#define CONNECT_TIMEOUT 5     // 连接超时(秒)
#define SEND_TIMEOUT    5     // 发送超时(秒)
#define RECV_TIMEOUT    5     // 接收超时(秒)

// 设置 socket 超时
static void set_socket_timeout(int sockfd, int timeout_sec)
{
    struct timeval tv;
    tv.tv_sec = timeout_sec;
    tv.tv_usec = 0;
    // 设置接收超时
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    // 设置发送超时
    setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

// 建立 TCP 连接到服务器
static int tcp_connect(const char *host, int port)
{
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) return -1;

    // 设置非阻塞
    int flags = fcntl(sockfd, F_GETFL, 0);
    fcntl(sockfd, F_SETFL, flags | O_NONBLOCK);

    struct hostent *server = gethostbyname(host);
    if (!server) { close(sockfd); return -2; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    memcpy(&addr.sin_addr.s_addr, server->h_addr, server->h_length);

    int ret = connect(sockfd, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0 && errno != EINPROGRESS)
    {
        close(sockfd);
        return -3;
    }

    if (ret == 0)
    {
        // 立即连接成功（罕见）
        fcntl(sockfd, F_SETFL, flags); // 恢复阻塞
        set_socket_timeout(sockfd, SEND_TIMEOUT);
        return sockfd;
    }

    // 等待连接完成
    fd_set wset;
    struct timeval tv;
    FD_ZERO(&wset);
    FD_SET(sockfd, &wset);
    tv.tv_sec = CONNECT_TIMEOUT;  // 使用宏定义的 5 秒
    tv.tv_usec = 0;

    ret = select(sockfd + 1, NULL, &wset, NULL, &tv);
    if (ret <= 0)
    {
        close(sockfd);
        return -4;  // 超时或错误
    }

    // 检查 socket 错误状态
    int so_error;
    socklen_t len = sizeof(so_error);
    getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &so_error, &len);
    if (so_error != 0)
    {
        close(sockfd);
        return -5;
    }

    // 恢复阻塞模式
    fcntl(sockfd, F_SETFL, flags);
    set_socket_timeout(sockfd, SEND_TIMEOUT);
    return sockfd;
}


// 发送 HTTP 请求并接收响应 (简单版本，不解析响应体)
static int http_post(int sockfd, const char *request, int req_len)
{
    // 发送 HTTP 请求
    int sent = 0;
    while (sent < req_len)
    {
        int n = send(sockfd, request + sent, req_len - sent, 0);
        if (n <= 0)
        {
            perror("send");
            return -1;
        }
        sent += n;
    }

    // 接收响应 (可选，可以忽略响应内容)
    char resp[BUFFER_SIZE];
    int recv_total = 0;
    while (1)
    {
        int n = recv(sockfd, resp + recv_total, sizeof(resp) - recv_total - 1, 0);
        if (n <= 0) break;  // 接收完成或超时
        recv_total += n;
    }
    resp[recv_total] = '\0';  // 添加字符串结束符

    // 简单检查是否包含 "200 OK" 表示成功
    if (strstr(resp, "200 OK") != NULL)
    {
        return 0;  // 成功
    }
    return -2;  // 响应状态码不是 200
}

// 上传单个传感器数据
int upload_sensor_data(const char *ip, const char *device,
                       const char *sensor, const char *id, double data)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "%f", data);          // 将浮点数转为字符串

    char base_id[256];
    base64_encode((unsigned char *)base_id, (const unsigned char *)id);  // Base64 编码 ID

    // 构建 JSON 数据体
    char json_body[256];
    snprintf(json_body, sizeof(json_body), "{\"data\":%s}", buf);

    // 构建 HTTP 请求
    char request[BUFFER_SIZE];
    int req_len = snprintf(request, sizeof(request),
                           "POST /api/1.0/device/%s/sensor/%s/data HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "Accept: */*\r\n"
                           "Authorization: Basic %s\r\n"
                           "Content-Length: %ld\r\n"
                           "Content-Type: application/json;charset=utf-8\r\n"
                           "Connection: close\r\n"
                           "\r\n"
                           "%s\r\n",
                           device, sensor, ip, base_id, strlen(json_body), json_body);

    // 建立连接并发送请求
    int sockfd = tcp_connect(ip, HTTP_PORT);
    if (sockfd < 0) return -1;

    int ret = http_post(sockfd, request, req_len);
    close(sockfd);
    return ret;
}

// 上传传感器状态 (字符串)
int upload_sensor_status(const char *ip, const char *device,
                         const char *sensor, const char *id, const char *status)
{
    char base_id[256];
    base64_encode((unsigned char *)base_id, (const unsigned char *)id);

    // 构建 JSON 数据体
    char json_body[256];
    snprintf(json_body, sizeof(json_body), "{\"data\":\"%s\"}", status);

    // 构建 HTTP 请求
    char request[BUFFER_SIZE];
    int req_len = snprintf(request, sizeof(request),
                           "POST /api/1.0/device/%s/sensor/%s/data HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "Accept: */*\r\n"
                           "Authorization: Basic %s\r\n"
                           "Content-Length: %ld\r\n"
                           "Content-Type: application/json;charset=utf-8\r\n"
                           "Connection: close\r\n"
                           "\r\n"
                           "%s\r\n",
                           device, sensor, ip, base_id, strlen(json_body), json_body);

    int sockfd = tcp_connect(ip, HTTP_PORT);
    if (sockfd < 0) return -1;

    int ret = http_post(sockfd, request, req_len);
    close(sockfd);
    return ret;
}

// 批量上传多个传感器数据
int upload_device_datas(const char *ip, const char *device, const char *id,
                        int sensor_id_array[], double sensor_data_array[], int size)
{
    if (size <= 0) return -1;  // 参数检查

    // 构建 JSON 数组部分
    char data_list[1024] = "[";
    int offset = 1;  // 当前写入位置

    for (int i = 0; i < size; i++)
    {
        if (i > 0)
        {
            offset += snprintf(data_list + offset, sizeof(data_list) - offset, ",");
        }
        offset += snprintf(data_list + offset, sizeof(data_list) - offset,
                           "{\"id\":%d,\"data\":%f}",
                           sensor_id_array[i], sensor_data_array[i]);
        if (offset >= (int)sizeof(data_list) - 50) break;  // 防止溢出
    }
    offset += snprintf(data_list + offset, sizeof(data_list) - offset, "]");

    char base_id[256];
    base64_encode((unsigned char *)base_id, (const unsigned char *)id);

    // 构建完整 JSON 数据体
    char json_body[1200];
    snprintf(json_body, sizeof(json_body), "{\"datas\":%s}", data_list);

    // 构建 HTTP 请求
    char request[BUFFER_SIZE];
    int req_len = snprintf(request, sizeof(request),
                           "POST /api/1.0/device/%s/datas HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "Accept: */*\r\n"
                           "Authorization: Basic %s\r\n"
                           "Content-Length: %ld\r\n"
                           "Content-Type: application/json;charset=utf-8\r\n"
                           "Connection: close\r\n"
                           "\r\n"
                           "%s\r\n",
                           device, ip, base_id, strlen(json_body), json_body);

    int sockfd = tcp_connect(ip, HTTP_PORT);
    if (sockfd < 0) return -1;

    int ret = http_post(sockfd, request, req_len);
    close(sockfd);
    return ret;
}

// 下载传感器状态 (发送 GET 请求)
int download_sensor_status(const char *ip, const char *device,
                           const char *sensor, const char *id)
{
    char base_id[256];
    base64_encode((unsigned char *)base_id, (const unsigned char *)id);

    // 构建 GET 请求
    char request[BUFFER_SIZE];
    int req_len = snprintf(request, sizeof(request),
                           "GET /api/1.0/device/%s/sensor/%s/data HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "Accept: */*\r\n"
                           "Authorization: Basic %s\r\n"
                           "Content-Length: 0\r\n"
                           "Connection: close\r\n"
                           "\r\n",
                           device, sensor, ip, base_id);

    int sockfd = tcp_connect(ip, HTTP_PORT);
    if (sockfd < 0) return -1;

    // 发送请求
    int sent = 0;
    while (sent < req_len)
    {
        int n = send(sockfd, request + sent, req_len - sent, 0);
        if (n <= 0)
        {
            close(sockfd);
            return -2;
        }
        sent += n;
    }

    // 接收并打印响应 (简单示例)
    char resp[BUFFER_SIZE];
    int recv_total = 0;
    while (1)
    {
        int n = recv(sockfd, resp + recv_total, sizeof(resp) - recv_total - 1, 0);
        if (n <= 0) break;
        recv_total += n;
    }
    resp[recv_total] = '\0';

    // 打印响应内容 (实际可以解析 JSON)
    printf("Download response: %s\n", resp);

    close(sockfd);
    return 0;
}