#ifndef FLASH_UTIL_H_
#define FLASH_UTIL_H_

#include <stdint.h>

void flash_read_option_bytes_data(uint8_t *out_data0, uint8_t *out_data1);

void flash_write_option_bytes_data(uint8_t data0, uint8_t data1);

#endif
