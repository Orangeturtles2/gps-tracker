#pragma once

#include <stdbool.h>
#include "freertos/FreeRTOS.h"

#include "payload.h"

void uplink_init(void);
bool uplink_enqueue(const uplink_msg_t *msg, bool urgent);
void uplink_task(void *arg);