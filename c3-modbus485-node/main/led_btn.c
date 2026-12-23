#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "main.h"
#include "led_btn.h"

/* C3 SuperMini: onboard LED GPIO8 (active low), BOOT button GPIO9 */
#define LED_GPIO GPIO_NUM_8
#define BTN_GPIO GPIO_NUM_9

static void led_task(void *arg)
{
    gpio_reset_pin(LED_GPIO);
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);
    for (;;) {
        if (!g_wifi_ok) {
            /* fast blink: no WiFi */
            gpio_set_level(LED_GPIO, 0);
            vTaskDelay(pdMS_TO_TICKS(80));
            gpio_set_level(LED_GPIO, 1);
            vTaskDelay(pdMS_TO_TICKS(120));
        } else if (g_mode == MODE_MQTT) {
            /* short blip per second: MQTT mode */
            gpio_set_level(LED_GPIO, 0);
            vTaskDelay(pdMS_TO_TICKS(80));
            gpio_set_level(LED_GPIO, 1);
            vTaskDelay(pdMS_TO_TICKS(920));
        } else {
            /* solid: passthrough mode */
            gpio_set_level(LED_GPIO, 0);
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
}

static void btn_task(void *arg)
{
    gpio_config_t gc = {
        .pin_bit_mask = 1ULL << BTN_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&gc);

    for (;;) {
        if (gpio_get_level(BTN_GPIO) == 0) {
            int t = 0;
            while (gpio_get_level(BTN_GPIO) == 0 && t < 6000) {
                vTaskDelay(pdMS_TO_TICKS(10));
                t += 10;
            }
            if (t >= 5000) {
                /* hold >=5s: factory reset (clear saved static ip + mode) */
                node_factory_reset();
                esp_restart();
            }
            /* short press: toggle mode */
            node_set_mode(g_mode == MODE_MQTT ? MODE_PASSTHROUGH : MODE_MQTT);
            esp_restart();
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void led_btn_start(void)
{
    xTaskCreate(led_task, "led", 2048, NULL, 4, NULL);
    xTaskCreate(btn_task, "btn", 3072, NULL, 4, NULL);
}
