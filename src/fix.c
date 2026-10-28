#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "fix.h"

static gps_fix_t latest;
static SemaphoreHandle_t lock;

void fix_init(void) {

    lock = xSemaphoreCreateMutex();

    if(lock == NULL) {
        printf("fix: Failed to create mutex\n");
    }
}

bool fix_write(const gps_fix_t *fix, TickType_t timeout) {

    //timed out
    if(xSemaphoreTake(lock, timeout) != pdTRUE) {
        return false;
    }

    latest = *fix;

    xSemaphoreGive(lock);
    return true;
}

bool fix_read(gps_fix_t *out, TickType_t timeout) {

    //timed out
    if(xSemaphoreTake(lock, timeout) != pdTRUE) {
        return false;
    }

    *out = latest;

    xSemaphoreGive(lock);
    return true;
}
