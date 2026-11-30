#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "report.h"
#include "fix.h"
#include "payload.h"
#include "uplink.h"

void report_task(void *arg) {

    TickType_t last_wake = xTaskGetTickCount();

    while(1) {

        //fixed period from the last wake, not from when the work finished
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(REPORT_PERIOD_S * 1000));

        gps_fix_t fix = {0};

        if(!fix_read(&fix, pdMS_TO_TICKS(100))) {
            printf("report: fix_read timed out, skipping\n");
            continue;
        }

        uplink_msg_t msg;
        payload_encode(&msg, MSG_REPORT, &fix, 0);
        uplink_enqueue(&msg, false);

        printf("report: queued, fix %d\n", fix.valid_fix);
    }
}