#include "config.h"
#include <ctype.h>

// 去除字符串首尾空白字符
static char *trim(char *str)
{
    if (str == NULL) return NULL;
    while (isspace((unsigned char)*str)) str++;   // 跳过前导空白
    if (*str == 0) return str;                    // 空字符串
    char *end = str + strlen(str) - 1;            // 指向末尾
    while (end > str && isspace((unsigned char)*end)) end--; // 跳过尾部空白
    end[1] = '\0';                                // 添加结尾符
    return str;
}

// 解析配置文件 (key=value 格式)
int init_config(const char *conf_file, int must_exist)
{
    // 设置默认值 (来自宏定义)
    g_config.tcp_port = TCP_PORT;
    g_config.udp_port = UDP_PORT;
    g_config.max_clients = MAX_CLIENTS;
    strcpy(g_config.log_path, LOG_DIR);
    g_config.log_level = LOG_INFO;
    strcpy(g_config.admin_user, "xinming");  // 用户名
    g_config.token_cps = 1024;
    g_config.token_burst = 4096;
    g_config.thread_pool_size = 10;
    g_config.process_pool_size = 4;

    strcpy(g_config.cloud_ip, CLOUD_IP);
    strcpy(g_config.cloud_device, CLOUD_DEVICE);
    strcpy(g_config.api_key, API_KEY);

    g_config.node1_temp_id = NODE_1_TEMP_SENSOR_ID;
    g_config.node1_humi_id = NODE_1_HUMI_SENSOR_ID;

    g_config.node2_temp_id = NODE_2_TEMP_SENSOR_ID;
    g_config.node2_humi_id = NODE_2_HUMI_SENSOR_ID;

    g_config.node3_temp_id = NODE_3_TEMP_SENSOR_ID;
    g_config.node3_humi_id = NODE_3_HUMI_SENSOR_ID;


    strcpy(g_config.mqtt_broker, "39.106.165.165");
    g_config.mqtt_port = 1883;
    strcpy(g_config.mqtt_client_id, "iot_gateway");
    g_config.mqtt_qos = 0;


    // 尝试打开配置文件
    FILE *fp = fopen(conf_file, "r");  // 以只读的方式打开配置文件
    if (fp == NULL)
    {
        if (must_exist)
        {
            perror("fopen config file");
            return -1;   // 用户指定了配置文件但文件不存在 -> 失败
        }
        else
        {
            // 用户未指定配置文件，使用默认配置即可
            return 0;
        }
    }

    // 从配置文件中读取读数据并解析
    char line[512];
    while (fgets(line, sizeof(line), fp))
    {
        // 跳过注释行和空行
        if (line[0] == '#' || line[0] == '\n')
            continue;

        // 查找等号
        char *eq = strchr(line, '=');
        if (eq == NULL)
            continue;
        *eq = '\0';  // 分隔键和值
        char *key = trim(line);
        char *value = trim(eq + 1);

        if (strcmp(key, "tcp_port") == 0)
        {
            g_config.tcp_port = atoi(value);
        }
        else if (strcmp(key, "udp_port") == 0)
        {
            g_config.udp_port = atoi(value);
        }
        else if (strcmp(key, "max_clients") == 0)
        {
            g_config.max_clients = atoi(value);
        }
        else if (strcmp(key, "log_path") == 0)
        {
            strncpy(g_config.log_path, value, sizeof(g_config.log_path) - 1);
            g_config.log_path[sizeof(g_config.log_path) - 1] = '\0';
        }
        else if (strcmp(key, "log_level") == 0)
        {
            g_config.log_level = atoi(value);
        }
        else if (strcmp(key, "admin_user") == 0)
        {
            strncpy(g_config.admin_user, value, sizeof(g_config.admin_user) - 1);
            g_config.admin_user[sizeof(g_config.admin_user) - 1] = '\0';
        }
        else if (strcmp(key, "token_cps") == 0)
        {
            g_config.token_cps = atoi(value);
        }
        else if (strcmp(key, "token_burst") == 0)
        {
            g_config.token_burst = atoi(value);
        }
        else if (strcmp(key, "thread_pool_size") == 0)
        {
            g_config.thread_pool_size = atoi(value);
        }
        else if (strcmp(key, "process_pool_size") == 0)
        {
            g_config.process_pool_size = atoi(value);
        }
        else if (strcmp(key, "cloud_ip") == 0)
        {
            strncpy(g_config.cloud_ip, value, sizeof(g_config.cloud_ip) - 1);
            g_config.cloud_ip[sizeof(g_config.cloud_ip) - 1] = '\0';
        }
        else if (strcmp(key, "cloud_device") == 0)
        {
            strncpy(g_config.cloud_device, value, sizeof(g_config.cloud_device) - 1);
            g_config.cloud_device[sizeof(g_config.cloud_device) - 1] = '\0';
        }
        else if (strcmp(key, "api_key") == 0)
        {
            strncpy(g_config.api_key, value, sizeof(g_config.api_key) - 1);
            g_config.api_key[sizeof(g_config.api_key) - 1] = '\0';
        }
        else if (strcmp(key, "node_1_temp_sensor_id") == 0)
        {
            g_config.node1_temp_id = atoi(value);
        }
        else if (strcmp(key, "node_1_humi_sensor_id") == 0)
        {
            g_config.node1_humi_id = atoi(value);
        }
        else if (strcmp(key, "node_2_temp_sensor_id") == 0)
        {
            g_config.node2_temp_id = atoi(value);
        }
        else if (strcmp(key, "node_2_humi_sensor_id") == 0)
        {
            g_config.node2_humi_id = atoi(value);
        }
        else if (strcmp(key, "node_3_temp_sensor_id") == 0)
        {
            g_config.node3_temp_id = atoi(value);
        }
        else if (strcmp(key, "node_3_humi_sensor_id") == 0)
        {
            g_config.node3_humi_id = atoi(value);
        }

        else if (strcmp(key, "mqtt_broker") == 0)
            strncpy(g_config.mqtt_broker, value, sizeof(g_config.mqtt_broker) - 1);
        else if (strcmp(key, "mqtt_port") == 0)
            g_config.mqtt_port = atoi(value);
        else if (strcmp(key, "mqtt_client_id") == 0)
            strncpy(g_config.mqtt_client_id, value, sizeof(g_config.mqtt_client_id) - 1);
        else if (strcmp(key, "mqtt_qos") == 0)
            g_config.mqtt_qos = atoi(value);
    }

    fclose(fp);
    return 0;
}