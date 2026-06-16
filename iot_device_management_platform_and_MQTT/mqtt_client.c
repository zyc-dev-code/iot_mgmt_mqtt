#include "mqtt_client.h"
#include "iot_gateway.h"
#include "log.h"
#include <mosquitto.h>  // sudo apt install libmosquitto-dev
#include <pthread.h>
#include <string.h>

static struct mosquitto *mosq = NULL;
static pthread_mutex_t mqtt_mutex = PTHREAD_MUTEX_INITIALIZER;
static int connected = 0;

// 连接回调
static void on_connect(struct mosquitto *mosq, void *obj, int rc)
{
    if (rc == 0)
    {
        connected = 1;
        LOG_INFO("MQTT connected to %s:%d", g_config.mqtt_broker, g_config.mqtt_port);
    }
    else
    {
        LOG_ERROR("MQTT connection failed, rc=%d", rc);
        connected = 0;
    }
}

// 初始化 MQTT 客户端
int init_mqtt_client(void)
{
    mosquitto_lib_init();

    mosq = mosquitto_new(g_config.mqtt_client_id, true, NULL);
    if (!mosq)
    {
        LOG_ERROR("Failed to create MQTT client");
        return -1;
    }

    mosquitto_connect_callback_set(mosq, on_connect);

    // 连接到 Broker
    int rc = mosquitto_connect(mosq, g_config.mqtt_broker, g_config.mqtt_port, 60);
    if (rc != MOSQ_ERR_SUCCESS)
    {
        LOG_ERROR("MQTT connect error: %s", mosquitto_strerror(rc));
        return -2;
    }

    // 启动后台网络线程（非阻塞）
    rc = mosquitto_loop_start(mosq);
    if (rc != MOSQ_ERR_SUCCESS)
    {
        LOG_ERROR("MQTT loop start error: %s", mosquitto_strerror(rc));
        return -3;
    }

    // 等待连接成功（最多 3 秒）
    int wait = 0;
    while (!connected && wait < 30)
    {
        usleep(100000);
        wait++;
    }
    if (!connected)
    {
        LOG_WARN("MQTT not connected after 3 seconds, will retry later");
    }

    return 0;
}

// 发布温湿度（格式：temp_humi，例如 "23.45_60.12"）
int publish_temp_humi(float temp, float humi, int id)
{
    if (!mosq || !connected)
    {
        // 未连接时返回错误，但不影响主流程
        return -1;
    }

    char payload[64];
    snprintf(payload, sizeof(payload), "%.2f_%.2f", temp, humi);

    char tpoic[32];
    snprintf(tpoic, sizeof(tpoic), "node%d/sensor/SHT30", id);

    pthread_mutex_lock(&mqtt_mutex);
    int rc = mosquitto_publish(mosq, NULL, tpoic,
                               strlen(payload), payload,
                               g_config.mqtt_qos, false);
    pthread_mutex_unlock(&mqtt_mutex);

    if (rc != MOSQ_ERR_SUCCESS)
    {
        LOG_ERROR("MQTT publish failed: %s", mosquitto_strerror(rc));
        return -2;
    }
    LOG_DEBUG("MQTT published: %s -> %s", tpoic, payload);
    return 0;
}

// 清理
void cleanup_mqtt_client(void)
{
    if (mosq)
    {
        mosquitto_loop_stop(mosq, true);
        mosquitto_destroy(mosq);
        mosquitto_lib_cleanup();
        LOG_INFO("MQTT client cleaned up");
    }
}

