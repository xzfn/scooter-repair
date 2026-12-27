#ifndef LCD1602_AIP31068_H_
#define LCD1602_AIP31068_H_

#define AIP31068_ADDR 0b0111110

#include <stdint.h>
#include <stdbool.h>


bool aip31068_init();

bool aip31068_display_string(uint8_t row, uint8_t col, char *s);

bool aip31068_test();

#endif
