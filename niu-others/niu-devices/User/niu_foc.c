#include "niu_foc.h"

#include "niu_common.h"
#include "global_data.h"
#include "niu_frame.h"
#include "buttons_util.h"
#include "user_common.h"
#include "rs485_async.h"

#include <string.h>
#include <stdbool.h>


const uint8_t niu_foc_serial_number[16] = {0x4d, 0x4d, 0x31, 0x33, 0x35, 0x39, 0x33, 0x42, 0x32, 0x32, 0x31, 0x30, 0x32, 0x34, 0x36, 0x32};
uint16_t g_niu_foc_crc16;

struct FOCState {
    int gear;
    bool parking;
    int8_t speed;  // foc speed. dash_speed = foc_speed * 12 / 25
};

enum {
    FOC_PHASE_SPEED_DELTA = 3
};

struct FOCState g_niu_foc_state = {0};


// FOC activate step 1
// example: 68 20 df 68 01 01 36 07 16
// 20 01 01 | 03
#define FOC_Unlock_Operation 0x01
struct PayloadFOCUnlockRequest {
    uint8_t req_0;
};
_Static_assert(sizeof(struct PayloadFOCUnlockRequest) == 1, "bad size");
extern const struct PayloadFOCUnlockRequest PayloadFOCUnlockRequestDefault;
struct PayloadFOCUnlockResponse {
    uint8_t serial_number[16];
};


// FOC activate step 2
// example: 68 20 df 68 05 02 a6 b3 2f 16
// 20 05 02 | 73 80
#define FOC_Unlock2_Operation 0x05
struct PayloadFOCUnlock2Request {
    uint8_t crc16_0;
    uint8_t crcl6_1;
};
_Static_assert(sizeof(struct PayloadFOCUnlock2Request) == 2, "bad size");
extern const struct PayloadFOCUnlock2Request PayloadFOCUnlock2RequestDefault;
// 20 85 01 | ce
struct PayloadFOCUnlock2Response {
    uint8_t result;
};

const struct PayloadFOCUnlockRequest PayloadFOCUnlockRequestDefault = {
    0x03
};

const struct PayloadFOCUnlock2Request PayloadFOCUnlock2RequestDefault = {
    0x73, 0x80
};


// FOC info
// example: 68 20 df 68 02 02 38 3b 46 16
// 20 02 02 | 05 08
#define FOC_Info_Operation 0x02
struct PayloadFOCInfoRequest {
    uint8_t req_0;
    uint8_t req_1;
};
_Static_assert(sizeof(struct PayloadFOCInfoRequest) == 2, "bad size");
extern const struct PayloadFOCInfoRequest PayloadFOCInfoRequestDefault;
// TODO FOC: speed, drive_mode flag, parking flag, enery recovery flag, eco flag, cruise flag
struct PayloadFOCInfoResponse {
    uint8_t reserved_0;
    uint8_t reserved_1;
    uint8_t reserved_2;
    uint8_t flag_0;
    uint8_t reserved_4;
    uint8_t reserved_5;
    uint8_t reserved_6;
    uint8_t reserved_7;
    uint8_t reserved_8;
    uint8_t speed;  // signed int8_t, will be negative when reverse
    uint8_t flag_1;
    uint8_t reserved_11;
};
_Static_assert(sizeof(struct PayloadFOCInfoResponse) == 0x0c, "bad size");
enum {
    FOC_INFO_FLAG_0_DRIVE_MODE_1 = 0x01,
    FOC_INFO_FLAG_0_DRIVE_MODE_2 = 0x02,
    FOC_INFO_FLAG_1_PARKING = 0x08,
    FOC_INFO_FLAG_1_ENERGY_RECOVERY = 0x10
};


const struct PayloadFOCInfoRequest PayloadFOCInfoRequestDefault = {
    0x05, 0x08
};

void niu_foc_init() {
    
    g_niu_foc_state.gear = 1;
    g_niu_foc_state.parking = true;
    g_niu_foc_state.speed = 0;

    g_niu_foc_crc16 = calc_serial_number_crc16((uint8_t *)niu_foc_serial_number, sizeof(niu_foc_serial_number));
}


enum {
    KEY_GEAR_1 = 7,
    KEY_GEAR_2 = 6,
    KEY_PARKING = 5,
    KEY_SPEED_DOWN = 4,
    KEY_SPEED_UP = 3
};


