#ifndef PROCESS_POOL_H
#define PROCESS_POOL_H

#include "iot_gateway.h"

typedef struct
{
    pid_t pid;          // 子进程 PID
    int fifo_fd;        // 与子进程通信的命名管道文件描述符（主进程端）
    char fifo_name[64]; // 管道名称（用于 unlink）
} process_node_t;

int init_process_pool(void);
void process_pool_add_task(const char *cmd);
void process_pool_cleanup(void);

#endif