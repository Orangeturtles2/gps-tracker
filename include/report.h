#pragma once

#include "freertos/FreeRTOS.h"

//300 s on the bench, 60 s for field tests
#define REPORT_PERIOD_S     60

void report_task(void *arg);