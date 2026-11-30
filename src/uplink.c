#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/spi_master.h"

#include "ttn.h"

#include "uplink.h"
#include "api_keys.h"

//SX1276 wiring on the LoRa32 board
#define LORA_SPI_HOST       SPI2_HOST
#define LORA_SCLK_PIN       5
#define LORA_MOSI_PIN       27
#define LORA_MISO_PIN       19
#define LORA_NSS_PIN        18
#define LORA_RST_PIN        23
#define LORA_DIO0_PIN       26
#define LORA_DIO1_PIN       33

#define LORA_PORT           1
#define LORA_SUBBAND        2  //US915 sub-band 2, the one Helium uses
#define TX_QUEUE_LEN        8
#define JOIN_RETRY_MS       30000

static QueueHandle_t tx_queue;

void uplink_init(void) {

    tx_queue = xQueueCreate(TX_QUEUE_LEN, sizeof(uplink_msg_t));

    if(tx_queue == NULL) {
        printf("uplink: failed to create queue\n");
    }

    spi_bus_config_t bus = {
        .miso_io_num = LORA_MISO_PIN,
        .mosi_io_num = LORA_MOSI_PIN,
        .sclk_io_num = LORA_SCLK_PIN,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LORA_SPI_HOST, &bus, SPI_DMA_DISABLED));

    // ttn_init();
    // ttn_configure_pins(LORA_SPI_HOST, LORA_NSS_PIN, TTN_NOT_CONNECTED, LORA_RST_PIN, LORA_DIO0_PIN, LORA_DIO1_PIN);
    // ttn_set_subband(LORA_SUBBAND);
}

//crash alerts go to the front so they skip any waiting reports
bool uplink_enqueue(const uplink_msg_t *msg, bool urgent) {

    BaseType_t ok;

    if(urgent) {
        ok = xQueueSendToFront(tx_queue, msg, 0);
    } else {
        ok = xQueueSendToBack(tx_queue, msg, 0);
    }

    if(ok != pdTRUE) {
        printf("uplink: queue full, message dropped\n");
    }

    return ok == pdTRUE;
}

void uplink_task(void *arg) {

    ttn_init();
    ttn_configure_pins(LORA_SPI_HOST, LORA_NSS_PIN, TTN_NOT_CONNECTED, LORA_RST_PIN, LORA_DIO0_PIN, LORA_DIO1_PIN);
    ttn_set_subband(LORA_SUBBAND);

    //OTAA join, blocks until it succeeds or fails
    printf("uplink: joining\n");
    while(!ttn_join_with_keys(TTN_DEV_EUI, TTN_APP_EUI, TTN_APP_KEY)) {
        printf("uplink: join failed, retrying in %d s\n", JOIN_RETRY_MS / 1000);
        vTaskDelay(pdMS_TO_TICKS(JOIN_RETRY_MS));
    }
    printf("uplink: joined\n");

    //fixed DR0 (SF10), longest range, 11 byte max payload
    ttn_set_adr_enabled(false);
    ttn_set_data_rate(TTN_DR_US915_SF10);

    uplink_msg_t msg;

    while(1) {

        //blocks until report or impact puts something in the queue
        xQueueReceive(tx_queue, &msg, portMAX_DELAY);

        printf("uplink: sending type 0x%02X%s\n", msg.bytes[0], msg.confirmed_uplink ? " (confirmed)" : "");

        ttn_response_code_t res = ttn_transmit_message(msg.bytes, PAYLOAD_LEN, LORA_PORT, msg.confirmed_uplink);

        if(res == TTN_SUCCESSFUL_TRANSMISSION || res == TTN_SUCCESSFUL_RECEIVE) {
            printf("uplink: sent\n");
        } else {
            printf("uplink: transmission failed (%d)\n", res);
        }
    }
}