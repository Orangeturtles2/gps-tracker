#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "fix.h"
#include "i2c.h"
#include "uplink.h"
#include "gps.h"
#include "impact.h"
#include "report.h"

#define PRIORITY_GPS    4

void app_main() {

    fix_init();
    gps_init();

    xTaskCreate(gps_task, "gps_task", 4096, NULL, PRIORITY_GPS, NULL);

    printf("main: started tasks\n");

}