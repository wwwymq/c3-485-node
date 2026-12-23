#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"
#include "uart485.h"
#include "wifi_node.h"
#include "passthrough.h"

static const char *TAG = "pass";

/* one TCP client at a time; new connection accepted after the old one closes */
static void client_loop(int client)
{
    uint8_t buf[512];
    for (;;) {
        /* 485 -> TCP: forward whatever arrived in the last few ms */
        int n = uart_read_bytes(UART485_UART_NUM, buf, sizeof(buf), pdMS_TO_TICKS(3));
        if (n > 0) {
            if (send(client, buf, n, 0) < 0) {
                break;
            }
        }
        /* TCP -> 485 */
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(client, &rfds);
        struct timeval tv = { .tv_sec = 0, .tv_usec = 20000 };
        int r = select(client + 1, &rfds, NULL, NULL, &tv);
        if (r > 0) {
            int m = recv(client, buf, sizeof(buf), 0);
            if (m <= 0) {
                break;
            }
            rs485_send(buf, m);
        } else if (r < 0) {
            break;
        }
    }
}

static void tcp_task(void *arg)
{
    while (wifi_wait_connected(5000) != 0) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        ESP_LOGE(TAG, "socket failed");
        vTaskDelete(NULL);
        return;
    }
    int yes = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr = { 0 };
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(CONFIG_TCP_PORT);
    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        listen(listen_fd, 1) < 0) {
        ESP_LOGE(TAG, "bind/listen failed");
        close(listen_fd);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "raw 485 bridge listening on port %d", CONFIG_TCP_PORT);

    for (;;) {
        struct sockaddr_in cli;
        socklen_t clen = sizeof(cli);
        int client = accept(listen_fd, (struct sockaddr *)&cli, &clen);
        if (client < 0) {
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }
        ESP_LOGI(TAG, "client connected");
        client_loop(client);
        close(client);
        ESP_LOGI(TAG, "client disconnected");
    }
}

void passthrough_start(void)
{
    xTaskCreate(tcp_task, "tcp_pass", 4096, NULL, 5, NULL);
}
