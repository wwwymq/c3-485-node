#pragma once

#include <stdint.h>
#include <stddef.h>
#include "driver/uart.h"

#define UART485_UART_NUM UART_NUM_1

void uart485_init(void);
/* raw send, asserts DE during transmission */
int rs485_send(const uint8_t *data, size_t len);
/* read one frame: first byte up to timeout_ms, then until rx gap (>=5ms silence) */
int rs485_read(uint8_t *buf, size_t maxlen, int timeout_ms);
uint16_t mb_crc16(const uint8_t *data, size_t len);
/* send request, collect and CRC-verify reply; returns frame length or negative */
int mb_request(const uint8_t *req, size_t reqlen, uint8_t *resp, size_t respmax, int timeout_ms);
