#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_system.h"
#include "main.h"
#include "led_btn.h"
#include "wifi_node.h"
#include "uart485.h"
#include "passthrough.h"
#include "mqtt_poll.h"

static const char *TAG = "main";

volatile int g_wifi_ok = 0;
int g_mode = MODE_MQTT;

int node_get_mode(void)
{
    nvs_handle_t h = 0;
    uint8_t m = MODE_MQTT;
    if (nvs_open("node", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "mode", &m);
        nvs_close(h);
    }
    return m;
}

void node_set_mode(int mode)
{
    nvs_handle_t h = 0;
    if (nvs_open("node", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "mode", (uint8_t)mode);
        nvs_commit(h);
        nvs_close(h);
        g_mode = mode;
    }
}

void node_factory_reset(void)
{
    nvs_flash_erase();
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    g_mode = node_get_mode();
    ESP_LOGI(TAG, "mode=%d (%s)", g_mode, g_mode == MODE_MQTT ? "MQTT" : "PASSTHROUGH");

    led_btn_start();
    wifi_node_start();
    uart485_init();

    if (g_mode == MODE_PASSTHROUGH) {
        passthrough_start();
    } else {
        mqtt_poll_start();
    }
}
