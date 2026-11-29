#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"

#include "gps.h"
#include "fix.h"

//UART wiring
#define GPS_UART            UART_NUM_2
#define GPS_TX_PIN          4
#define GPS_RX_PIN          34
#define GPS_BAUD_RATE       115200
#define GPS_RX_BUFFER       2048

// UBX frame layout:
// 0xB5         | 0x62          | class             | id                | length            | payload           | CK_A   | CK_B
// 1 byte       | 1 byte        | 1 byte            | 1 byte            | 2 bytes           | 92 bytes          | 1 byte | 1 byte
// UBX_SYNC1    | UBX_SYNC2     | UBX_CLASS_NAV     | UBX_ID_NAV_PVT    | UBX_NAV_PVT_LEN   | UBX_MAX_PAYLOAD   | #      | #
// the # are computed

//UBX protocol required values
#define UBX_SYNC1           0xB5 //fixed protocol value to lock onto for u-blox
#define UBX_SYNC2           0x62 //fixed protocol value to lock onto for u-blox

#define UBX_MAX_PAYLOAD     92 //from nav-pvt's 92 byte payload

#define UBX_CLASS_NAV       0x01 //UBX protocol for nav. results
#define UBX_ID_NAV_PVT      0x07 //UBX protocol for nax-pvt
#define UBX_NAV_PVT_LEN     92 //from nav-pvt's 92 byte payload
#define UBX_CLASS_ACK       0x05 //UBX protocol for reply for every CFG message
#define UBX_ID_ACK_ACK      0x01 //UBX id for config accepted
#define UBX_ID_ACK_NAK      0x00 //UBX id for config rejected

#define UBX_CLASS_CFG       0x06 //UBX class for config. messages
#define UBX_ID_CFG_VALSET   0x8A //UBX id for CFG-VALSET

//NAV-PVT payload offsets
#define PVT_FIX_TYPE        20
#define PVT_FLAGS           21
#define PVT_NUM_SV          23
#define PVT_LONG            24
#define PVT_LAT             28
#define PVT_GSPEED          60

//config keys
#define KEY_RATE_MEASURE        0x30210001
#define KEY_MSGOUT_PVT_UART1    0x20910007
#define KEY_UART1_OUT_NMEA      0x10740002
#define VALSET_LAYER_RAM        0x01

typedef enum {
    WAIT_SYNC1,
    WAIT_SYNC2,
    READ_CLASS,
    READ_ID,
    READ_LEN1,
    READ_LEN2,
    READ_PAYLOAD,
    READ_CK_A,
    READ_CK_B
} ubx_state_t;

static ubx_state_t state = WAIT_SYNC1;
static uint8_t msg_class;
static uint8_t msg_id;
static uint16_t msg_len;
static uint16_t msg_pos;
static uint8_t payload[UBX_MAX_PAYLOAD];
static uint8_t ck_a;
static uint8_t ck_b;


static void ck_add(uint8_t b) {
    ck_a += b;
    ck_b += ck_a;
}

static int32_t get_i32(const uint8_t *p) {
    uint32_t a = (uint32_t)p[0];
    uint32_t b = (uint32_t)p[1] << 8;
    uint32_t c = (uint32_t)p[2] << 16;
    uint32_t d = (uint32_t)p[3] << 24;
    
    return (int32_t)(a | b | c | d);
}

static void handle_frame(void) {
    if(
        msg_class == UBX_CLASS_ACK
        && msg_len >= 2
        && payload[0] == UBX_CLASS_CFG
    ) {
        if(msg_id == UBX_ID_ACK_ACK) {
            printf("gps: config accepted\n");
        } else {
            printf("gps: config rejected\n");
        }
    }

    if(
        msg_class != UBX_CLASS_NAV
        || msg_id != UBX_ID_NAV_PVT
        || msg_len != UBX_NAV_PVT_LEN
    ) { return; }

    gps_fix_t fix;
    uint8_t fix_type = payload[PVT_FIX_TYPE];
    bool fix_ok = payload[PVT_FLAGS] & 0x01;

    fix.latitude = get_i32(&payload[PVT_LAT]);
    fix.longitude = get_i32(&payload[PVT_LONG]);
    fix.speed = get_i32(&payload[PVT_GSPEED]);
    fix.sats = payload[PVT_NUM_SV];
    fix.valid_fix = fix_ok && (fix_type == 3 || fix_type == 4);
    fix.rx_tick = xTaskGetTickCount();

    if(!fix_write(&fix, pdMS_TO_TICKS(50))) {
        printf("gps: fix_write timeout\n");
    }

    printf("gps:\n");
    printf("| fix: %d\n", fix.valid_fix);
    printf("| type: %d\n", fix_type);
    printf("| sats: %d\n", fix.sats);
    printf("| lat: %ld\n", (long)fix.latitude);
    printf("| long: %ld\n", (long)fix.longitude);
    printf("| speed: %ld\n", (long)fix.speed);
}
    
