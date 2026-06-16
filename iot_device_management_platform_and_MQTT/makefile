# 编译器与标志
CC = gcc
#CFLAGS = -Wextra -g -O2 -pthread
CFLAGS = -g -O2 -pthread
LDFLAGS = -lpthread -lcrypt -lmosquitto

# 源文件列表
SRCS = main.c config.c log.c daemon.c password_auth.c \
       process_pool.c io_multiplexing.c pool.c queue.c \
       tbf.c anytimer.c base64.c iot_linux.c mqtt_client.o

# 生成的目标文件
OBJS = $(SRCS:.c=.o)

# 可执行文件名
TARGET = iot_gateway

# 默认目标+
all: $(TARGET)
$(TARGET): $(OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

# 编译规则
%.o: %.c iot_gateway.h
	$(CC) $(CFLAGS) -c $< -o $@

# 清理
clean:
	rm -f $(OBJS) $(TARGET)

# 运行（前台）
run: $(TARGET)
	./$(TARGET) ./iot_gateway.conf

# 守护进程模式运行
rund: $(TARGET)
	./$(TARGET) ./iot_gateway.conf -d

# 停止服务（依赖 PID 文件）
# kill -0 $$PID: 检查 $$PID 进程是否存在
# 2>/dev/null: 将错误输出（如进程不存在）重定向到 /dev/null, 避免显示错误信息
stop:
	@if [ -f /var/run/iot_gateway.pid ]; then \
		PID=`cat /var/run/iot_gateway.pid`; \
		if kill -0 $$PID 2>/dev/null; then \
			kill $$PID && echo "Stopped"; \
		else \
			echo "Process $$PID not running, removing stale PID file"; \
			rm -f /var/run/iot_gateway.pid; \
		fi \
	else \
		echo "PID file not found"; \
	fi

# 查看状态
status:
	@ps -e -o user,pid,ppid,pgid,sid,stat,start,command | grep iot_gateway | grep -v grep || echo "Not running"

# 重启
restart: stop rund

# 卸载
uninstall:
	rm -f /usr/local/bin/$(TARGET)

# 将这些目标声明为 "伪目标", 确保每次调用都会执行对应的命令, 不受同名文件的影响
.PHONY: all clean run rund stop status restart install uninstall