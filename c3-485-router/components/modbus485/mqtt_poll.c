#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_mac.h"
#include "mqtt_client.h"
#include "modbus485.h"
#include "uart485.h"
#include "mqtt_poll.h"

static const char *TAG = "mqtt485";

static esp_mqtt_client_handle_t s_cli = NULL;
static char t_data[80], t_cmd[80], t_status[80];
static volatile bool s_up = false;
static mqtt_poll_cfg_t s_cfg;

static void handle_cmd(const char *msg, int len)
{
    char buf[64];
    int n = len < 63 ? len : 63;
    memcpy(buf, msg, n);
    buf[n] = '\0';

    if (strcmp(buf, "mode=0") == 0) {
        modbus485_set_mode(MB485_MODE_PASSTHROUGH);
        esp_restart();
    } else if (strcmp(buf, "mode=1") == 0) {
        modbus485_set_mode(MB485_MODE_MQTT);
        esp_restart();
    } else if (buf[0] == 'w' && buf[1] == ' ') {
        int reg, val;
        if (sscanf(buf + 2, "%d %d", &reg, &val) == 2) {
            uint8_t req[8], resp[64];
            req[0] = s_cfg.slave_addr;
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
    mb485_sta_wait_ip(120000);
    esp_mqtt_client_start(s_cli);

    uint8_t req[8], resp[128];
    unsigned long seq = 0;
    for (;;) {
        if (s_up) {
#if 1 /* TEMP: raw uart debug - no modbus protocol */
            char msg[48];
            snprintf(msg, sizeof(msg), "PING%lu\r\n", seq++);
            int sn = rs485_send((uint8_t *)msg, strlen(msg));
            uint8_t rb[160];
            int rn = rs485_read(rb, sizeof(rb), 600);
            char json[560];
            int off = snprintf(json, sizeof(json),
                               "{\"txlen\":%d,\"tx\":\"%s\",\"rxlen\":%d,\"rx\":\"",
                               sn, msg, rn);
            for (int i = 0; i < rn && off < (int)sizeof(json) - 6; i++) {
                off += snprintf(json + off, sizeof(json) - off, "%02x", rb[i]);
            }
            off += snprintf(json + off, sizeof(json) - off, "\"}");
            esp_mqtt_client_publish(s_cli, t_status, json, 0, 1, 0);
#else
            req[0] = s_cfg.slave_addr;
            req[1] = 3; /* read holding registers */
            req[2] = (s_cfg.reg_start >> 8) & 0xff;
            req[3] = s_cfg.reg_start & 0xff;
            req[4] = (s_cfg.reg_count >> 8) & 0xff;
            req[5] = s_cfg.reg_count & 0xff;
            uint16_t crc = mb_crc16(req, 6);
            req[6] = crc & 0xff;
            req[7] = crc >> 8;

            int rlen = mb_request(req, 8, resp, sizeof(resp), 600);
            if (rlen > 5 && resp[1] == 3) {
                int n = resp[2] / 2;
                char json[640];
                int off = snprintf(json, sizeof(json),
                                   "{\"slave\":%d,\"start\":%d,\"cnt\":%d,\"reg\":[",
                                   s_cfg.slave_addr, s_cfg.reg_start, n);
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
#endif /* TEMP raw uart debug */
        }
        vTaskDelay(pdMS_TO_TICKS(s_cfg.poll_ms));
    }
}

void mqtt_poll_start(const mqtt_poll_cfg_t *cfg)
{
    s_cfg = *cfg;

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char id[13];
    snprintf(id, sizeof(id), "%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    snprintf(t_data, sizeof(t_data), "%s/%s/data", cfg->topic_prefix, id);
    snprintf(t_cmd, sizeof(t_cmd), "%s/%s/cmd", cfg->topic_prefix, id);
    snprintf(t_status, sizeof(t_status), "%s/%s/status", cfg->topic_prefix, id);
    ESP_LOGI(TAG, "pub=%s cmd=%s status=%s broker=%s", t_data, t_cmd, t_status, cfg->broker_url);

    const esp_mqtt_client_config_t mcfg = {
        .broker.address.uri = cfg->broker_url,
        .credentials = {
            .username = (cfg->username && cfg->username[0]) ? cfg->username : NULL,
            .authentication = {
                .password = (cfg->password && cfg->password[0]) ? cfg->password : NULL,
            },
        },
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
    s_cli = esp_mqtt_client_init(&mcfg);
    esp_mqtt_client_register_event(s_cli, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    xTaskCreate(poll_task, "mb_poll", 4096, NULL, 5, NULL);
}
