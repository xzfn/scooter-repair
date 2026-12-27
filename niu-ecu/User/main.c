/********************************** (C) COPYRIGHT *******************************
 * File Name          : main.c
 * Author             : WCH
 * Version            : V1.0.0
 * Date               : 2023/12/25
 * Description        : Main program body.
 *********************************************************************************
 * Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
 * Attention: This software (modified or not) and binary are used for 
 * microcontroller manufactured by Nanjing Qinheng Microelectronics.
 *******************************************************************************/

/*
 *@Note
 *USART Print debugging routine:
 *USART1_Tx(PD6).
 *This example demonstrates the use of USART1(PD6) as a print debug port output.
 *
 */

#include "debug.h"

#include "user_common.h"
#include "rs485.h"
#include "niu_controller.h"
#include "niu_series_u.h"
#include "i2c_util.h"
#include "global_devices.h"
#include "rtc_sd3078.h"
#include "memory_util.h"
#include "adc_util.h"

#include <string.h>

/* Global typedef */

/* Global define */

/* Global Variable */


/*********************************************************************
 * @fn      main
 *
 * @brief   Main program.
 *
 * @return  none
 */

void test_rs485_send() {
    rs485_enable_send();
    uint8_t i = 0;
    while (1) {
        uart_send_byte(i++);
        delay_ms(1000);
    }
}

void test_rs485_echo_single_byte() {
    while (1) {
        rs485_enable_receive();
        uint8_t c = uart_receive_byte();

        rs485_enable_send();
        uart_send_byte(~c);
        uart_wait_transmission_complete();
    }
}

void test_rs485_echo_frame() {
    uint8_t uart_receive_buffer[5] = {0};
    while (1) {
        uint32_t first_timeout_ms = 5000;
        uint32_t idle_timeout_ms = 5;
        rs485_enable_receive();
        int result = uart_receive_frame_timeout(uart_receive_buffer, sizeof(uart_receive_buffer), first_timeout_ms, idle_timeout_ms);
        if (result > 0) {
            rs485_enable_send();
            uart_send_frame(uart_receive_buffer, result);
            rs485_enable_receive();
        }
        else {
            rs485_enable_send();
            uint8_t bad_result[4] = {'B', 'A', 'D', 0};
            bad_result[3] = (uint8_t)result;
            uart_send_frame(bad_result, 4);
            rs485_enable_receive();
        }
    }

}

void test_serial_number_crc16() {
    /*
    60.46832990646362   : ->FOC     : 20 01 01 | 03
    60.49982523918152   : <-FOC     : 20 81 10 | 4d 55 31 33 33 37 33 42 33 33 32 30 30 32 31 36
    60.67788124084473   : ->FOC     : 20 05 02 | 73 80
    60.688647747039795  : <-FOC     : 20 85 01 | ce
    */
    uint8_t serial_number[] = {0x4d, 0x55, 0x31, 0x33, 0x33, 0x37, 0x33, 0x42, 0x33, 0x33, 0x32, 0x30, 0x30, 0x32, 0x31, 0x36};
    uint16_t crc16 = calc_serial_number_crc16(serial_number, sizeof(serial_number));
    // result crc16 should be 73 80
    volatile uint8_t crc16_0 = (crc16 >> 8) & 0xFF;  // 115 0x73
    volatile uint8_t crc16_1 = crc16 & 0xFF;  // 128 0x80
    (void)crc16_0;
    (void)crc16_1;
    return;
}