static void parse_byte(uint8_t b) {
    switch(state) {
        case WAIT_SYNC1:
            if(b == UBX_SYNC1) {
                state = WAIT_SYNC2;
            }
            break;

        case WAIT_SYNC2:
            if(b == UBX_SYNC2) {
                ck_a = 0;
                ck_b = 0;
                state = READ_CLASS;
            } else if(b != UBX_SYNC1) {
                state = WAIT_SYNC1;
            }
            break;

        case READ_CLASS:
            msg_class = b;
            ck_add(b);
            state = READ_ID;
            break;
        
        case READ_ID:
            msg_id = b;
            ck_add(b);
            state = READ_LEN1;
            break;

        case READ_LEN1:
            msg_len = b;
            ck_add(b);
            state = READ_LEN2;
            break;
        
        case READ_LEN2:
            msg_len |= (uint16_t)b << 8;
            ck_add(b);
            msg_pos = 0;

            if(msg_len > UBX_MAX_PAYLOAD) {
                state = WAIT_SYNC1;
            } else {
                if (msg_len == 0) {
                    state = READ_CK_A;
                } else {
                    state = READ_PAYLOAD;
                }
            }
            break;
        
        case READ_PAYLOAD:
            payload[msg_pos++] = b;
            ck_add(b);

            if(msg_pos == msg_len) {
                state = READ_CK_A;
            }
            break;

        case READ_CK_A:
            if(b == ck_a) {
                state = READ_CK_B;
            } else {
                state = WAIT_SYNC1;
            }
            break;

        case READ_CK_B:
            if(b == ck_b) {
                handle_frame();
            }
            state = WAIT_SYNC1;
            break;
    }
}

static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = v & 0xFF;
    p[1] = (v >> 8) & 0xFF;
    p[2] = (v >> 16) & 0xFF;
    p[3] = (v >> 24) & 0xFF;
}

static void send_ubx(uint8_t cls, uint8_t id, const uint8_t *body, uint16_t len) {
    uint8_t frame[8 + 32];
    
    if(len > 32) {
        return;
    }

    frame[0] = UBX_SYNC1;
    frame[1] = UBX_SYNC2;
    frame[2] = cls;
    frame[3] = id;
    frame[4] = len & 0xFF;
    frame[5] = len >> 8;
    memcpy(&frame[6], body, len);

    uint8_t a = 0, b = 0;
    for(int i = 2; i < 6 + len; i++) {
        a += frame[i];
        b += a;
    }
    frame[6 + len] = a;
    frame[7 + len] = b;

    uart_write_bytes(GPS_UART, frame, 8 + len);
}

static void configure_module(void) {
    uint8_t body[20];
    int n = 0;

    body[n++] = 0x0;
    body[n++] = VALSET_LAYER_RAM;
    body[n++] = 0x0;
    body[n++] = 0x0;
    
    put_u32(&body[n], KEY_RATE_MEASURE);
    n += 4;
    body[n++] = 1000 & 0xFF;
    body[n++] = 1000 >> 8;

    put_u32(&body[n], KEY_MSGOUT_PVT_UART1);
    n += 4;
    body[n++] = 1;

    put_u32(&body[n], KEY_UART1_OUT_NMEA);
    n += 4;
    body[n++] = 0;

    send_ubx(UBX_CLASS_CFG, UBX_ID_CFG_VALSET, body, n);

}

void gps_init(void) {
    uart_config_t cfg = {
        .baud_rate = GPS_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t error = uart_driver_install(GPS_UART, GPS_RX_BUFFER, 0, 0, NULL, 0);
    if(error != ESP_OK) {
        printf("uart: driver install failed: %s\n", esp_err_to_name(error));
    }

    error = uart_param_config(GPS_UART, &cfg);
    if(error != ESP_OK) {
        printf("uart: param config failed: %s\n", esp_err_to_name(error));
    }

    error = uart_set_pin(GPS_UART, GPS_TX_PIN, GPS_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if(error != ESP_OK) {
        printf("uart: set pin failed: %s\n", esp_err_to_name(error));
    }

    vTaskDelay(pdMS_TO_TICKS(1000));
    configure_module();
}

void gps_task(void *arg) {
    uint8_t buf[128];

    while(1) {
        int n = uart_read_bytes(GPS_UART, buf, sizeof(buf), pdMS_TO_TICKS(100));

        for(int i = 0; i < n; i++) {
            parse_byte(buf[i]);
        }
    }
}