
#include "lcd1602_aip31068.h"

#include "i2c_util.h"
#include "user_common.h"


enum {
    CONTROL_COMMAND = 0b00000000,
    CONTROL_DATA = 0b01000000
};


bool aip31068_init() {
    uint8_t command[2] = {0};
    command[0] = CONTROL_COMMAND;
    int res = 0;

    command[1] = 0b00101000;  // function set (2-line mode, display on)
    res = i2c_write(AIP31068_ADDR, command, sizeof(command));
    if (res < 0) {
        return false;
    }
    delay_us(40);  // delay 39us

    command[1] = 0b00001100;  // display on/off control (display on, cursor off, blink off)
    res = i2c_write(AIP31068_ADDR, command, sizeof(command));
    if (res < 0) {
        return false;
    }
    delay_us(40);  // delay 39us

    command[1] = 0b00000001;  // clear display
    res = i2c_write(AIP31068_ADDR, command, sizeof(command));
    if (res < 0) {
        return false;
    }
    delay_ms(3);  // delay 1.53ms

    command[1] = 0b00000110;  // entry mode set (moving right, screen shift off)
    res = i2c_write(AIP31068_ADDR, command, sizeof(command));
    if (res < 0) {
        return false;
    }

    return true;
}

bool aip31068_display_string(uint8_t row, uint8_t col, char *s) {
    int res = 0;
    if (row > 1) {
        row = 1;
    }
    uint8_t ddram_addr = 0b10000000 + (0x40 * row + col);
    uint8_t command_addr[] = {CONTROL_COMMAND, ddram_addr};
    res = i2c_write(AIP31068_ADDR, command_addr, sizeof(command_addr));
    if (res < 0) {
        return false;
    }

    uint8_t command[1 + 16] = {0};
    command[0] = CONTROL_DATA;

    uint8_t i = 0;
    for (i = 0; i < 16 - col; ++i) {  // do not use uint8_t i in this for init
        char c = s[i];
        if (c == '\0') {
            break;
        }
        command[i + 1] = c;
    }
    uint8_t char_count = i;
    if (char_count > 16) {
        char_count = 16;
    }

    res = i2c_write(AIP31068_ADDR, command, 1 + char_count);
    if (res < 0) {
        return false;
    }

    return true;
}

bool aip31068_test() {
    uint8_t command[2] = {0};
    int res = 0;

    // set address to row 0
    command[0] = CONTROL_COMMAND;
    command[1] = 0b10000000;
    res = i2c_write(AIP31068_ADDR, command, sizeof(command));
    if (res < 0) {
        return false;
    }

    // row 0 to "ABC...", write one by one
    for (uint8_t i = 0; i < 16; ++i) {
        command[0] = CONTROL_DATA;
        command[1] = 'A' + i;
        res = i2c_write(AIP31068_ADDR, command, sizeof(command));
        if (res < 0) {
            return false;
        }
    }

    // set address to row 1
    command[0] = CONTROL_COMMAND;
    command[1] = 0b10000000 + 40;
    res = i2c_write(AIP31068_ADDR, command, sizeof(command));
    if (res < 0) {
        return false;
    }

    // row 1 to "123...", write all in once
    uint8_t command_line[1 + 16] = {0};
    command_line[0] = CONTROL_DATA;
    for (uint8_t i = 0; i < 16; ++i) {
        command_line[i + 1] = '1' + i;
    }
    res = i2c_write(AIP31068_ADDR, command_line, sizeof(command_line));
    if (res < 0) {
        return false;
    }
    return true;
}
