#include "niu_devices.h"

#include "rs485_async.h"

#include "niu_frame.h"
#include "niu_common.h"

#include "niu_dash.h"
#include "niu_bms.h"
#include "niu_foc.h"
#include "pcf8574.h"
#include "lcd1602_aip31068.h"
#include "buttons_util.h"

#include "user_common.h"

#include <stddef.h>  // for NULL


void niu_devices_init() {
    niu_foc_init();
    niu_bms_init();
    niu_dash_init();
}

void niu_devices_update() {
    niu_foc_update();
    niu_dash_update();
    niu_bms_update();
}

int check_process_receive_frame() {
    if (!rs485_async_receive_completed()) {
        return -1;  // not completed
    }

    uint8_t receive_buffer[128];
    uint8_t receive_length = rs485_async_receive_copy_and_reset(receive_buffer, sizeof(receive_buffer));
    if (receive_length == 0) {
        return -2;  // receive failed
    }

    uint8_t receive_address = 0;
    uint8_t receive_operation = 0;
    uint8_t out_payload_buffer[128] = {0};
    int parse_result = parse_frame(
        receive_buffer, receive_length, &receive_address, &receive_operation, out_payload_buffer, sizeof(out_payload_buffer)
    );
    if (parse_result <= 0) {
        return -3;  // parse failed
    }
    // parse_result is the payload length
    uint8_t payload_length = (uint8_t)parse_result;

    // process the frame
    if (receive_address == DEVICE_DASH) {
        // process dash frame
        niu_dash_process_frame(receive_address, receive_operation, out_payload_buffer, payload_length);
    }
    else if (receive_address == DEVICE_BMS) {
        // process BMS frame
        niu_bms_process_frame(receive_address, receive_operation, out_payload_buffer, payload_length);
    }
    else if (receive_address == DEVICE_FOC) {
        // process FOC frame
        niu_foc_process_frame(receive_address, receive_operation, out_payload_buffer, payload_length);
    }
    else {
        // unknown device address
    }

    return 0;  // success
}


enum {
    INPUT_MASK = 0b11111100
};

void niu_devices_main() {
    bool led0 = false;
    bool led1 = false;

    int check_result = 0;

    aip31068_display_string(0, 0, "NIU DEVICES");
    aip31068_display_string(1, 0, "WAITING FOR ECU");

    niu_devices_init();

    while (1) {
        led0 = !led0;

        // update buttons state
        uint8_t data = pcf8574_read();
        buttons_update(~data);  // 1 for button down
        pcf8574_write(INPUT_MASK | (led0 ? 0b01 : 0b00) | (led1 ? 0b10 : 0b00));

        check_result = check_process_receive_frame();
        niu_devices_update();

        char *status = NULL;
        if (check_result == -1) {
            // waiting frame
        }
        else if (check_result < 0) {
            // error
            status = "ERR";
        }
        else {
            // success (maybe)
            led1 = !led1;
            status = " OK";
        }
        if (status) {
            aip31068_display_string(1, 0xd, status);
        }
    }
}
