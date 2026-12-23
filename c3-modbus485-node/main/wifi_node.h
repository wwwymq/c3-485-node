#pragma once

void wifi_node_start(void);
/* 0 = connected, -1 = timeout */
int wifi_wait_connected(int timeout_ms);
