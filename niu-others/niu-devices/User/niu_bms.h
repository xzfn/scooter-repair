#ifndef NIU_BMS_H_
#define NIU_BMS_H_


#include <stdint.h>


void niu_bms_init();

void niu_bms_update();

void niu_bms_process_frame(uint8_t address, uint8_t operation, uint8_t *payload, uint8_t payload_length);

#endif
