#ifndef NIU_FOC_H_
#define NIU_FOC_H_

#include <stdint.h>


void niu_foc_init();

void niu_foc_update();

void niu_foc_process_frame(uint8_t address, uint8_t operation, uint8_t *payload, uint8_t payload_length);

int8_t get_foc_speed();

#endif
