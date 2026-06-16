#include "io_multiplexing.h"
#include "pool.h"
#include "tbf.h"
#include "password_auth.h"
#include "iot_gateway.h"
#include "log.h"
#include "iot_linux.h"
#include <sys/socket.h>
#include <netinet/tcp.h>

static pool_t *g_thread_pool = NULL;  // 线程池指针 (在 main 中初始化后设置)
static int g_tbf_id = -1;  // 令牌桶描述符

// 设置 socket 非阻塞
static int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);

    if (flags == -1) 
        return -1;

    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}
 
// 初始化 TCP 监听 socket 和 UDP socket
int init_network_sockets(int *tcp_fd, int *udp_fd)
{
    // TCP socket
    *tcp_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (*tcp_fd < 0) 
        return -1;

    int opt = 1;

    setsockopt(*tcp_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in tcp_addr;
    memset(&tcp_addr, 0, sizeof(tcp_addr));

    tcp_addr.sin_family = AF_INET;
    tcp_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    tcp_addr.sin_port = htons(g_config.tcp_port);

    if (bind(*tcp_fd, (struct sockaddr *)&tcp_addr, sizeof(tcp_addr)) < 0) 
        return -2;

    if (listen(*tcp_fd, 128) < 0) 
        return -3;

    set_nonblocking(*tcp_fd);

    // UDP socket
    *udp_fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (*udp_fd < 0) 
        return -4;

    setsockopt(*udp_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in udp_addr;
    memset(&udp_addr, 0, sizeof(udp_addr));

    udp_addr.sin_family = AF_INET;
    udp_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    udp_addr.sin_port = htons(g_config.udp_port);

    if (bind(*udp_fd, (struct sockaddr *)&udp_addr, sizeof(udp_addr)) < 0) 
        return -5;

    set_nonblocking(*udp_fd);

    LOG_INFO("Network sockets initialized: TCP:%d UDP:%d", g_config.tcp_port, g_config.udp_port);
    return 0;
}

// 外部设置线程池和令牌桶 (由 main 调用)
void set_pool_and_tbf(pool_t *pool, int tbf_id)
{
    g_thread_pool = pool;
    g_tbf_id = tbf_id;
}

// TCP 客户端处理任务 (提交给线程池)
typedef struct
{
    int client_fd;
    char data[BUF_SIZE];
    int len;
} tcp_task_t;

static void *handle_tcp_client(void *arg)
{
    tcp_task_t *task = (tcp_task_t *)arg;
    // 这里简单回显, 实际可以解析协议
    char resp[BUF_SIZE];
    snprintf(resp, sizeof(resp), "ECHO: %s\n", task->data);
    send(task->client_fd, resp, strlen(resp), 0);
    LOG_INFO("TCP recv: %s", task->data);
    close(task->client_fd);  // 短连接, 处理完关闭
    free(task);
    return NULL;
}

// UDP数据处理 (提交给线程池)
typedef struct
{
    char data[BUF_SIZE];
    int len;
    struct sockaddr_in client_addr;
} udp_task_t;

static void *handle_udp_data(void *arg)
{
    udp_task_t *task = (udp_task_t *)arg;

    // 解析整数格式：{"id":3,"temp":2950,"humi":4400}
    int dev_id;
    int temp_int, humi_int;
    if (sscanf(task->data, "{\"id\":%d,\"temp\":%d,\"humi\":%d}", &dev_id, &temp_int, &humi_int) == 3)
    {

        float temp = temp_int / 100.0f;  // 还原为实际温度
        float humi = humi_int / 100.0f;  // 还原为实际湿度

        LOG_INFO("UDP recv: {\"id\":%d,\"temp\":%.2f,\"humi\":%.2f}", dev_id, temp, humi);

        // 构造传感器 ID 数组和数据数组（温度、湿度）
        int sensor_ids[6];
        double sensor_data[6] = { 0 };

        /* 每次收到任意节点数据，都重新读取静态保存的三个节点最新值，然后上传6个传感器 */
        // 静态变量保存三个节点的温湿度 (只初始化一次)
        static double node1_temp = 0, node1_humi = 0;
        static double node2_temp = 0, node2_humi = 0;
        static double node3_temp = 0, node3_humi = 0;

        // 更新对应节点的值
        switch (dev_id)
        {
            case 1:
                node1_temp = temp;
                node1_humi = humi;
                break;
            case 2:
                node2_temp = temp;
                node2_humi = humi;
                break;
            case 3:
                node3_temp = temp;
                node3_humi = humi;
                break;
            default:
                LOG_WARN("Unknown device id: %d", dev_id);
                free(task);
                return NULL;
        }

        // 构造 6 个传感器的 ID 数组（按照固定顺序：节点1温度、节点1湿度、节点2温度...）
        sensor_ids[0] = g_config.node1_temp_id;
        sensor_ids[1] = g_config.node1_humi_id;
        sensor_ids[2] = g_config.node2_temp_id;
        sensor_ids[3] = g_config.node2_humi_id;
        sensor_ids[4] = g_config.node3_temp_id;
        sensor_ids[5] = g_config.node3_humi_id;

        sensor_data[0] = node1_temp;
        sensor_data[1] = node1_humi;
        sensor_data[2] = node2_temp;
        sensor_data[3] = node2_humi;
        sensor_data[4] = node3_temp;
        sensor_data[5] = node3_humi;

        // 调用云平台上传函数（批量上传）
        int ret = upload_device_datas(g_config.cloud_ip, g_config.cloud_device,
                                      g_config.api_key, sensor_ids, sensor_data, 6);
        if (ret != 0)
        {
            LOG_ERROR("Upload to cloud failed for dev %d", dev_id);
        }
        else
        {
            LOG_INFO("Upload to cloud success for dev %d", dev_id);
        }
    }
    else
    {
        LOG_WARN("Invalid UDP data format: %s", task->data);
    }
    free(task);
    return NULL;
}

// poll 主循环
int init_poll_loop(int tcp_fd, int udp_fd)
{
    // 用于存储已连接的 TCP 客户端
    int client_fds[MAX_CLIENTS];
    int client_authenticated[MAX_CLIENTS];   // 每个客户端的认证标志
    int client_count = 0;
    memset(client_fds, 0, sizeof(client_fds));
    memset(client_authenticated, 0, sizeof(client_authenticated));


    struct pollfd fds[MAX_EVENTS];
    int nfds = 0;

    // 添加TCP监听socket
    fds[nfds].fd = tcp_fd;
    fds[nfds].events = POLLIN;
    nfds++;

    // 添加UDP socket
    fds[nfds].fd = udp_fd;
    fds[nfds].events = POLLIN;
    nfds++;

    // 添加信号管道读端（用于将信号转换为 IO 事件）
    fds[nfds].fd = g_signal_pipe[0];
    fds[nfds].events = POLLIN;
    nfds++;

    // 令牌桶初始化（由外部传入）
    if (g_tbf_id < 0)
    {
        LOG_ERROR("Token bucket not initialized");
        return -1;
    }

    while (!g_shutdown_flag)
    {
        int ret = poll(fds, nfds, 1000);  // 1s 超时
        if (ret < 0 && errno != EINTR)
        {
            LOG_ERROR("poll error");
            break;
        }
        // 处理 TCP 监听 socket
        if (fds[0].revents & POLLIN)
        {
            struct sockaddr_in client_addr;
            socklen_t addrlen = sizeof(client_addr);
            int client_fd = accept(tcp_fd, (struct sockaddr *)&client_addr, &addrlen);
            if (client_fd < 0)
            {
                if (errno != EAGAIN && errno != EWOULDBLOCK)
                    LOG_ERROR("accept failed");
            }
            else
            {
                set_nonblocking(client_fd);
                // 添加客户端到 poll 数组 (需要动态扩展, 这里简单示例只支持 MAX_CLIENTS)
                if (client_count < MAX_CLIENTS)
                {
                    fds[nfds].fd = client_fd;
                    fds[nfds].events = POLLIN;
                    nfds++;
                    client_fds[client_count] = client_fd;
                    client_authenticated[client_count] = 0;   // 新连接未认证
                    client_count++;
                }
                else
                {
                    LOG_WARN("Too many clients, reject");
                    close(client_fd);
                }
            }
        }

        // 处理 UDP socket
        if (fds[1].revents & POLLIN)
        {
            // 令牌桶限流: 尝试取 1 个令牌, 失败则丢弃
            if (tbf_fetch_token(g_tbf_id, 1) <= 0)
            {
                LOG_WARN("UDP rate limit, drop packet");

                // 需要将 UDP 数据读走丢弃，否则会一直触发
                char drop_buf[BUF_SIZE];
                struct sockaddr_in dummy;
                socklen_t dummy_len = sizeof(dummy);
                recvfrom(udp_fd, drop_buf, sizeof(drop_buf), 0, (struct sockaddr *)&dummy, &dummy_len);
                continue;
            }

            char buf[BUF_SIZE];
            struct sockaddr_in client_addr;
            socklen_t addrlen = sizeof(client_addr);
            int n = recvfrom(udp_fd, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&client_addr, &addrlen);
            if (n > 0)
            {
                buf[n] = '\0';

                // 创建任务提交给线程池
                udp_task_t *task = malloc(sizeof(udp_task_t));
                if (task)
                {
                    memcpy(task->data, buf, n + 1);
                    task->len = n;
                    task->client_addr = client_addr;
                    task_t pool_task;
                    pool_task.job = handle_udp_data;
                    pool_task.arg = task;
                    pool_add_task(g_thread_pool, &pool_task);
                }
            }
        }

        // 处理信号管道（优雅退出）
        if (fds[2].revents & POLLIN)
        {
            char sig_buf[64];
            read(g_signal_pipe[0], sig_buf, sizeof(sig_buf)); // 读空管道
            LOG_INFO("Received shutdown signal, exiting poll loop");
            break;
        }

        // 处理已连接的 TCP 客户端
        for (int i = 3; i < nfds; i++)
        {
            if (fds[i].revents & POLLIN)
            {
                int fd = fds[i].fd;
                // 查找该 fd 在 client_fds 中的索引
                int idx = -1;
                for (int j = 0; j < client_count; j++)
                {
                    if (client_fds[j] == fd)
                    {
                        idx = j;
                        break;
                    }
                }
                if (idx == -1) continue; // 理论上不会发生

                char buf[BUF_SIZE];
                int n = read(fd, buf, sizeof(buf) - 1);
                if (n <= 0)
                {
                    // 连接关闭，清理
                    close(fd);
                    fds[i].fd = -1;
                    // 从 client_fds 中移除（可简单标记为 -1，后续压缩）
                    client_fds[idx] = -1;
                    client_authenticated[idx] = 0;
                    continue;
                }
                buf[n] = '\0';
                // 去除末尾换行等
                buf[strcspn(buf, "\r\n")] = '\0';

                // 根据该连接的认证状态决定行为
                if (!client_authenticated[idx])
                {
                    if (authenticate_user(g_config.admin_user, buf))
                    {
                        client_authenticated[idx] = 1;
                        send(fd, "AUTH_OK\n", 8, 0);
                    }
                    else
                    {
                        send(fd, "AUTH_FAIL\n", 10, 0);
                        close(fd);
                        fds[i].fd = -1;
                        client_fds[idx] = -1;
                        client_authenticated[idx] = 0;
                    }
                    continue;
                }

                // 已认证，将任务提交线程池
                tcp_task_t *task = malloc(sizeof(tcp_task_t));
                if (task)
                {
                    task->client_fd = fd;
                    memcpy(task->data, buf, n + 1);
                    task->len = n;
                    task_t pool_task;
                    pool_task.job = handle_tcp_client;
                    pool_task.arg = task;
                    pool_add_task(g_thread_pool, &pool_task);
                    // 注意：handle_tcp_client 会关闭fd，所以这里不再关闭，但poll中需要移除该fd
                    fds[i].fd = -1;   // 防止再次处理
                }
            }
        }
        // 清理已关闭的fd（简单重构，实际需要压缩数组，为简洁省略）
    }
    return 0;
}