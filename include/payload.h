#pragma once

#include "freertos/FreeRTOS.h"

#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"

#include "fix.h"

// payload layout: 11 bytes long
// type     | lat       | long      | speed     | peak accel
// 1 byte   | 4 bytes   | 4 bytes   | 1 byte    | 1 byte

#define PAYLOAD_LEN         11

#define MSG_REPORT          0x01
#define MSG_CRASH           0x02
#define MSG_FLAG_NO_FIX     0x80

typedef struct {
    uint8_t bytes[PAYLOAD_LEN];
    bool confirmed_uplink;
} uplink_msg_t;

void payload_encode(uplink_msg_t *out, uint8_t type, const gps_fix_t *fix, uint8_t peak);