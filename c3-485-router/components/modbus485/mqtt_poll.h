#pragma once

#include <stdint.h>

typedef struct {
    const char *broker_url;   /* e.g. "mqtt://172.16.8.103:1883" */
    const char *topic_prefix; /* e.g. "modbus/node" */
    const char *username;     /* NULL or empty = anonymous */
    const char *password;
    uint8_t     slave_addr;
    uint16_t    reg_start;
    uint16_t    reg_count;
    uint32_t    poll_ms;
} mqtt_poll_cfg_t;

void mqtt_poll_start(const mqtt_poll_cfg_t *cfg);
