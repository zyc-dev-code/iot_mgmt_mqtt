#include "process_pool.h"
#include "log.h"
#include <sys/wait.h>
#include <ctype.h>
#include <sys/socket.h>

// 实现进程池（socketpair 版本）
static process_node_t *processes = NULL;
static int pool_size = 0;

int init_process_pool(void)
{
    pool_size = g_config.process_pool_size;
    processes = calloc(pool_size, sizeof(process_node_t));
    if (!processes) return -1;

    for (int i = 0; i < pool_size; i++)
    {
        int sv[2];  // socketpair 描述符对
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0)
        {
            LOG_ERROR("socketpair failed");
            return -2;
        }
        pid_t pid = fork();
        if (pid == 0)
        {  // 子进程
            // 重置 SIGTERM 处理为默认，避免 SA_RESTART 影响
            struct sigaction sa;
            sa.sa_handler = SIG_DFL;
            sigemptyset(&sa.sa_mask);
            sa.sa_flags = 0;  // 清除 SA_RESTART
            sigaction(SIGTERM, &sa, NULL);
            sigaction(SIGINT, &sa, NULL);

            close(sv[0]);  // 关闭父端
            // 子进程从 sv[1] 读取命令，处理后再写回
            char buf[256];
            while (1)
            {
                ssize_t n = read(sv[1], buf, sizeof(buf) - 1);
                if (n <= 0) break;
                buf[n] = '\0';
                // 模拟执行任务：将命令转换为大写
                for (int j = 0; j < n; j++) buf[j] = toupper(buf[j]);
                write(sv[1], buf, n);
            }
            exit(0);
        }
        else if (pid > 0)
        {  // 父进程
            close(sv[1]);  // 关闭子端
            processes[i].pid = pid;
            processes[i].fifo_fd = sv[0]; // 将 socketpair 的父端视为 fifo_fd
            processes[i].fifo_name[0] = '\0';
            // 设置非阻塞（可选）
            int flags = fcntl(processes[i].fifo_fd, F_GETFL, 0);
            fcntl(processes[i].fifo_fd, F_SETFL, flags | O_NONBLOCK);
        }
        else
        {
            LOG_ERROR("fork failed");
            return -3;
        }
    }
    LOG_INFO("Process pool initialized with %d processes", pool_size);
    return 0;
}

// 向进程池添加一个任务（轮询分发）
void process_pool_add_task(const char *cmd)
{
    static int idx = 0;
    if (!processes || pool_size == 0) return;
    int fd = processes[idx % pool_size].fifo_fd;
    idx++;
    // 发送命令
    write(fd, cmd, strlen(cmd));
    // 注意：实际应用中应该将 fd 加入 poll 监听，以便异步读取结果。这里简化，仅演示发送。
    // 完整实现中，主循环会监听所有子进程的 fd，读取返回结果。
}

// 清理进程池：杀死所有子进程，关闭fd
void process_pool_cleanup(void)
{
    if (!processes) return;

    // 第一步：发送 SIGTERM
    for (int i = 0; i < pool_size; i++)
    {
        if (processes[i].pid > 0)
        {
            kill(processes[i].pid, SIGTERM);
        }
    }

    // 第二步：非阻塞等待，最多 3 秒
    int timeout = 30;  // 30 * 100ms = 3s
    while (timeout-- > 0)
    {
        int all_exited = 1;
        for (int i = 0; i < pool_size; i++)
        {
            if (processes[i].pid > 0)
            {
                int status;
                pid_t ret = waitpid(processes[i].pid, &status, WNOHANG);
                if (ret == 0)
                {
                    all_exited = 0;
                }
                else if (ret > 0)
                {
                    processes[i].pid = 0;  // 已回收
                }
            }
        }
        if (all_exited) break;
        usleep(100000);
    }

    // 第三步：超时后强制 kill -9
    for (int i = 0; i < pool_size; i++)
    {
        if (processes[i].pid > 0)
        {
            kill(processes[i].pid, SIGKILL);
            waitpid(processes[i].pid, NULL, 0);
        }
        if (processes[i].fifo_fd > 0) close(processes[i].fifo_fd);
    }

    free(processes);
    processes = NULL;
    LOG_INFO("Process pool cleaned up");
}
