#pragma once

/* RS485 pin map for ESP32-C3 SuperMini + MAX485 */
#define MB485_UART_NUM   UART_NUM_1
#define MB485_TX_GPIO    5
#define MB485_RX_GPIO    6
#define MB485_DE_GPIO    4  /* manual DE/RE module: DE+RE tied -> GPIO4; auto module: leave unconnected */
#define MB485_BAUD       9600

/* BOOT button (short press toggles mode) and onboard LED (active low) */
#define MB485_BTN_GPIO   9
#define MB485_LED_GPIO   8

typedef enum {
    MB485_MODE_PASSTHROUGH = 0,
    MB485_MODE_MQTT        = 1,
} mb485_mode_t;

/* call once after wifi_init() in app_main */
void modbus485_start(void);

/* read/set mode (persisted in NVS "esp32_nat" namespace, key "485_mode") */
mb485_mode_t modbus485_get_mode(void);
void modbus485_set_mode(mb485_mode_t mode); /* writes NVS only; caller restarts */

/* wait until the STA netif has an IPv4 address; returns true on success */
bool mb485_sta_wait_ip(int timeout_ms);
