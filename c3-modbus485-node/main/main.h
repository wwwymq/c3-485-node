#pragma once

#define MODE_PASSTHROUGH 0
#define MODE_MQTT 1

extern volatile int g_wifi_ok;
extern int g_mode;

int node_get_mode(void);
void node_set_mode(int mode);
void node_factory_reset(void);
