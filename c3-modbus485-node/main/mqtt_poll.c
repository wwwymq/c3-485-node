#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_mac.h"
#include "mqtt_client.h"
#include "sdkconfig.h"
#include "main.h"
#include "wifi_node.h"
#include "uart485.h"
#include "mqtt_poll.h"

static const char *TAG = "mqtt";

static esp_mqtt_client_handle_t s_cli = NULL;
static char t_data[80], t_cmd[80], t_status[80];
static volatile bool s_up = false;

static void handle_cmd(const char *msg, int len)
{
    char buf[64];
    int n = len < 63 ? len : 63;
    memcpy(buf, msg, n);
    buf[n] = '\0';

    if (strcmp(buf, "mode=0") == 0) {
        node_set_mode(MODE_PASSTHROUGH);
        esp_restart();
    } else if (strcmp(buf, "mode=1") == 0) {
        node_set_mode(MODE_MQTT);
        esp_restart();
    } else if (strcmp(buf, "reset") == 0) {
        node_factory_reset();
        esp_restart();
    } else if (buf[0] == 'w' && buf[1] == ' ') {
        int reg, val;
        if (sscanf(buf + 2, "%d %d", &reg, &val) == 2) {
            uint8_t req[8], resp[64];
            req[0] = CONFIG_MB_SLAVE_ADDR;
            req[1] = 6; /* write single register */
            req[2] = (reg >> 8) & 0xff;
            req[3] = reg & 0xff;
            req[4] = (val >> 8) & 0xff;
            req[5] = val & 0xff;
            uint16_t crc = mb_crc16(req, 6);
            req[6] = crc & 0xff;
            req[7] = crc >> 8;
            int r = mb_request(req, 8, resp, sizeof(resp), 500);
            ESP_LOGI(TAG, "write reg %d = %d: %d", reg, val, r);
        }
    }
}

static void mqtt_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t e = data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        s_up = true;
        esp_mqtt_client_publish(s_cli, t_status, "{\"online\":true}", 0, 1, 1);
        esp_mqtt_client_subscribe(s_cli, t_cmd, 1);
        ESP_LOGI(TAG, "connected, cmd topic: %s", t_cmd);
        break;
    case MQTT_EVENT_DISCONNECTED:
        s_up = false;
        break;
    case MQTT_EVENT_DATA:
        if (e->topic_len == strlen(t_cmd) && strncmp(e->topic, t_cmd, e->topic_len) == 0) {
            handle_cmd(e->data, e->data_len);
        }
        break;
    default:
        break;
    }
}

static void poll_task(void *arg)
{
    wifi_wait_connected(60000);
    esp_mqtt_client_start(s_cli);

    uint8_t req[8], resp[128];
    for (;;) {
        if (s_up && g_wifi_ok) {
            req[0] = CONFIG_MB_SLAVE_ADDR;
            req[1] = 3; /* read holding registers */
            req[2] = (CONFIG_MB_REG_START >> 8) & 0xff;
            req[3] = CONFIG_MB_REG_START & 0xff;
            req[4] = (CONFIG_MB_REG_COUNT >> 8) & 0xff;
            req[5] = CONFIG_MB_REG_COUNT & 0xff;
            uint16_t crc = mb_crc16(req, 6);
            req[6] = crc & 0xff;
            req[7] = crc >> 8;

            int rlen = mb_request(req, 8, resp, sizeof(resp), 600);
            if (rlen > 5 && resp[1] == 3) {
                int n = resp[2] / 2;
                char json[640];
                int off = snprintf(json, sizeof(json),
                                   "{\"slave\":%d,\"start\":%d,\"cnt\":%d,\"reg\":[",
                                   CONFIG_MB_SLAVE_ADDR, CONFIG_MB_REG_START, n);
                for (int i = 0; i < n && off < (int)sizeof(json) - 12; i++) {
                    uint16_t v = ((uint16_t)resp[3 + i * 2] << 8) | resp[4 + i * 2];
                    off += snprintf(json + off, sizeof(json) - off, "%s%u", i ? "," : "", v);
                }
                off += snprintf(json + off, sizeof(json) - off, "]}");
                esp_mqtt_client_publish(s_cli, t_data, json, 0, 1, 0);
            } else {
                esp_mqtt_client_publish(s_cli, t_status,
                                        "{\"online\":true,\"err\":\"rtu timeout\"}", 0, 1, 0);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(CONFIG_MB_POLL_MS));
    }
}

void mqtt_poll_start(void)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char id[13];
    snprintf(id, sizeof(id), "%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    snprintf(t_data, sizeof(t_data), "%s/%s/data", CONFIG_MQTT_TOPIC_PREFIX, id);
    snprintf(t_cmd, sizeof(t_cmd), "%s/%s/cmd", CONFIG_MQTT_TOPIC_PREFIX, id);
    snprintf(t_status, sizeof(t_status), "%s/%s/status", CONFIG_MQTT_TOPIC_PREFIX, id);
    ESP_LOGI(TAG, "pub=%s cmd=%s status=%s", t_data, t_cmd, t_status);

    const esp_mqtt_client_config_t cfg = {
        .broker.address.uri = CONFIG_MQTT_BROKER_URL,
        .session = {
            .last_will = {
                .topic = t_status,
                .msg = "{\"online\":false}",
                .msg_len = sizeof("{\"online\":false}") - 1,
                .qos = 1,
                .retain = 1,
            },
        },
    };
    s_cli = esp_mqtt_client_init(&cfg);
    esp_mqtt_client_register_event(s_cli, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    xTaskCreate(poll_task, "mb_poll", 4096, NULL, 5, NULL);
}
