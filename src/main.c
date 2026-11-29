#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#include "fix.h"
#include "i2c.h"
#include "uplink.h"
#include "gps.h"
#include "impact.h"
#include "report.h"

#define PRIORITY_IMPACT 5
#define PRIORITY_GPS    4

void app_main() {

    //shared GPIO ISR service, the ADXL345 and radio
    gpio_install_isr_service(ESP_INTR_FLAG_IRAM);

    fix_init();
    i2c_bus_init();
    impact_init();
    gps_init();

    //TEMP: I2C scan
    // for(uint8_t addr = 1; addr < 127; addr++) {
    //     uint8_t b;
    //     if(i2c_read_regs(addr, 0x00, &b, 1, pdMS_TO_TICKS(20))) {
    //         printf("i2c scan: found 0x%02X, reg 0x00 = 0x%02X\n", addr, b);
    //     }
    // }

    xTaskCreate(impact_task, "impact_task", 4096, NULL, PRIORITY_IMPACT, NULL);
    xTaskCreate(gps_task, "gps_task", 4096, NULL, PRIORITY_GPS, NULL);

    printf("main: started tasks\n");

}