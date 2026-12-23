#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs.h"
#include "lwip/inet.h"
#include "sdkconfig.h"
#include "main.h"
#include "wifi_node.h"

static const char *TAG = "wifi";

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_MAX_RETRY 20

static EventGroupHandle_t s_ev = NULL;
static esp_netif_t *sta_netif = NULL;
static bool s_static_done = false;
static int s_retry = 0;

static void save_ip(uint32_t ip)
{
    nvs_handle_t h = 0;
    if (nvs_open("sta", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, "ip", ip);
        nvs_commit(h);
        nvs_close(h);
        ESP_LOGI(TAG, "ip saved to NVS");
    }
}

static bool load_ip(uint32_t *ip)
{
    nvs_handle_t h = 0;
    uint32_t v = 0;
    if (nvs_open("sta", NVS_READONLY, &h) == ESP_OK) {
        esp_err_t e = nvs_get_u32(h, "ip", &v);
        nvs_close(h);
        if (e == ESP_OK) {
            *ip = v;
            return true;
        }
    }
    return false;
}

static void apply_static(uint32_t ip_addr)
{
    esp_err_t e = esp_netif_dhcpc_stop(sta_netif);
    if (e != ESP_OK && e != ESP_ERR_ESP_NETIF_DHCP_NOT_STOPPED) {
        ESP_LOGW(TAG, "dhcpc stop: %s", esp_err_to_name(e));
    }
    esp_netif_ip_info_t info = { 0 };
    info.ip.addr = ip_addr;
    info.netmask.addr = ipaddr_addr(CONFIG_STATIC_NETMASK);
    info.gw.addr = ipaddr_addr(CONFIG_STATIC_GATEWAY);
    e = esp_netif_set_ip_info(sta_netif, &info);
    if (e == ESP_OK) {
        esp_netif_dns_info_t dns = { 0 };
        dns.ip.u_addr.ip4.addr = info.gw.addr;
        dns.ip.type = IPADDR_TYPE_V4;
        esp_netif_set_dns_info(sta_netif, ESP_NETIF_DNS_MAIN, &dns);
        esp_ip4_addr_t a = { .addr = ip_addr };
        ESP_LOGI(TAG, "static " IPSTR " mask %s gw %s", IP2STR(&a), CONFIG_STATIC_NETMASK, CONFIG_STATIC_GATEWAY);
    } else {
        ESP_LOGW(TAG, "set static ip: %s", esp_err_to_name(e));
    }
}

static void static_apply_task(void *arg)
{
    uint32_t ip = (uint32_t)(uintptr_t)arg;
    apply_static(ip);
    xEventGroupSetBits(s_ev, WIFI_CONNECTED_BIT);
    vTaskDelete(NULL);
}

static void event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        uint32_t ip = 0;
        if (load_ip(&ip)) {
            s_static_done = true;
            apply_static(ip);
        }
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *d = (wifi_event_sta_disconnected_t *)data;
        ESP_LOGW(TAG, "disconnect reason=%d", d->reason);
        g_wifi_ok = 0;
        xEventGroupClearBits(s_ev, WIFI_CONNECTED_BIT);
        if (s_retry < WIFI_MAX_RETRY) {
            esp_wifi_connect();
            s_retry++;
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *evt = (ip_event_got_ip_t *)data;
        s_retry = 0;
        ESP_LOGI(TAG, "got ip " IPSTR, IP2STR(&evt->ip_info.ip));
        if (!s_static_done) {
            /* first boot: keep DHCP-assigned ip, save as static */
            s_static_done = true;
            save_ip(evt->ip_info.ip.addr);
            xTaskCreate(static_apply_task, "sta_ip", 3072,
                        (void *)(uintptr_t)evt->ip_info.ip.addr, 5, NULL);
        } else {
            g_wifi_ok = 1;
            xEventGroupSetBits(s_ev, WIFI_CONNECTED_BIT);
        }
    }
}

void wifi_node_start(void)
{
    s_ev = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    sta_netif = esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &event_handler, NULL);

    wifi_config_t wc = { 0 };
    strlcpy((char *)wc.sta.ssid, CONFIG_WIFI_SSID, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, CONFIG_WIFI_PASSWORD, sizeof(wc.sta.password));
    wc.sta.pmf_cfg.capable = true;
    wc.sta.pmf_cfg.required = false;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());
}

int wifi_wait_connected(int timeout_ms)
{
    EventBits_t bits = xEventGroupWaitBits(s_ev, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(timeout_ms));
    return (bits & WIFI_CONNECTED_BIT) ? 0 : -1;
}
