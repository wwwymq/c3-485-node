#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "modbus485.h"
#include "uart485.h"
#include "passthrough.h"
#include "mqtt_poll.h"

static const char *TAG = "modbus485";

#define NS "esp32_nat"

static mb485_mode_t s_mode = MB485_MODE_MQTT;

mb485_mode_t modbus485_get_mode(void)
{
    return s_mode;
}

void modbus485_set_mode(mb485_mode_t mode)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "485_mode", (uint8_t)mode);
        nvs_commit(h);
        nvs_close(h);
    }
    s_mode = mode;
}

static int nvs_get_int_def(const char *key, int def)
{
    int32_t v = def;
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_i32(h, key, &v);
        nvs_close(h);
    }
    return (int)v;
}

static void nvs_get_str_def(const char *key, char *out, size_t outlen, const char *def)
{
    nvs_handle_t h;
    size_t len = outlen;
    if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_str(h, key, out, &len) != ESP_OK) {
            strlcpy(out, def, outlen);
        }
        nvs_close(h);
    } else {
        strlcpy(out, def, outlen);
    }
}

bool mb485_sta_wait_ip(int timeout_ms)
{
    int waited = 0;
    while (waited < timeout_ms) {
        esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if (sta) {
            esp_netif_ip_info_t info;
            if (esp_netif_get_ip_info(sta, &info) == ESP_OK && info.ip.addr != 0) {
                return true;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(200));
        waited += 200;
    }
    return false;
}

/* LED task: solid = passthrough, short blink every second = mqtt */
static void led_task(void *arg)
{
    gpio_config_t gc = {
        .pin_bit_mask = 1ULL << MB485_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&gc);
    for (;;) {
        if (s_mode == MB485_MODE_PASSTHROUGH) {
            gpio_set_level(MB485_LED_GPIO, 0); /* active low: on */
            vTaskDelay(pdMS_TO_TICKS(1000));
        } else {
            gpio_set_level(MB485_LED_GPIO, 0);
            vTaskDelay(pdMS_TO_TICKS(80));
            gpio_set_level(MB485_LED_GPIO, 1);
            vTaskDelay(pdMS_TO_TICKS(920));
        }
    }
}

/* BOOT button: short press toggles mode and restarts */
static void btn_task(void *arg)
{
    gpio_config_t gc = {
        .pin_bit_mask = 1ULL << MB485_BTN_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&gc);

    int stable_high = 1;
    for (;;) {
        int lvl = gpio_get_level(MB485_BTN_GPIO);
        if (stable_high && lvl == 0) {
            stable_high = 0;
            vTaskDelay(pdMS_TO_TICKS(50));
            if (gpio_get_level(MB485_BTN_GPIO) == 0) {
                /* pressed: wait for release (debounced) */
                while (gpio_get_level(MB485_BTN_GPIO) == 0) {
                    vTaskDelay(pdMS_TO_TICKS(20));
                }
                mb485_mode_t next = (s_mode == MB485_MODE_MQTT)
                                    ? MB485_MODE_PASSTHROUGH : MB485_MODE_MQTT;
                modbus485_set_mode(next);
                ESP_LOGW(TAG, "button: switch mode -> %d, restarting", (int)next);
                vTaskDelay(pdMS_TO_TICKS(300));
                esp_restart();
            } else {
                stable_high = 1;
            }
        } else if (!stable_high && lvl == 1) {
            stable_high = 1;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void modbus485_start(void)
{
    s_mode = (mb485_mode_t)nvs_get_int_def("485_mode", MB485_MODE_MQTT);
    uart485_init();

    xTaskCreate(btn_task, "mb_btn", 3072, NULL, 4, NULL);
    xTaskCreate(led_task, "mb_led", 3072, NULL, 3, NULL);

    if (s_mode == MB485_MODE_PASSTHROUGH) {
        int port = nvs_get_int_def("485_port", 502);
        ESP_LOGW(TAG, "mode=0 passthrough, tcp port %d", port);
        passthrough_start(port);
    } else {
        static char url[96], prefix[64], user[48], pass[48];
        nvs_get_str_def("mqtt_url", url, sizeof(url), "mqtt://172.16.8.103:1883");
        nvs_get_str_def("mqtt_prefix", prefix, sizeof(prefix), "modbus/node");
        nvs_get_str_def("mqtt_user", user, sizeof(user), "modbus");
        nvs_get_str_def("mqtt_pass", pass, sizeof(pass), "Mb485Node2026");
        mqtt_poll_cfg_t cfg = {
            .broker_url = url,
            .topic_prefix = prefix,
            .username = user,
            .password = pass,
            .slave_addr = (uint8_t)nvs_get_int_def("mb_slave", 1),
            .reg_start = (uint16_t)nvs_get_int_def("mb_start", 0),
            .reg_count = (uint16_t)nvs_get_int_def("mb_count", 8),
            .poll_ms = (uint32_t)nvs_get_int_def("mb_poll_ms", 1000),
        };
        ESP_LOGW(TAG, "mode=1 mqtt, broker=%s slave=%d start=%d cnt=%d every=%dms",
                 cfg.broker_url, cfg.slave_addr, cfg.reg_start, cfg.reg_count, (int)cfg.poll_ms);
        mqtt_poll_start(&cfg);
    }
}
