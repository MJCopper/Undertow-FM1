/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* Single pending command, consumed at the audio block boundary. Values are
 * also part of the existing editor protocol. A later request supersedes it. */
typedef enum {
    TRANSPORT_IDLE, TRANSPORT_START, TRANSPORT_STOP, TRANSPORT_RESTART
} transport_command_t;
static volatile uint8_t transport_req;
static inline void transport_request(transport_command_t command)
{
    transport_req = (uint8_t)command;
}
static inline uint8_t transport_pending(void) { return transport_req; }
