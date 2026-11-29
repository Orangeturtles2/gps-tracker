#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "freertos/FreeRTOS.h"

void i2c_bus_init(void);
bool i2c_write_reg(uint8_t addr, uint8_t reg, uint8_t val, TickType_t timeout);
bool i2c_read_regs(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len, TickType_t timeout);

#include "freertos/FreeRTOS.h"