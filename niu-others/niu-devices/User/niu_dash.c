#include "niu_dash.h"
#include "niu_common.h"
#include "niu_frame.h"
#include "buttons_util.h"
#include "user_common.h"
#include "niu_foc.h"

#include "rs485_async.h"
#include "global_data.h"
#include "lcd1602_aip31068.h"


bool g_dash_frame_toggle = false;

// Dash display
// example: 68 10 ef 68 04 0f 39 23 34 33 5a 61 33 33 33 33 97 33 ff ff 33 27 16
// 10 04 0f | 06 f0 01 00 27 2e 00 00 00 00 64 00 cc cc 00
#define Dash_Display_Operation 0x04
struct PayloadDashDisplayRequest {
    uint8_t flags_0;
    uint8_t flags_1;
    uint8_t drive_mode;
    uint8_t speed;
    uint8_t mileage_0;
    uint8_t mileage_1;
    uint8_t mileage_2;
    uint8_t reserved_0;
    uint8_t reserved_1;
    uint8_t reserved_2;
    uint8_t soc_percent;
    uint8_t reserved_3;
    uint8_t time_hour;
    uint8_t time_minute;
    uint8_t error_code;
};
_Static_assert(sizeof(struct PayloadDashDisplayRequest) == 0x0f, "bad size");
// example: 68 10 ef 68 84 01 34 88 16
// 10 84 01 | 01
struct PayloadDashDisplayResponse {
    uint8_t result;
};
enum {
    DASH_FLAG_0_CHARGING_MODE = 0x01,
    DASH_FLAG_0_PARKING_LED = 0x04,
    DASH_FLAG_0_ENERGY_RECOVERY_ICON = 0x10,
    DASH_FLAG_0_ECO_MODE_ICON = 0x20,
    DASH_FLAG_0_SHOW_ERROR_CODE = 0x80,  // parking led flash and show error code (last byte in payload)
    DASH_FLAG_1_CRUISE_ICON = 0x01,
    DASH_FLAG_1_UPDATE_MODE = 0x02,  // error code show "UP" and show percent "%"
    DASH_FLAG_1_AUTO_LIGHT_ICON = 0x08,
    DASH_FLAG_1_GPS_ICON_CONSTANT_WITH_SIGNAL = 0x10,
    DASH_FLAG_1_GPS_ICON_SEARCHING_SIGNAL = 0x20,
    DASH_FLAG_1_GPS_ICON_WITHOUT_SIGNAL = 0x30,
    DASH_FLAG_1_GPRS_ICON_CONSTANT_WITH_SIGNAL = 0x40,
    DASH_FLAG_1_GPRS_ICON_SEARCHING_SIGNAL = 0x80,
    DASH_FLAG_1_GPRS_ICON_WITHOUT_SIGNAL = 0xC0
};


void niu_dash_init() {

}


void niu_dash_update() {
    
}

void uint32_to_str_without_nul(char *str, uint32_t num, uint8_t digits)
{
    for (int i = digits - 1; i >= 0; i--)
    {
        str[i] = '0' + num % 10;
        num /= 10;
    }
}

void update_display(struct PayloadDashDisplayRequest *request) {
    // updating the display based on the request data

    //  0    | 1       | 2 3 4 | 5 6 7 8 | 9 a b c d e
    //  1    | P       | S 0 0 | B 1 0 0 | T 0 0 : 0 0
    //  gear | parking | speed | battery | time

    //  0 1 2 3    | 4 5 6 7 8 9
    //  E 0 0 0    | M 0 0 0 0 0
    //  error code | mileage

    uint8_t display_buffer[16] = {0};
    // gear
    display_buffer[0x0] = '0' + request->drive_mode;
    // parking
    if (request->flags_0 & DASH_FLAG_0_PARKING_LED) {
        display_buffer[0x1] = 'P';
    }
    else {
        display_buffer[0x1] = ' ';
    }
    // speed
    display_buffer[0x2] = 'S';
    uint32_to_str_without_nul((char *)&display_buffer[0x3], request->speed, 2);
    // battery
    display_buffer[0x5] = 'B';
    uint32_to_str_without_nul((char *)&display_buffer[0x6], request->soc_percent, 3);
    // time
    display_buffer[0x9] = 'T';
    uint32_to_str_without_nul((char *)&display_buffer[0xa], request->time_hour, 2);
    display_buffer[0xc] = ':';
    uint32_to_str_without_nul((char *)&display_buffer[0xd], request->time_minute, 2);
    display_buffer[0xf] = g_dash_frame_toggle ? '-' : '|';

    // send to display
    aip31068_display_string(0, 0, (char *)display_buffer);

    // error code
    display_buffer[0x0] = 'E';
    uint8_t error_code = 0;
    if (request->flags_0 & DASH_FLAG_0_SHOW_ERROR_CODE) {
        // only show error code when this flag is set
        error_code = request->error_code;
    }
    uint32_to_str_without_nul((char *)&display_buffer[0x1], error_code, 3);
    // mileage
    uint32_t mileage = (request->mileage_2 << 16) | (request->mileage_1 << 8) | request->mileage_0;
    display_buffer[0x4] = 'M';
    uint32_to_str_without_nul((char *)&display_buffer[0x5], mileage, 5);
    display_buffer[0xa] = ' ';

    // internal foc speed
    int8_t foc_speed = get_foc_speed();
    if (foc_speed >= 0) {
        display_buffer[0xb] = ' ';
        display_buffer[0xc] = '0' + foc_speed;
    }
    else {
        display_buffer[0xb] = '-';
        display_buffer[0xc] = '0' + (-foc_speed);
    }
    display_buffer[0xd] = '\0';

    // send to display
    aip31068_display_string(1, 0, (char *)display_buffer);
}

void niu_dash_process_frame(uint8_t address, uint8_t operation, uint8_t *payload, uint8_t payload_length) {
    if (address != DEVICE_DASH) {
        return;  // not for dash
    }
    uint32_t start = get_ms();
    if (operation == Dash_Display_Operation) {
        if (payload_length < sizeof(struct PayloadDashDisplayRequest)) {
            return;  // invalid payload length
        }
        g_dash_frame_toggle = !g_dash_frame_toggle;
        struct PayloadDashDisplayRequest *request = (struct PayloadDashDisplayRequest *)payload;
        update_display(request);
        // send response
        struct PayloadDashDisplayResponse response = {0};
        response.result = 0x01;  // success

        int frame_size = build_frame(address, 0x80 | operation, (uint8_t *)&response, sizeof(response), g_uart_send_buffer, sizeof(g_uart_send_buffer));

        if (frame_size <= 0) {
            return;  // build frame failed
        }

        uint32_t elapsed = get_ms() - start;
        if (elapsed < MINIMUM_RESPONSE_DELAY_MS) {
            delay_ms(MINIMUM_RESPONSE_DELAY_MS - elapsed);
        }

        rs485_async_send(g_uart_send_buffer, frame_size);
    }
}
