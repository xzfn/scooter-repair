#ifndef PCF8574_H_
#define PCF8574_H_

#include <stdint.h>
#include <stdbool.h>

bool pcf8574_init();

void pcf8574_write(uint8_t data);

uint8_t pcf8574_read();

#endif
