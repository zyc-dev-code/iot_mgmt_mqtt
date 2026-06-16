#include "iot_gateway.h"
#include "config.h"
#include "log.h"
#include "daemon.h"
#include "password_auth.h"
#include "process_pool.h"
#include "io_multiplexing.h"
#include "pool.h"
#include "tbf.h"
#include "anytimer.h"
#include <signal.h>
#include "mqtt_client.h"

// 全局变量定义
gateway_config_t g_config; // 配置实例（由 config.c 填充）
int g_shutdown_flag = 0;   // 退出标志
int g_signal_pipe[2];      // 信号管道

// 信号处理函数：将信号写入管道，唤醒主循环
static void signal_handler(int sig)
{
    write(g_signal_pipe[1], &sig, 1);
}

static void heartbeat_callback(void *arg)
{
    LOG_INFO("Heartbeat: server running");
}

// 初始化信号管道并注册信号处理
int init_signal_pipe(void)
{
    // 创建匿名管道
    if (pipe(g_signal_pipe) < 0) return -1;

    // 设置非阻塞 (避免读阻塞)
    fcntl(g_signal_pipe[0], F_SETFL, O_NONBLOCK);
    fcntl(g_signal_pipe[1], F_SETFL, O_NONBLOCK);

    struct sigaction sa;
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa, NULL);   // Ctrl+C
    sigaction(SIGTERM, &sa, NULL);  // kill 命令默认信号 (kill <pid>)
    // 捕获这两个终止信号, 允许程序在退出前进行资源清理（关闭连接、释放内存、写日志等）
    sigaction(SIGHUP, &sa, NULL);   // 配置重载信号 (守护进程重新加载配置文件)
    // 发送信号 kill -HUP "cat /var/run/iot_gateway.pid"
    /*
        static void signal_handler(int sig) {
            if (sig == SIGHUP) {
                reload_config();  // 重新加载配置而不退出
            } else {
                write(g_signal_pipe[1], &sig, 1);  // 退出信号
            }
        }
    */
    signal(SIGPIPE, SIG_IGN);
    // 信号触发 : 向已关闭连接的 socket 写数据时, 系统就会发送 SIGPIPE
    // 忽略 SIGPIPE 信号, 因为 SIGPIPE 默认行为是 终止程序 (这不是我们想要, 我们想要程序继续运行)
    
    return 0;
}

// 清理所有资源 (保留)
void cleanup_all(void)
{
    LOG_INFO("Cleaning up resources...");
    // 注意：线程池、进程池、令牌桶等已在各模块内部清理，这里可调用相应销毁函数
    // 但 pool_destroy 需要外部传入 pool_t*，而 io_multiplexing 中持有指针，需通过全局或接口
    // 为简化，可在 main 中保存指针并销毁。
}

int main(int argc, char *argv[])
{
    int daemonize = 0;  // 是否使用守护进程标志
    const char *conf_file = CONFIG_FILE;  // 配置文件路径
    int config_provided = 0;   // 用户是否显式指定了配置文件

    // 解析命令行参数
    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "-d") == 0)
            daemonize = 1;
        else
        {
            conf_file = argv[i];
            config_provided = 1;   // 用户指定了配置文件路径
        }
    }

    // 加载配置
    if (init_config(conf_file, config_provided) != 0)
    {
        fprintf(stderr, "Failed to load config\n");
        return -1;
    }

    // 初始化日志
    if (init_log() != 0)
    {
        fprintf(stderr, "Failed to init log\n");
        return -2;
    }
    LOG_INFO("IoT Gateway starting...");

    // 守护进程化
    if (daemonize)
    {
        if (init_daemon() != 0)
        {
            LOG_FATAL("Daemonize failed");
            return -3;
        }
    }

    // 创建 PID 文件
    if (init_pid_file() != 0)
    {
        LOG_FATAL("PID file check failed, another instance running?");
        return -4;
    }

    // 初始化信号管道
    if (init_signal_pipe() != 0)
    {
        LOG_FATAL("Signal pipe init failed");
        return -5;
    }

    // 密码认证模块
    if (init_password_auth() != 0)
    {
        LOG_FATAL("Password auth init failed");
        return -6;
    }

    // 令牌桶（用于 UDP 限流）
    int tbf_id = tbf_init(g_config.token_cps, g_config.token_burst);
    if (tbf_id < 0)
    {
        LOG_FATAL("Token bucket init failed");
        return -7;
    }

    // 线程池
    pool_t *thread_pool = NULL;
    if (pool_init(&thread_pool, g_config.thread_pool_size) != 0)
    {
        LOG_FATAL("Thread pool init failed");
        return -8;
    }


    // 初始化 MQTT 客户端
    if (init_mqtt_client() != 0)
    {
        LOG_WARN("MQTT init failed, continue without MQTT");
    }

    // 进程池
    if (init_process_pool() != 0)
    {
        LOG_FATAL("Process pool init failed");
        return -9;
    }

    // 初始化网络 sockets
    int tcp_fd, udp_fd;
    if (init_network_sockets(&tcp_fd, &udp_fd) != 0)
    {
        LOG_FATAL("Network sockets init failed");
        return -10;
    }

    // 将线程池和令牌桶传递给 IO 模块
    set_pool_and_tbf(thread_pool, tbf_id);

    // 启动闹钟调度器（每分钟心跳）
    anytimer_init(60, heartbeat_callback, NULL);

    // 进入主事件循环（poll）
    LOG_INFO("Gateway started, entering poll loop");
    init_poll_loop(tcp_fd, udp_fd);

    // 退出清理
    g_shutdown_flag = 1;
    pool_destroy(thread_pool);
    cleanup_mqtt_client();
    process_pool_cleanup(); 
    tbf_destroy(tbf_id);
    close(tcp_fd);
    close(udp_fd);
    close(g_signal_pipe[0]);
    close(g_signal_pipe[1]);
    close_log();



    LOG_INFO("Gateway exited.");
    return 0;
}
