/*
CH32V003J4M6 I2C driver

PC1 SDA
PC2 SCL

*/


#ifndef I2C_UTIL_H_
#define I2C_UTIL_H_

#include <stdint.h>
#include <stdbool.h>

void i2c_init();

bool i2c_check_addr_ack(uint8_t addr7);

int i2c_write_read(uint8_t addr7, uint8_t *wbuf, uint16_t wlen, uint8_t *out_rbuf, uint16_t rlen);

int i2c_write(uint8_t addr7, uint8_t *wbuf, uint16_t wlen);

int i2c_read(uint8_t addr7, uint8_t *out_rbuf, uint16_t rlen);

bool i2c_hard_reset();

#endif
