/* USB CDC to TCP serial forwarding for the ESP32 NAT Router.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdarg.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Returns true when at least one TCP portmap targets the USB CDC port. */
int serial_forward_has_entries(void);

/* Suppress firmware logs while the CDC port is owned by a serial client. */
void serial_forward_silence_logs(void);

/* Start the TCP listener. Call after networking and before the local CLI. */
esp_err_t serial_forward_init(void);

#ifdef __cplusplus
}
#endif
