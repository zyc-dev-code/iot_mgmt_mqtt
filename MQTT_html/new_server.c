#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <errno.h>
#include "pthread_pool/pool.h"
#include "protocol.h"
#include "me_log/logger.h"
#include "bucket/tbf.h"

#define MAX_EVENTS 1024


static void *handle_client(void *arg);
typedef struct
{
    int client_fd;          //客户端的socket文件描述符
    int upserver_fd;        //上游服务的socket文件描述符

    int busy;               //忙标志位
}conn_t;


static void set_nonblock(int fd)
{
    int flags = fcntl(fd,F_GETFL);
    fcntl(fd,F_SETFL,flags|O_NONBLOCK);   //设置文件描述符为非阻塞
}
int td = 0;
int main()
{
    int listenfd;    //接收客户端连接

    struct sockaddr_in lo_addr;       //本地服务的地址结构体
    struct sockaddr_in up_addr;    //上游服务的地址结构体

    thr_pool_t *pool = NULL;
    thr_pool_init(&pool,4,50,100);  //初始化线程池

    if(logger_init("server.log") != 0)  //初始化日志配置
    {
        printf("log init failed\n");
        return -1;
    }
/*****************************初始化令牌桶**********************/
    td = tbf_init(10,20);
    if(td < 0)
    {
        LOG_ERROR("tbf_init()");
        return -2;
    }
/*****************************监听本地tcp服务***********************************/
    listenfd = socket(AF_INET,SOCK_STREAM,0);      //创建需要监听的流式套接字
    if(listenfd == -1)
    {
        LOG_ERROR("listenfd socket create failed");
        return -1;
    }
    memset(&lo_addr,0,sizeof(lo_addr));
    lo_addr.sin_family = AF_INET;
    lo_addr.sin_addr.s_addr = INADDR_ANY;     //监听到本地所有ip的端口上
    lo_addr.sin_port = htons(LO_SERVER_PROT);
    set_nonblock(listenfd);                  //将该文件描述符设置为非阻塞
    if(bind(listenfd,(struct sockaddr *)&lo_addr,sizeof(lo_addr)) == -1)
    {
        close(listenfd);
        LOG_ERROR("bind() failed");
        return -1;
    }
    if(listen(listenfd,128) == -1)
    {
        LOG_ERROR("listen to socket failed");
        return -1;
    }
/*****************************初始化上游服务配置**********************************/
    memset(&up_addr,0,sizeof(up_addr));
    up_addr.sin_family = AF_INET;       //初始化上游连接的IPV4的套接字
    inet_aton(UP_SERVER_IP,&up_addr.sin_addr);   //告诉程序： 我要去连接哪台服务器
    up_addr.sin_port =htons(UP_SERVER_PROT); //初始化连接服务的端口号

/*****************************开启多路IO epoll***********************************/


    int epfd = epoll_create(1);   //创建一个epoll监视器参数1没有意义随便写一个大于0的数字就可以
    struct epoll_event ev,events[MAX_EVENTS];
    ev.events = EPOLLIN;    //表示监听事件fd上是否有数据可读，可读表示有新的客户端连接
    ev.data.fd = listenfd;  // 这个事件是哪个 fd 的（方便后面取出来）
    epoll_ctl(epfd,EPOLL_CTL_ADD,listenfd,&ev);  //把listenfd加入epoll监控
                                                    /*
                                                    epfd	epoll实例
                                                    EPOLL_CTL_ADD	添加监控
                                                    listenfd	要监控的fd
                                                    &ev	监控什么事件
                                                    */
    
    /*******************************epoll 非阻塞 线程池**********************************/  
    while(1)
    {
        int i = 0;
        int n = epoll_wait(epfd,events,MAX_EVENTS,-1);  //等待事件发生

        for(i = 0;i < n;i++)    //遍历所有就绪事件
        {
            if(events[i].data.fd == listenfd)  //判断服务器监听的socket
            {
                while(1)  //循环 accept（重点！ET模式必须这样）
                {
                    int clientfd = accept(listenfd,NULL,NULL);   //接受一个新客户端连接
                    
                    if(clientfd == -1)   //没有新连接
                    {
                        if(errno == EAGAIN) break;
                        else break;
                    }
                    int upfd = socket(AF_INET, SOCK_STREAM, 0); //上游文件描述符
                    if(upfd == -1)
                    {
                        LOG_ERROR("clietfd is failed");
                        close(clientfd);
                        continue;
                    }
                    if(connect(upfd,(struct sockaddr *)&up_addr,sizeof(up_addr)) == -1)
                    {
                        LOG_ERROR("connect up_server failed, errno: %d\n", errno);
                        close(clientfd);
                        close(upfd);
                        continue;
                    }
                    LOG_INFO("✅ successfully connected to upstream server\n");
                    set_nonblock(upfd);
                    // 创建连接对象（核心）
                    conn_t *conn = malloc(sizeof(conn_t));
                    conn->client_fd = clientfd;
                    conn->upserver_fd = upfd;
                    conn->busy = 0;

                    set_nonblock(clientfd);

                    // 存的是 conn，不是 fd
                    ev.events = EPOLLIN | EPOLLET;
                    ev.data.ptr = conn;
                    epoll_ctl(epfd, EPOLL_CTL_ADD, clientfd, &ev);   //把clienfd 加入epoll
                }
            }
            else   //表示不是listenfd 是某个客户端发送了数据
            {
                conn_t *conn = (conn_t *)events[i].data.ptr; //为这个任务分配内存

                if(conn->busy == 1)
                    continue;

                conn->busy = 1;
                task_t t;
                t.job_fun = handle_client;
                t.arg = conn;
                thr_pool_add_task(pool, &t);  //把任务放到线程池
            }

        }
    }                                              
    return 0;
}

