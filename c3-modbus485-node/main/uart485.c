#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "uart485.h"

static const char *TAG = "uart485";

void uart485_init(void)
{
    uart_config_t uc = {
        .baud_rate = CONFIG_RS485_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_param_config(UART485_UART_NUM, &uc));
    ESP_ERROR_CHECK(uart_set_pin(UART485_UART_NUM,
                                 CONFIG_RS485_TX_GPIO, CONFIG_RS485_RX_GPIO,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_driver_install(UART485_UART_NUM, 1024, 0, 0, NULL, 0));

    gpio_config_t gc = {
        .pin_bit_mask = 1ULL << CONFIG_RS485_DE_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&gc);
    gpio_set_level(CONFIG_RS485_DE_GPIO, 0); /* default: receive */
    ESP_LOGI(TAG, "uart1 %d 8N1 tx=%d rx=%d de=%d",
             CONFIG_RS485_BAUD, CONFIG_RS485_TX_GPIO, CONFIG_RS485_RX_GPIO, CONFIG_RS485_DE_GPIO);
}

int rs485_send(const uint8_t *data, size_t len)
{
    gpio_set_level(CONFIG_RS485_DE_GPIO, 1);
    int n = uart_write_bytes(UART485_UART_NUM, data, len);
    uart_wait_tx_done(UART485_UART_NUM, pdMS_TO_TICKS(200));
    gpio_set_level(CONFIG_RS485_DE_GPIO, 0);
    return n;
}

int rs485_read(uint8_t *buf, size_t maxlen, int timeout_ms)
{
    if (maxlen == 0) {
        return 0;
    }
    int total = 0;
    /* first byte: full timeout */
    int n = uart_read_bytes(UART485_UART_NUM, buf, 1, pdMS_TO_TICKS(timeout_ms));
    if (n <= 0) {
        return 0;
    }
    total += n;
    /* continue until inter-byte gap (silence >= 10ms) marks frame end */
    while (total < (int)maxlen) {
        n = uart_read_bytes(UART485_UART_NUM, buf + total, maxlen - total, pdMS_TO_TICKS(10));
        if (n <= 0) {
            break;
        }
        total += n;
    }
    return total;
}

uint16_t mb_crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

int mb_request(const uint8_t *req, size_t reqlen, uint8_t *resp, size_t respmax, int timeout_ms)
{
    uart_flush_input(UART485_UART_NUM);
    rs485_send(req, reqlen);
    int rlen = rs485_read(resp, respmax, timeout_ms);
    if (rlen < 4) {
        return rlen > 0 ? rlen : -1;
    }
    uint16_t crc = mb_crc16(resp, rlen - 2);
    uint16_t rc = (uint16_t)(resp[rlen - 2] | (resp[rlen - 1] << 8));
    if (crc != rc) {
        return -2;
    }
    if (resp[0] != req[0]) {
        return -3;
    }
    return rlen;
}
