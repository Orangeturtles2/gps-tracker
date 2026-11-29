#include <string.h>

#include "payload.h"

static void put_i32(uint8_t *p, int32_t v) {

    uint32_t u = (uint32_t)v;
    p[0] = (u >> 24) & 0xFF;
    p[1] = (u >> 16) & 0xFF;
    p[2] = (u >> 8) & 0xFF;
    p[3] = u & 0xFF;
    
}

void payload_encode(uplink_msg_t *out, uint8_t type, const gps_fix_t *fix, uint8_t peak) {

    memset(out, 0, sizeof(*out));

    if(!fix->valid_fix) {
        type |= MSG_FLAG_NO_FIX;
    }

    //speed is in mm/s, so convert to km/h, cap at 1 byte
    int32_t km_per_hour = (fix->speed * 36 + 5000) / 10000;
    if(km_per_hour < 0) {
        km_per_hour = 0;
    }

    if(km_per_hour > 255) {
        km_per_hour = 255;
    }

    out->bytes[0] = type;
    put_i32(&out->bytes[1], fix->latitude);
    put_i32(&out->bytes[5], fix->longitude);
    out->bytes[9] = (uint8_t)km_per_hour;
    out->bytes[10] = peak;

    out->confirmed_uplink = ((type & 0x7F) == MSG_CRASH);


}