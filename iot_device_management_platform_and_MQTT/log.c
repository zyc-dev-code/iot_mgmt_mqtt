#include "log.h"
#include <time.h>
#include <stdarg.h>

static FILE *log_fp = NULL;          // 当前日志文件指针
static char current_log_date[11];    // 当前日志日期 YYYY-MM-DD

// 获取当前日期字符串 (格式 2026-04-14)
static void get_date_str(char *buf, size_t size)
{
    time_t now = time(NULL);  // 获取时间戳
    struct tm *tm = localtime(&now);  // 转换为本地时间
    strftime(buf, size, "%Y-%m-%d", tm);  // 格式化为本地时间字符串
}

// 检查并滚动日志文件 (按天)
static void check_rollover(void)
{
    char new_date[11];
    get_date_str(new_date, sizeof(new_date));  // 获取当前日期字符串

    if (strcmp(current_log_date, new_date) != 0)
    {
        // 日期变化, 关闭旧文件, 打开新文件
        if (log_fp) 
            fclose(log_fp);

        char logfile[512];
        snprintf(logfile, sizeof(logfile), "%s/iot_%s.log", g_config.log_path, new_date);

        log_fp = fopen(logfile, "a");  // 追加
        if (log_fp)
        {
            strcpy(current_log_date, new_date);
            setbuf(log_fp, NULL);   // 无缓冲, 实时写入
        }
    }
}

// 初始化日志系统
int init_log(void)
{
    // 将相对路径转换为绝对路径（防止守护进程 chdir("/") 后失效）
    if (g_config.log_path[0] != '/')
    {
        char cwd[256];
        if (getcwd(cwd, sizeof(cwd)) != NULL)
        {
            char abs_path[512];
            snprintf(abs_path, sizeof(abs_path), "%s/%s", cwd, g_config.log_path);
            strncpy(g_config.log_path, abs_path, sizeof(g_config.log_path) - 1);
            g_config.log_path[sizeof(g_config.log_path) - 1] = '\0';
        }
    }

    // 创建日志目录
    if (mkdir(g_config.log_path, 0755) != 0 && errno != EEXIST)
    {
        perror("mkdir failed, fallback to /tmp");
        strcpy(g_config.log_path, "/tmp");
        if (mkdir(g_config.log_path, 0755) != 0 && errno != EEXIST)
        {
            fprintf(stderr, "Cannot create /tmp for log\n");
            return -1;
        }
    }

    // 获取当前日期
    get_date_str(current_log_date, sizeof(current_log_date));

    // 构建日志文件路径
    char logfile[512];
    snprintf(logfile, sizeof(logfile), "%s/iot_%s.log", g_config.log_path, current_log_date);

    log_fp = fopen(logfile, "a");
    if (log_fp == NULL)
    {
        perror("fopen log file failed, try /tmp fallback");
        snprintf(logfile, sizeof(logfile), "/tmp/iot_gateway_fallback.log");
        log_fp = fopen(logfile, "a");
        if (log_fp == NULL)
        {
            perror("fopen fallback log failed");
            return -1;
        }
        fprintf(stderr, "Warning: using fallback log file %s\n", logfile);
    }

    setbuf(log_fp, NULL);
    return 0;
}


// 关闭日志文件
void close_log(void)
{
    if (log_fp) 
        fclose(log_fp);
}

// 核心日志写入函数
void log_write(log_level_t level, const char *file, int line, const char *fmt, ...)
{
    check_rollover();  // 检查是否需要滚动

    if (log_fp == NULL) 
        return;

    // 获取当前时间字符串
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char time_str[20];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm);

    // 级别字符串
    const char *level_str[] = { "FATAL", "ERROR", "WARN", "INFO", "DEBUG" };

    // 写入日志头部
    fprintf(log_fp, "[%s] [%s] %s:%d ", time_str, level_str[level], file, line);

    // 写入可变参数内容
    va_list args;
    va_start(args, fmt);
    vfprintf(log_fp, fmt, args);
    va_end(args);
    fprintf(log_fp, "\n");
    fflush(log_fp);

    // 如果是 FATAL 级别, 立即 flush 并退出
    if (level == LOG_FATAL)
    {
        fclose(log_fp);
        exit(1);
    }
}