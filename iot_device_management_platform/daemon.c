#include "iot_gateway.h"
#include "daemon.h"
#include <sys/file.h>

// 守护进程化 (标准两次 fork)
/*
    第一次 fork(): 脱离终端控制
        父进程退出后, 子进程调用 setsid() 创建新会话, 脱离控制终端
        使子进程成为新会话的会长和新进程组的组长

    第二次 fork(): 防止获取控制终端
        虽然第一次 fork() 后的子进程已经脱离了原终端, 但它作为会话组长, 
        在某些系统 (如 System V) 中, 如果后续打开一个尚未有控制终端的终端设备, 仍然可能自动获取一个控制终端
        通过再次 fork(), 产生的孙子进程不再是会话组长，永远无法再获得控制终端, 更加安全
        父进程 (第一个子进程) 退出后, 孙子进程变成孤儿进程, 被 systemd (院长) 收养, 避免了僵尸进程问题

        第一个子进程是 "会长", 有资格当终端的主人; 孙子进程是 "普通会员", 永远没资格, 所以更安全
        我们想要的就是这个 "永远没资格" 的进程来做守护进程, 因此第一个子进程要主动退出, 让孙子进程接替
*/
int init_daemon(void)
{
    pid_t pid = fork();  // 第一个子进程
    if (pid == -1)
        return -1;

    // 父进程退出
    if (pid > 0) 
        exit(0);

    setsid();  // 创建新会话, 脱离控制终端, 使子进程成为新会话的会长和新进程组的组长

    pid = fork();  // 第二个子进程 (孙子进程, 真正的守护进程)
    if (pid == -1)
        return -2;

    // 退出第一个子进程
    if (pid > 0) 
        exit(0);
    
    // 改变工作目录到根目录
    chdir("/");

    // 重设文件权限掩码
    umask(0);

    // 将文件描述符 0 1 2 重定向到 "/dev/null" (防止守护进程误向终端输出信息或从终端读取输入)
    int fd = open("/dev/null", O_RDWR);  // 以读写的形式打开 /dev/null 文件
    if (fd < 0)
    {
        perror("open()");
        return -4;
    }

    dup2(fd, 0);  // 将文件描述符 0 重定向到 fd 指向的 /dev/null
    dup2(fd, 1);  // 将文件描述符 1 重定向到 fd 指向的 /dev/null
    dup2(fd, 2);  // 将文件描述符 2 重定向到 fd 指向的 /dev/null
    if (fd > 2)   // 关闭多余的 fd 文件描述符
        close(fd);

    return 0;
}

int init_pid_file(void)
{
    int fd = open(PID_FILE, O_RDWR | O_CREAT, 0666);
    if (fd < 0) return -1;

    // 尝试获取写锁
    if (flock(fd, LOCK_EX | LOCK_NB) == -1)
    {
        // 锁被占用，可能有实例在运行
        // 但为了保险，读取 PID 检查进程是否存在
        char buf[16];
        lseek(fd, 0, SEEK_SET);
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        if (n > 0)
        {
            buf[n] = '\0';
            pid_t pid = atoi(buf);
            if (pid > 0 && kill(pid, 0) == 0)
            {
                // 进程存在，返回错误
                close(fd);
                return -2;
            }
        }
        // 进程不存在，说明是残留文件，重新获取锁（先关闭再打开）
        close(fd);
        fd = open(PID_FILE, O_RDWR | O_CREAT, 0666);
        if (fd < 0) return -1;
        if (flock(fd, LOCK_EX | LOCK_NB) == -1)
        {
            close(fd);
            return -2;
        }
    }

    // 清空文件并写入当前 PID
    ftruncate(fd, 0);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d\n", getpid());
    write(fd, buf, strlen(buf));

    // 不关闭 fd，保持锁
    return 0;
}