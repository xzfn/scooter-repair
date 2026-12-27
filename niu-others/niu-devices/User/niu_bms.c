#include "niu_bms.h"
#include "niu_common.h"
#include "global_data.h"
#include "user_common.h"
#include "niu_frame.h"
#include "rs485_async.h"
#include "niu_bms_const.h"

uint8_t g_bms_state[100] = {0};


void niu_bms_init() {

    uint16_t cycles = 555;
    g_bms_state[INDEX_CYCLES_0] = cycles >> 8;
    g_bms_state[INDEX_CYCLES_1] = cycles & 0xff;

    uint16_t cell_voltage = 3702;
    for (uint8_t i = 0; i < 13; ++i) {
        uint8_t offset = i * 2;
        g_bms_state[INDEX_CELL_1_VOLTAGE_0 + offset] = cell_voltage >> 8;
        g_bms_state[INDEX_CELL_1_VOLTAGE_1 + offset] = cell_voltage & 0xff;
    }
    cell_voltage = 3698;
    g_bms_state[INDEX_CELL_1_VOLTAGE_0 + 12 * 2] = cell_voltage >> 8;
    g_bms_state[INDEX_CELL_1_VOLTAGE_1 + 12 * 2] = cell_voltage & 0xff;
}

void niu_bms_update() {
    uint16_t voltage = 480;
    uint8_t soc_percent = 80;
    uint32_t now = get_ms();
    uint32_t seconds = now / 1000;

    if (seconds % 4 == 0) {
        soc_percent = 100;
    }
    else {
        soc_percent = 99;
    }
    g_bms_state[INDEX_VOLTAGE_0] = voltage >> 8;
    g_bms_state[INDEX_VOLTAGE_1] = voltage & 0xFF;
    g_bms_state[INDEX_CURRENT] = 0x01;
    g_bms_state[INDEX_SOC_PERCENT] = soc_percent;
    g_bms_state[INDEX_TEMPERATURE_0] = 0x1B;
    g_bms_state[INDEX_TEMPERATURE_1] = 0x1B;
    g_bms_state[INDEX_TEMPERATURE_2] = 0x1B;
    g_bms_state[INDEX_TEMPERATURE_3] = 0x1B;
    g_bms_state[INDEX_TEMPERATURE_4] = 0x1B;
}

#define BMS_Info_Operation 0x02
struct PayloadBMSInfoRequest {
    uint8_t req_0;
    uint8_t req_1;
};
_Static_assert(sizeof(struct PayloadBMSInfoRequest) == 2, "bad size");


void niu_bms_process_frame(uint8_t address, uint8_t operation, uint8_t *payload, uint8_t payload_length) {
    if (address != DEVICE_BMS) {
        return;  // not for BMS
    }

    uint32_t start = get_ms();
    int frame_size = 0;
    if (operation == BMS_Info_Operation) {
        if (payload_length < sizeof(struct PayloadBMSInfoRequest)) {
            return;  // invalid payload length
        }
        struct PayloadBMSInfoRequest *request = (struct PayloadBMSInfoRequest *)payload;
        // process BMS info request
        
        uint8_t start_index = request->req_0;
        uint8_t count = request->req_1;
        if (start_index + count > sizeof(g_bms_state)) {
            return;  // invalid request
        }

        frame_size = build_frame(address, 0x80 | operation, &g_bms_state[start_index], count, g_uart_send_buffer, sizeof(g_uart_send_buffer));

    }
    else {
        return;
    }

    if (frame_size <= 0) {
        return;  // build frame failed
    }

    uint32_t elapsed = get_ms() - start;
    if (elapsed < MINIMUM_RESPONSE_DELAY_MS) {
        delay_ms(MINIMUM_RESPONSE_DELAY_MS - elapsed);
    }

    rs485_async_send(g_uart_send_buffer, frame_size);

}
