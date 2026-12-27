/*
UART in half-duplex mode with a RS485 transciver chip
Async mode with interrupt.

Connection:
    PD6 - DI and RO (or PD6 - 1k resistor - DI and RO)
    PD6 - 10k pull-up - Vcc
    PA2 - DE and RE#


*/

#ifndef RS485_ASYNC_H_
#define RS485_ASYNC_H_

#include <stdint.h>
#include <stdbool.h>


// MARK: async mode interfaces

// init async uart rs485 half-duplex with async receive
void rs485_async_init_half_duplex(uint8_t *receive_buffer, uint8_t receive_buffer_length);

// disable both TX and RX
void rs485_disable();

// enable TX and disable RX
void rs485_enable_send();

// enable RX and disable TX
void rs485_enable_receive();

// reset async receive context
void rs485_async_receive_reset();

// check if async receive completed
bool rs485_async_receive_completed();

// check if async receive has first byte
bool rs485_async_receive_has_first_byte();

// get current async receive count
uint8_t rs485_async_receive_count();

// get async receive buffer
uint8_t *rs485_async_receive_buffer();

// copy async receive data and reset receive
uint8_t rs485_async_receive_copy_and_reset(uint8_t *out_buffer, uint8_t out_buffer_length);

// send async data. should keep buffer valid until send completed. may use global buffer.
void rs485_async_send(const uint8_t *buffer, uint8_t buffer_length);

// check if async send completed
bool rs485_async_send_completed();

// end async mode interfaces


// MARK: sync mode interfaces

// send frame and wait TC
void uart_send_frame(const uint8_t *buffer, uint8_t buffer_length);

// receive frame, first byte use timeout first_timeout_ms, following bytes use IDLE interrupt
int uart_receive_frame_timeout(uint8_t *out_buffer, uint8_t out_buffer_length, uint32_t first_timeout_ms);

// end sync mode interfaces


#endif