static void *handle_client(void *arg)
{
    conn_t *conn = (conn_t *)arg;
    int client_fd = conn->client_fd;
    int upstream_fd = conn->upserver_fd;

    char buf[1024];

    // 这个循环在单次处理中可能只执行一次或多次
    // 由于使用了非阻塞socket + ET模式，一次epoll事件可能无法读取所有数据
    // 所以这里用while循环尽量多读一些数据
    while(1)
    {
        int n = read(client_fd, buf, sizeof(buf));

        if(n > 0)
        {
            // ✅ 成功读到数据，进行令牌桶限流检查
            int tocken = tbf_fetch_token(td,1);
            if(tocken <= 0)
            {
                    LOG_ERROR("rate limit");
                    continue;
            }
            LOG_INFO("use 1 tocken ");
            int total = 0;

            // 确保所有数据都发送给上游服务器
            while(total < n)
            {
                int m = write(upstream_fd, buf + total, n - total);
                
                if(m > 0)
                {
                    // ✅ 成功写入m字节到上游服务器
                    total += m;
                    LOG_INFO("successfully sent %d bytes to upstream, total: %d/%d\n", m, total, n);
                }
                else if(m == -1 && errno == EAGAIN)
                {
                    // ⚠️ 上游服务器写缓冲满了，无法继续写入
                    // 这种情况应该保留数据，等待下次可写
                    // 但当前简单实现中，我们只是记录错误
                    LOG_ERROR("upstream buffer full, write failed. Lost %d bytes\n", n - total);
                    break;
                }
                else if(m == -1)
                {
                    // ❗ 其他写入错误，通常表示连接断开
                    LOG_ERROR("write to upstream failed, errno: %d\n", errno);
                    goto CLOSE_CONN;
                }
                else if(m == 0)
                {
                    // ❗ write返回0，表示连接可能有问题
                    LOG_ERROR("write returned 0, upstream may be closed\n");
                    goto CLOSE_CONN;
                }
            }
            
            // 数据发送完毕，打印完整的发送内容
            LOG_INFO("send complete: %.*s (total %d bytes)\n", n, buf, n);

            
        }

        else if(n == 0)
        {
            // ✅ 客户端主动关闭连接（n==0表示对端已关闭）
            LOG_INFO("client closed\n");
            goto CLOSE_CONN;
        }

        else
        {
            // ❗ read返回-1，表示发生错误或无数据
            if(errno == EAGAIN)
            {
                // ✅ EAGAIN表示非阻塞socket当前无数据可读
                // 这是正常情况，不是错误！
                // 此时应该释放busy标志，让epoll下次有数据时再次分配任务给线程处理
                // 这样可以让其他连接的线程也能处理任务，提高效率
                LOG_INFO("EAGAIN: no data available now, release thread\n");
                conn->busy = 0;
                return NULL;  // ✅ 返回线程，而不是break
            }
            else
            {
                // 其他读错误，关闭连接
                LOG_ERROR("read error\n");
                goto CLOSE_CONN;
            }
        }
    }

    // 注意：由于上面的while(1)中处理了所有情况
    // 正常流程会通过goto CLOSE_CONN或return跳出
    // 这行代码理论上不会被执行，但保留以防万一
    conn->busy = 0;
    return NULL;


CLOSE_CONN:
    // ✅ 统一的连接关闭逻辑（重要！）
    // 无论是客户端断开、上游断开还是其他错误，都在这里统一处理

    // 关闭客户端连接
    close(client_fd);
    
    // 关闭上游服务器连接
    close(upstream_fd);

    // 释放conn结构体的内存
    free(conn);

    return NULL;
}