#include "pcf8574.h"

#include "i2c_util.h"

enum {
    PCF8574_ADDR7 = 0x20 | 0b111,  // A2 A1 A0 = 1 1 1
};


bool pcf8574_init() {
    return i2c_check_addr_ack(PCF8574_ADDR7);
}

void pcf8574_write(uint8_t data) {
    i2c_write(PCF8574_ADDR7, &data, 1);
}

uint8_t pcf8574_read() {
    uint8_t data = 0;
    i2c_read(PCF8574_ADDR7, &data, 1);
    return data;
}
