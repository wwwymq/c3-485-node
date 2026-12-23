idf_component_register(SRCS "main.c" "wifi_node.c" "uart485.c" "passthrough.c" "mqtt_poll.c" "led_btn.c"
                       INCLUDE_DIRS "."
                       REQUIRES nvs_flash esp_wifi esp_netif esp_event driver mqtt lwip esp_timer)
