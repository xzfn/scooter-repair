#ifndef NIU_DASH_H_
#define NIU_DASH_H_

#include <stdint.h>


void niu_dash_init();

void niu_dash_update();

void niu_dash_process_frame(uint8_t address, uint8_t operation, uint8_t *payload, uint8_t payload_length);


#endif
