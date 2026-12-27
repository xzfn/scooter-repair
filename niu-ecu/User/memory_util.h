#ifndef MEMORY_UTIL_H_
#define MEMORY_UTIL_H_

#include <stdint.h>
#include <stdbool.h>

uint8_t memory_calc_length(uint8_t data_length);

bool memory_write(uint8_t start_index, uint8_t *data, uint8_t data_length);

bool memory_read(uint8_t start_index, uint8_t *out_data, uint8_t out_data_length);

#endif