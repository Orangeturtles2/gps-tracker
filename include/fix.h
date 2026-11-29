#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"

typedef struct {
    int32_t latitude;        // latitude, in degrees * 1e7
    int32_t longitude;        // longitude, in degrees * 1e7
    int32_t speed;      // mm/s
    bool valid_fix;
    uint8_t sats;       //# sats
    TickType_t rx_tick; //tick related to fix
} gps_fix_t;

void fix_init(void);
bool fix_write(const gps_fix_t *fix, TickType_t timeout);
bool fix_read(gps_fix_t *out, TickType_t timeout);
