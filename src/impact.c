#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"

#include "impact.h"
#include "i2c.h"
#include "fix.h"
#include "payload.h"

#define ADXL_ADDR           0x53
#define ADXL_INT1_PIN       39

//ADXL345 registers
#define REG_DEVID           0x00
#define REG_THRESH_ACT      0x24
#define REG_ACT_INACT_CTL   0x27
#define REG_BW_RATE         0x2C
#define REG_POWER_CTL       0x2D
#define REG_INT_ENABLE      0x2E
#define REG_INT_MAP         0x2F
#define REG_INT_SOURCE      0x30
#define REG_DATA_FORMAT     0x31

#define ADXL_DEVID          0xE5
#define INT_ACTIVITY        0x10

//crash threshold
#define ACT_THRESH          64      //62.5 mg per count = 4.0 g
#define COOLDOWN_MS         10000

#define BUS_TIMEOUT         pdMS_TO_TICKS(20)

static SemaphoreHandle_t impact_sem;

//ISR only signals the task, all I2C work happens in the task
static void IRAM_ATTR adxl_isr(void *arg) {
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(impact_sem, &woken);
    portYIELD_FROM_ISR(woken);
}

void impact_init(void) {

    //TEMP
    // uint8_t id = 0;
    // bool ok = i2c_read_regs(ADXL_ADDR, REG_DEVID, &id, 1, BUS_TIMEOUT);
    // printf("impact: id read 1 ok %d, id 0x%02X\n", ok, id);
    // ok = i2c_read_regs(ADXL_ADDR, REG_DEVID, &id, 1, BUS_TIMEOUT);
    // printf("impact: id read 2 ok %d, id 0x%02X\n", ok, id);

    impact_sem = xSemaphoreCreateBinary();

    uint8_t id = 0;
    if(!i2c_read_regs(ADXL_ADDR, REG_DEVID, &id, 1, BUS_TIMEOUT) || id != ADXL_DEVID) {
        printf("impact: ADXL345 not found, id 0x%02X\n", id);
    }

    //setup chip
    i2c_write_reg(ADXL_ADDR, REG_POWER_CTL, 0x00, BUS_TIMEOUT); 
    i2c_write_reg(ADXL_ADDR, REG_DATA_FORMAT, 0x0B, BUS_TIMEOUT);     //full res, +-16 g, INT active high
    i2c_write_reg(ADXL_ADDR, REG_BW_RATE, 0x0C, BUS_TIMEOUT);         //400 Hz, so a short spike isn't missed
    i2c_write_reg(ADXL_ADDR, REG_THRESH_ACT, ACT_THRESH, BUS_TIMEOUT);
    i2c_write_reg(ADXL_ADDR, REG_ACT_INACT_CTL, 0x70, BUS_TIMEOUT);   //activity on x, y, z, dc coupled
    i2c_write_reg(ADXL_ADDR, REG_INT_MAP, 0x00, BUS_TIMEOUT);         //everything to INT1
    i2c_write_reg(ADXL_ADDR, REG_INT_ENABLE, INT_ACTIVITY, BUS_TIMEOUT);
    i2c_write_reg(ADXL_ADDR, REG_POWER_CTL, 0x08, BUS_TIMEOUT);

    uint8_t src;
    i2c_read_regs(ADXL_ADDR, REG_INT_SOURCE, &src, 1, BUS_TIMEOUT);   //clear anything pending

    //GPIO 39 is input only with no internal pull, the ADXL345 drives it push-pull
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << ADXL_INT1_PIN,
        .mode = GPIO_MODE_INPUT,
        .intr_type = GPIO_INTR_POSEDGE,
    };
    gpio_config(&io);
    gpio_isr_handler_add(ADXL_INT1_PIN, adxl_isr, NULL);
}

void impact_task(void *arg) {

    uint8_t src;

    //let samples settle and clear
    vTaskDelay(pdMS_TO_TICKS(100));
    i2c_read_regs(ADXL_ADDR, REG_INT_SOURCE, &src, 1, BUS_TIMEOUT);
    xSemaphoreTake(impact_sem, 0);

    while(1) {

        //blocked until the activity interrupt fires
        xSemaphoreTake(impact_sem, portMAX_DELAY);

        //reading INT_SOURCE clears the interrupt so INT1 can rise again
        i2c_read_regs(ADXL_ADDR, REG_INT_SOURCE, &src, 1, BUS_TIMEOUT);

        //check wake without the activity bit = not an impact
        if(!(src & INT_ACTIVITY)) {
            continue;
        }

        gps_fix_t fix = {0};
        fix_read(&fix, pdMS_TO_TICKS(50));

        uplink_msg_t msg;
        payload_encode(&msg, MSG_CRASH, &fix, ACT_THRESH); //peak byte means "at least 4 g"

        //TEMP: print until the uplink task written
        printf("impact: CRASH, payload:");
        for(int i = 0; i < PAYLOAD_LEN; i++) {
            printf(" %02X", msg.bytes[i]);
        }
        printf("\n");

        //ignore the rest of the same event, then clear and drop anything it triggered
        vTaskDelay(pdMS_TO_TICKS(COOLDOWN_MS));
        i2c_read_regs(ADXL_ADDR, REG_INT_SOURCE, &src, 1, BUS_TIMEOUT);
        xSemaphoreTake(impact_sem, 0);
    }
}