idf_component_register(SRCS "modbus485.c" "uart485.c" "passthrough.c" "mqtt_poll.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES driver esp_wifi esp_netif nvs_flash mqtt log esp_event)
