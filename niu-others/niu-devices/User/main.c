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


#include "debug.h"

#include "user_common.h"

#include "rs485_async.h"
#include "i2c_util.h"

#include "pcf8574.h"
#include "lcd1602_aip31068.h"
#include "buttons_util.h"
#include "global_data.h"
#include "niu_devices.h"

#include <string.h>

bool g_has_pcf8574 = false;
bool g_has_aip31068 = false;


void test_rs485_receive_send() {
    
    uint8_t receive_buffer[128];
    while(1)
    {
        while (!rs485_async_receive_completed());  // wait
        uint8_t count = rs485_async_receive_copy_and_reset(receive_buffer, sizeof(receive_buffer));
        uint8_t temp_buffer[10] = {0};

        uint8_t response_len = 0;
        if (count == 0) {
            temp_buffer[0] = 0xFF;  // indicate error
            temp_buffer[1] = rs485_async_receive_count();  // indicate how many bytes were received
            response_len = 2;
        }
        else {
            // echo back the received data
            if (count > sizeof(temp_buffer) - 1) {
                count = sizeof(temp_buffer) - 1;  // limit to temp_buffer size
            }
            memcpy(temp_buffer, receive_buffer, count);
            response_len = count;
        }

        rs485_async_send(temp_buffer, response_len);
        while (!rs485_async_send_completed());  // wait

    }
}

void test_aip31068() {
    if (!g_has_aip31068) {
        return;
    }
    while (1) {
        aip31068_display_string(0, 0, "Hello     ");
        aip31068_display_string(1, 0, "World     ");
        Delay_Ms(1000);
        aip31068_display_string(0, 0, "1234567890");
        aip31068_display_string(1, 0, "ABCDEFGHIJ");
        Delay_Ms(1000);
    }
}

void test_pcf8574() {
    if (!g_has_pcf8574) {
        return;
    }

    uint8_t input_mask = 0b11111100;
    bool led0 = true;
    bool led1 = true;

    while (1) {
        uint8_t data = pcf8574_read();
        buttons_update(~data);  // 1 for button down
        delay_ms(10);

        if (buttons_get_key_down(7)) {
            // toggle led0
            led0 = !led0;
        }
        // led1 follow button state
        if (buttons_get_key(6)) {
            led1 = true;
        }
        else {
            led1 = false;
        }

        uint8_t leds = 0b00;
        if (led0) {
            leds |= 0b01;
        }
        if (led1) {
            leds |= 0b10;
        }
        // when write must bitwise OR with input_mask to avoid changing input bits
        pcf8574_write(input_mask | leds);
    }
}


void detect_i2c_devices() {
    g_has_pcf8574 = pcf8574_init();
    g_has_aip31068 = aip31068_init();
}


/*********************************************************************
 * @fn      main
 *
 * @brief   Main program.
 *
 * @return  none
 */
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

    init_tim2_timer_interrupt();
    i2c_init();
    rs485_async_init_half_duplex(g_uart_receive_buffer, sizeof(g_uart_receive_buffer));

    detect_i2c_devices();

    // test_rs485_receive_send();
    // test_aip31068();
    // test_pcf8574();
    niu_devices_main();

    while(1)
    {
    }
}
 