/* USB CDC <-> TCP transparent serial bridge.
 *
 * The C3/S3 USB-Serial-JTAG peripheral is shared with the local router CLI.
 * When a serial portmap exists, app_main skips the CLI and gives this module
 * exclusive ownership of CDC. Management remains available through the Web UI
 * and the network SSH console.
 */

#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <sys/time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_log.h"
#include "esp_check.h"
#include "driver/usb_serial_jtag.h"

#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "lwip/lwip_napt.h"

#include "router_config.h"
#include "portmap.h"
#include "serial_forward.h"

#define SERIAL_FORWARD_TASK_STACK 4096
#define SERIAL_FORWARD_BUFFER     512
#define SERIAL_IO_TIMEOUT_MS      100

static const char *TAG = "serial_fwd";
static int s_listen_fd = -1;
static TaskHandle_t s_task = NULL;

static int silent_vprintf(const char *fmt, va_list args)
{
    (void)fmt;
    (void)args;
    return 0;
}

void serial_forward_silence_logs(void)
{
    esp_log_set_vprintf(silent_vprintf);
}

int serial_forward_has_entries(void)
{
    for (int i = 0; i < IP_PORTMAP_MAX; i++) {
        if (portmap_tab[i].valid && portmap_is_serial(&portmap_tab[i]) &&
            portmap_tab[i].proto == PROTO_TCP) {
            return 1;
        }
    }
    return 0;
}

static int send_all(int fd, const uint8_t *data, size_t len)
{
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, data + sent, len - sent, 0);
        if (n > 0) {
            sent += (size_t)n;
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            fd_set write_fds;
            FD_ZERO(&write_fds);
            FD_SET(fd, &write_fds);
            struct timeval timeout = { .tv_sec = 5, .tv_usec = 0 };
            if (select(fd + 1, NULL, &write_fds, NULL, &timeout) > 0) {
                continue;
            }
        }
        return -1;
    }
    return 0;
}

static void handle_client(int fd)
{
    uint8_t tcp_buf[SERIAL_FORWARD_BUFFER];
    uint8_t serial_buf[SERIAL_FORWARD_BUFFER];
    struct timeval timeout = {
        .tv_sec = 0,
        .tv_usec = SERIAL_IO_TIMEOUT_MS * 1000,
    };
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    /* Poll both directions every millisecond. Blocking recv() here would
     * throttle the USB-to-TCP direction to one buffer per timeout. */
    while (1) {
        ssize_t received = recv(fd, tcp_buf, sizeof(tcp_buf), MSG_DONTWAIT);
        if (received > 0) {
            if (usb_serial_jtag_write_bytes(tcp_buf, (size_t)received,
                                            pdMS_TO_TICKS(SERIAL_IO_TIMEOUT_MS)) < 0) {
                break;
            }
        } else if (received == 0) {
            break;
        } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
            break;
        }

        int serial_received = usb_serial_jtag_read_bytes(
            serial_buf, sizeof(serial_buf), pdMS_TO_TICKS(1));
        if (serial_received > 0) {
            if (send_all(fd, serial_buf, (size_t)serial_received) != 0) {
                break;
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
}

static void serial_forward_task(void *arg)
{
    (void)arg;

    usb_serial_jtag_driver_config_t usb_cfg = {
        .tx_buffer_size = 1024,
        .rx_buffer_size = 1024,
    };
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb_cfg));

    int port = -1;
    for (int i = 0; i < IP_PORTMAP_MAX; i++) {
        if (portmap_tab[i].valid && portmap_is_serial(&portmap_tab[i]) &&
            portmap_tab[i].proto == PROTO_TCP) {
            port = portmap_tab[i].mport;
            break;
        }
    }

    s_listen_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s_listen_fd < 0) {
        ESP_LOGE(TAG, "socket failed: %s", strerror(errno));
        vTaskDelete(NULL);
        return;
    }

    int reuse = 1;
    setsockopt(s_listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons((uint16_t)port),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };
    if (bind(s_listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        listen(s_listen_fd, 2) < 0) {
        ESP_LOGE(TAG, "listen on port %d failed: %s", port, strerror(errno));
        close(s_listen_fd);
        s_listen_fd = -1;
        vTaskDelete(NULL);
        return;
    }

    serial_forward_silence_logs();

    while (1) {
        int client = accept(s_listen_fd, NULL, NULL);
        if (client < 0) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        handle_client(client);
        close(client);
    }
}

esp_err_t serial_forward_init(void)
{
    if (!serial_forward_has_entries()) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_task != NULL) {
        return ESP_OK;
    }
    serial_forward_silence_logs();
    BaseType_t ok = xTaskCreate(serial_forward_task, "serial_fwd",
                                SERIAL_FORWARD_TASK_STACK, NULL, 5, &s_task);
    return ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
