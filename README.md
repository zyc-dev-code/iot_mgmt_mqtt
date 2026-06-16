# 物联网设备管理平台



## 1.  技术栈

- 组播 (`serve` 和 `client` 加入多播组, 端口一致, 并且同一局域网下)
- 进程池 (接收客户端发来的数据, 解析后给线程池添加任务)
- 线程池 + 任务队列 (处理进程池发来的任务, 把数据上传到云平台)
- 令牌桶 (控制客户端发来的数据, 限流)
- 闹钟库 (服务器健康检测)
- `IPC` 通信 (进程之间通信, 传递数据)
- 守护进程 (项目后台运行, 脱离控制终端)
- 日志模块 (记录项目日志信息, 错误日志信息等)
- 配置模块 (配置文件, 只加载一次)
- 密码认证 (建立 TCP 连接时需要身份验证)
- `fcntl` 设置非阻塞, `poll` 监听文件描述符(网络套接字描述符 + 信号管道描述符), 等待它变为就绪态, 并处理事件



## 2.  项目过程

- 两个 103 开发板采集温湿度数据, 通过组播发送给 `serve` 端

- 一个 407 开发板可以扫描附近 `Wi-Fi` , 能选择 Wi-Fi 后进行密码连接; 然后也采集温湿度数据, 通过组播发送给 `serve` 端

  - 密码输入支持数字, 字母大小写, 34 个特殊符号
  - 支持密码换行, 最多支持 33 个密码长度
  - 过滤中文 Wi-Fi 名

- `serve` 端收到数据后可在日志中打印接收的三个节点的数据, 然后可上传云平台

  - 3 个节点共 6 个传感器, 上传至云平台
  - 展示云平台数据

  

  

##  3.  其他

- 日志模块会根据当前日期创建对应时间的日志文件, 分天创建

- `makefile` 文件中提供多个方便的指令

  - `make all`  编译项目文件
  - `make clean`  清理项目文件
  - `sudo make rund`  运行项目, 并且加载配置文件, 并且以守护进程运行
  - `sudo make stop`  停止项目, 释放资源, 销毁线程池, 进程池, 完美退出
  - `make status`  可查看项目运行状态

- 每次建立 `TCP` 连接都需要身份验证

  - ```shell
    telnet 10.25.140.50 3322
    ```

- `make status` 或 `ps -e -o user,pid,ppid,pgid,sid,stat,start,command | grep iot_gateway` 展示进程状态信息

- 

- 配置文件都是 `key=value`, `config.c` 会进行解析, 不用配置文件, 则使用默认宏配置

- 信号管道, 通过管道来处理信号, 保证程序的响应性 和安全性 (避免主循环会被信号中断)

- ```c
  sigaction(SIGINT, &sa, NULL);   // Ctrl+C
  sigaction(SIGTERM, &sa, NULL);  // kill 命令默认信号  (kill <pid>)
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
  ```

  

- ```
  用户 Ctrl+C
      ↓
  SIGINT 发送到进程
      ↓
  signal_handler() 被调用
      ↓
  write(g_signal_pipe[1], &sig, 1)  // 写入管道
      ↓
  主循环 poll() 检测到管道可读
      ↓
  read(g_signal_pipe[0], &sig, 1)   // 读取信号
      ↓
  设置 g_shutdown_flag = 1
      ↓
  退出主循环，执行 cleanup_all()
      ↓
  程序正常退出
  ```



- 双 `fork()`  守护进程化 

第一次 `fork()`: 脱离终端控制
    父进程退出后, 子进程调用 `setsid()` 创建新会话, 脱离控制终端
    使子进程成为新会话的会长和新进程组的组长

第二次 `fork()`: 防止获取控制终端
    虽然第一次 `fork()` 后的子进程已经脱离了原终端, 但它作为会话组长, 
    在某些系统 (如 `System V`) 中, 如果后续打开一个尚未有控制终端的终端设备, 仍然可能自动获取一个控制终端
    通过再次 `fork()`, 产生的孙子进程不再是会话组长，永远无法再获得控制终端, 更加安全
    父进程 (第一个子进程) 退出后, 孙子进程变成孤儿进程, 被 `systemd` (院长) 收养, 避免了僵尸进程问题

第一个子进程是 "会长", 有资格当终端的主人; 孙子进程是 "普通会员", 永远没资格, 所以更安全
我们想要的就是这个 "永远没资格" 的进程来做守护进程, 因此第一个子进程要主动退出, 让孙子进程接替



```shell
xinming@07_iot_device_management_platform$ ps -e -o user,pid,ppid,pgid,sid,stat,start,command | grep iot_gateway
root       17713    1682   17712   17712 Sl   19:55:21 ./iot_gateway ./iot_gateway.conf -d
root       17718   17713   17712   17712 S    19:55:21 ./iot_gateway ./iot_gateway.conf -d
root       17719   17713   17712   17712 S    19:55:21 ./iot_gateway ./iot_gateway.conf -d
root       17720   17713   17712   17712 S    19:55:21 ./iot_gateway ./iot_gateway.conf -d
root       17721   17713   17712   17712 S    19:55:21 ./iot_gateway ./iot_gateway.conf -d
xinming    17735    3596   17734    3596 S+   19:55:43 grep --color=auto iot_gateway
xinming@07_iot_device_management_platform$ 
```

为什么守护进程  `PID=17713` 的组 ID 和会话 ID 是 `PGID=17712`、`SID=17712`？

- 这是 `double fork()` 的效果：
- 第一次 `fork()` → 子进程（`PID=17712`）-

- 父进程退出

- 子进程调用 `setsid()` → 成为新会话的领导，此时它的 `SID = 17712`

- 第二次 `fork()` → 孙子进程（`PID=17713`）

- 第一个子进程（`17712`）立即退出

- 孙子进程继承了父进程（`17712`）的 `PGID=17712` 和 `SID=17712`

- 孙子进程的 `PPID` 变成 `1 或 1682`（被 `init 或者 systemd` 收养），且没有控制终端

- 让最终进程不是会话领导，从而永远无法重新获得控制终端（更安全）

- 同时彻底脱离原终端，父进程变为 `init 或者 systemd`





## 4.  MQTT

安装开发库

```shell
sudo apt install libmosquitto-dev
```