void niu_foc_update() {
    if (buttons_get_key_down(KEY_GEAR_1)) {
        g_niu_foc_state.gear = 1;
    }
    else if (buttons_get_key_down(KEY_GEAR_2)) {
        g_niu_foc_state.gear = 2;
    }
    else if (buttons_get_key_down(KEY_PARKING)) {
        g_niu_foc_state.parking = !g_niu_foc_state.parking;
        if (g_niu_foc_state.parking) {
            g_niu_foc_state.speed = 0;  // clear speed when parking turns true
        }
    }
    else if (buttons_get_key_down(KEY_SPEED_DOWN)) {
        g_niu_foc_state.speed -= FOC_PHASE_SPEED_DELTA;
    }
    else if (buttons_get_key_down(KEY_SPEED_UP)) {
        g_niu_foc_state.speed += FOC_PHASE_SPEED_DELTA;
    }
}


void niu_foc_process_frame(uint8_t address, uint8_t operation, uint8_t *payload, uint8_t payload_length) {
    if (address != DEVICE_FOC) {
        return;  // not for dash
    }
    uint32_t start = get_ms();
    int frame_size = 0;
    if (operation == FOC_Unlock_Operation) {
        if (payload_length < sizeof(struct PayloadFOCUnlockRequest)) {
            return;  // invalid payload length
        }
        struct PayloadFOCUnlockRequest *request = (struct PayloadFOCUnlockRequest *)payload;
        if (request->req_0 != PayloadFOCUnlockRequestDefault.req_0) {
            return;  // invalid request
        }

        // response
        struct PayloadFOCUnlockResponse response = {0};
        memcpy(response.serial_number, niu_foc_serial_number, sizeof(response.serial_number));

        frame_size = build_frame(address, 0x80 | operation, (uint8_t *)&response, sizeof(response), g_uart_send_buffer, sizeof(g_uart_send_buffer));

    }
    else if (operation == FOC_Unlock2_Operation) {
        if (payload_length < sizeof(struct PayloadFOCUnlock2Request)) {
            return;  // invalid payload length
        }
        struct PayloadFOCUnlock2Request *request = (struct PayloadFOCUnlock2Request *)payload;

        uint16_t request_crc16 = (request->crc16_0 << 8) | request->crcl6_1;
        if (request_crc16 != g_niu_foc_crc16) {
            return;  // invalid crc16
        }

        // response
        struct PayloadFOCUnlock2Response response = {0};
        response.result = 0xCE;  // success

        frame_size = build_frame(address, 0x80 | operation, (uint8_t *)&response, sizeof(response), g_uart_send_buffer, sizeof(g_uart_send_buffer));
    }
    else if (operation == FOC_Info_Operation) {
        if (payload_length < sizeof(struct PayloadFOCInfoRequest)) {
            return;  // invalid payload length
        }
        struct PayloadFOCInfoRequest *request = (struct PayloadFOCInfoRequest *)payload;
        if (request->req_0 != PayloadFOCInfoRequestDefault.req_0 || request->req_1 != PayloadFOCInfoRequestDefault.req_1) {
            return;  // invalid request
        }

        // response
        struct PayloadFOCInfoResponse response = {0};
        if (g_niu_foc_state.gear == 1) {
            response.flag_0 |= FOC_INFO_FLAG_0_DRIVE_MODE_1;
        }
        else if (g_niu_foc_state.gear == 2) {
            response.flag_0 |= FOC_INFO_FLAG_0_DRIVE_MODE_2;
        }
        
        if (g_niu_foc_state.parking) {
            response.flag_1 |= FOC_INFO_FLAG_1_PARKING;
        }
        else {
            response.flag_1 &= ~FOC_INFO_FLAG_1_PARKING;
        }

        response.speed = (uint8_t)g_niu_foc_state.speed;

        frame_size = build_frame(address, 0x80 | operation, (uint8_t *)&response, sizeof(response), g_uart_send_buffer, sizeof(g_uart_send_buffer));

    }
    else {
        return;  // unknown operation
    }

    // send response
    if (frame_size <= 0) {
        return;  // build frame failed
    }

    uint32_t elapsed = get_ms() - start;
    if (elapsed < MINIMUM_RESPONSE_DELAY_MS) {
        delay_ms(MINIMUM_RESPONSE_DELAY_MS - elapsed);
    }

    rs485_async_send(g_uart_send_buffer, frame_size);
}

int8_t get_foc_speed() {
    return g_niu_foc_state.speed;
}
