#include "i2c.h"

#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "driver/i2c.h"
#include "freertos/task.h"

#define I2C_PORT                I2C_NUM_0
#define I2C_SDA_PIN             21
#define I2C_SCL_PIN             22
#define I2C_FREQ                400000 // Hz
#define I2C_TRANSFER_TIMEOUT    pdMS_TO_TICKS(20)
#define I2C_RETRIES             3

static SemaphoreHandle_t bus_lock;

void i2c_bus_init(void) {

    i2c_config_t cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_SDA_PIN,
        .scl_io_num = I2C_SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ
    };

    esp_err_t error = i2c_param_config(I2C_PORT, &cfg);
    if(error != ESP_OK) {
        printf("i2c: i2c_param_config failed, err: %s\n", esp_err_to_name(error));
    }

    error = i2c_driver_install(I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
    if(error != ESP_OK) {
        printf("i2c: i2c_driver_install failed, err: %s\n", esp_err_to_name(error));
    }

    bus_lock = xSemaphoreCreateMutex();

    if(bus_lock == NULL) {
        printf("i2c: unable to create bus mutex\n");
    }

}

bool i2c_write_reg(uint8_t addr, uint8_t reg, uint8_t val, TickType_t timeout) {

    uint8_t frame[2] = {reg, val};

    if(xSemaphoreTake(bus_lock, timeout) != pdTRUE) {
        return false;
    }

    esp_err_t error = ESP_FAIL;
    for(int i = 0; i < I2C_RETRIES && error != ESP_OK; i++) {
        if(i > 0) {
            vTaskDelay(1);
        }
        error = i2c_master_write_to_device(I2C_PORT, addr, frame, sizeof(frame), I2C_TRANSFER_TIMEOUT);
    }

    xSemaphoreGive(bus_lock);
    return error == ESP_OK;

}

bool i2c_read_regs(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len, TickType_t timeout) {

    if(xSemaphoreTake(bus_lock, timeout) != pdTRUE) {
        return false;
    }

    esp_err_t error = ESP_FAIL;
    for(int i = 0; i < I2C_RETRIES && error != ESP_OK; i++) {
        if(i > 0) {
            vTaskDelay(1);
        }
        error = i2c_master_write_read_device(I2C_PORT, addr, &reg, 1, buf, len, I2C_TRANSFER_TIMEOUT);
    }

    xSemaphoreGive(bus_lock);
    return error == ESP_OK;

}