#pragma once

#include <stdint.h>

/* raw TCP <-> RS485 bridge, one client at a time; port from NVS key "485_port" */
void passthrough_start(int port);