static void test_sd3078_user_memory() {
    rs485_enable_send();
    const char* msg = "check user memory ";
    uart_send_frame((uint8_t*)msg, strlen(msg));

    char buffer[128];
    uint8_t memory_buffer[SD3078_USER_RAM_SIZE];
    uint8_t out_memory_buffer[SD3078_USER_RAM_SIZE];
    memset(memory_buffer, 0xff, sizeof(memory_buffer));
    sd3078_write_user_ram(0, memory_buffer, sizeof(memory_buffer));
    sd3078_read_user_ram(0, out_memory_buffer, sizeof(out_memory_buffer));
    for (uint8_t i = 0; i < sizeof(memory_buffer); ++i) {
        if (memory_buffer[i] != out_memory_buffer[i]) {
            snprintf(buffer, sizeof(buffer), "bad index %d should %02x but %02x. ", i, memory_buffer[i], out_memory_buffer[i]);
            uart_send_frame((uint8_t *)buffer, strlen(buffer));
        }
    }
    memset(memory_buffer, 0x00, sizeof(memory_buffer));
    sd3078_write_user_ram(0, memory_buffer, sizeof(memory_buffer));
    sd3078_read_user_ram(0, out_memory_buffer, sizeof(out_memory_buffer));
    for (uint8_t i = 0; i < sizeof(memory_buffer); ++i) {
        if (memory_buffer[i] != out_memory_buffer[i]) {
            snprintf(buffer, sizeof(buffer), "bad index %d should %02x but %02x. ", i, memory_buffer[i], out_memory_buffer[i]);
            uart_send_frame((uint8_t *)buffer, strlen(buffer));
        }
    }
    uart_send_frame((uint8_t*)"\n", strlen("\n"));
    rs485_enable_receive();
}

void test_sd3078() {
    char buffer[128];

    while (1) {
        if (g_has_sd3078) {
            struct RtcTime time = sd3078_read_time();
            char rtc_time_string[RTC_TIME_STRING_SIZE];
            rtc_time_to_string(time, (char *)rtc_time_string, sizeof(rtc_time_string));
            int8_t temperature = sd3078_read_temperature();
            snprintf(buffer, sizeof(buffer), "RTC time: %s. temperature %d\n", rtc_time_string, temperature);

            rs485_enable_send();
            uart_send_frame((uint8_t *)buffer, strlen(buffer));
            rs485_enable_receive();

            test_sd3078_user_memory();

            uint8_t memory_buffer[SD3078_USER_RAM_SIZE];
            uint8_t read_count = 16;
            sd3078_read_user_ram(0, memory_buffer, read_count);

            rs485_enable_send();
            for (uint8_t i = 0; i < read_count; ++i) {
                snprintf(buffer, sizeof(buffer), "%02x ", memory_buffer[i]);
                uart_send_frame((uint8_t *)buffer, strlen(buffer));
            }
            uart_send_frame((uint8_t*)"\n", strlen("\n"));
            rs485_enable_receive();

        } else {
            snprintf(buffer, sizeof(buffer), "No SD3078 RTC detected\n");

            rs485_enable_send();
            uart_send_frame((uint8_t *)buffer, strlen(buffer));
            rs485_enable_receive();
        }
        delay_ms(1000);
    }
}

void test_adc() {
    char buffer[128];
    while (1) {
        uint16_t adc_vref_val = adc_measure_vref();
        uint32_t vdd_mv = adc_calc_vdd_mv(adc_vref_val);
        snprintf(buffer, sizeof(buffer), "VREF %d VDD %d\n", adc_vref_val, vdd_mv);
        rs485_enable_send();
        uart_send_frame((uint8_t *)buffer, strlen(buffer));
        rs485_enable_receive();
        delay_ms(300);
    }
}

int main(void)
{
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();
    Delay_Init();
#if (SDI_PRINT == SDI_PR_OPEN)
    SDI_Printf_Enable();
#else
    // USART_Printf_Init(115200);
#endif
    // printf("SystemClk:%d\r\n", SystemCoreClock);
    // printf( "ChipID:%08x\r\n", DBGMCU_GetCHIPID() );
    // printf("This is printf example\r\n");

    init_tim2_timer_interrupt();
    rs485_init_half_duplex();
    i2c_init();
    adc_init();

    global_devices_init();

    // test_rs485_send();
    // test_rs485_echo_single_byte();
    // test_rs485_echo_frame();
    // test_serial_number_crc16();
    // test_sd3078();
    // test_adc();

    niu_main();

    while(1)
    {
    }
}
