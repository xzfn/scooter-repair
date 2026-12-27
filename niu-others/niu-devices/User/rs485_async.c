
#include "rs485_async.h"

#include "debug.h"

#include "user_common.h"

#include <string.h>


struct AsyncContext {
    uint8_t *buffer;
    uint8_t buffer_length;
    volatile uint8_t index;
    volatile bool completed;
};

static struct AsyncContext g_async_receive_context;
static struct AsyncContext g_async_send_context;


static void rs485_init_half_duplex() {
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    // UART pin remap USART1_RM = 10 partial mapping TX-PD6 RX-PD5 (default is TX-PD5 RX-PD6)
    GPIO_PinRemapConfig(GPIO_PartialRemap2_USART1, ENABLE);

    GPIO_InitTypeDef gpio_struct = {0};

    // GPIO UART TX/RX use PD6
    gpio_struct.GPIO_Pin = GPIO_Pin_6;
    gpio_struct.GPIO_Speed = GPIO_Speed_2MHz;
    gpio_struct.GPIO_Mode = GPIO_Mode_AF_OD;  // half-duplex need open drain + external pull-up resistor
    GPIO_Init(GPIOD, &gpio_struct);

    // GPIO RS485 direction DE/RE# use PA2
    gpio_struct.GPIO_Pin = GPIO_Pin_2;
    gpio_struct.GPIO_Speed = GPIO_Speed_2MHz;
    gpio_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(GPIOA, &gpio_struct);


    USART_InitTypeDef uart_struct = {0};
    // UART init 8E1. 8 bits data, even parity, 1 stop bit
    uart_struct.USART_BaudRate = 9600;
    uart_struct.USART_WordLength = USART_WordLength_9b;  // with parity need 8 + 1, the actual data byte is still 8 bit
    uart_struct.USART_StopBits = USART_StopBits_1;
    uart_struct.USART_Parity = USART_Parity_Even;
    uart_struct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    uart_struct.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &uart_struct);

    // UART half-duplex mode enable
    USART_HalfDuplexCmd(USART1, ENABLE);

    // Enable UART
    USART_Cmd(USART1, ENABLE);

    // Disable after init
    rs485_disable();
}

void rs485_direction_send() {
    GPIO_WriteBit(GPIOA, GPIO_Pin_2, Bit_SET);
}

void rs485_direction_receive() {
    GPIO_WriteBit(GPIOA, GPIO_Pin_2, Bit_RESET);
}

void rs485_disable() {
    uint32_t tempreg = USART1->CTLR1;
    tempreg &= ~(USART_Mode_Tx | USART_Mode_Rx);
    USART1->CTLR1 = tempreg;

    rs485_direction_receive();
}

void rs485_enable_send() {
    rs485_direction_send();

    uint32_t tempreg = USART1->CTLR1;
    tempreg &= ~USART_Mode_Rx;
    tempreg |= USART_Mode_Tx;
    USART1->CTLR1 = tempreg;
}

void rs485_enable_receive() {
    uint32_t tempreg = USART1->CTLR1;
    tempreg &= ~USART_Mode_Tx;
    tempreg |= USART_Mode_Rx;
    USART1->CTLR1 = tempreg;

    rs485_direction_receive();
}

void uart_send_frame(const uint8_t *buffer, uint8_t buffer_length) {
    rs485_async_send(buffer, buffer_length);
    while (!rs485_async_send_completed()) {}  // wait send completed
}


bool uart_receive_first_byte_timeout(uint32_t timeout_ms) {
    uint32_t start = get_ms();
    while (get_ms() - start < timeout_ms) {
        if (rs485_async_receive_has_first_byte()) {
            return true;
        }
    }
    return false;
}

int uart_receive_frame_timeout(uint8_t *out_buffer, uint8_t out_buffer_length, uint32_t first_timeout_ms) {

    // receive first byte use timeout first_timeout_ms (receive until first byte arrived, if not abort)
    bool success = uart_receive_first_byte_timeout(first_timeout_ms);
    if (!success) {
        return -2;  // first byte timeout
    }

    while (!rs485_async_receive_completed());  // wait
    uint8_t count = rs485_async_receive_count();
    rs485_async_receive_reset();

    if (count > out_buffer_length) {
        return -3;  // buffer too small
    }

    memcpy(out_buffer, g_async_receive_context.buffer, count);
    return count;
}


void rs485_async_init_half_duplex(uint8_t *receive_buffer, uint8_t receive_buffer_length) {
    rs485_init_half_duplex();

    g_async_receive_context.buffer = receive_buffer;
    g_async_receive_context.buffer_length = receive_buffer_length;
    g_async_receive_context.index = 0;
    g_async_receive_context.completed = false;

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_ITConfig(USART1, USART_IT_IDLE, ENABLE);

    NVIC_InitTypeDef nvic_struct = {0};
    nvic_struct.NVIC_IRQChannel = USART1_IRQn;
    nvic_struct.NVIC_IRQChannelPreemptionPriority = 1;
    nvic_struct.NVIC_IRQChannelSubPriority = 1;
    nvic_struct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic_struct);

    rs485_enable_receive();
}

void rs485_async_receive_reset() {
    g_async_receive_context.index = 0;
    g_async_receive_context.completed = false;
}

bool rs485_async_receive_has_first_byte() {
    return g_async_receive_context.index > 0;
}

bool rs485_async_receive_completed() {
    return g_async_receive_context.completed;
}

uint8_t rs485_async_receive_count() {
    return g_async_receive_context.index;
}

uint8_t *rs485_async_receive_buffer() {
    return g_async_receive_context.buffer;
}

uint8_t rs485_async_receive_copy_and_reset(uint8_t *out_buffer, uint8_t out_buffer_length) {
    if (!rs485_async_receive_completed()) {
        return 0;  // not completed
    }
    uint8_t count = rs485_async_receive_count();
    if (count > out_buffer_length) {
        rs485_async_receive_reset();
        return 0;  // buffer too small
    }
    memcpy(out_buffer, g_async_receive_context.buffer, count);
    rs485_async_receive_reset();
    return count;
}

void rs485_async_send(const uint8_t *buffer, uint8_t buffer_length) {
    g_async_send_context.buffer = (uint8_t *)buffer;
    g_async_send_context.buffer_length = buffer_length;
    g_async_send_context.index = 0;
    g_async_send_context.completed = false;

    rs485_enable_send();

    // kick off sending by enable TXE interrupt
    USART_ITConfig(USART1, USART_IT_TXE, ENABLE);
}

bool rs485_async_send_completed() {
    return g_async_send_context.completed;
}


void USART1_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USART1_IRQHandler(void)
{
    if (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
    {
        // receive one byte
        uint8_t b = USART_ReceiveData(USART1);
        if (g_async_receive_context.index < g_async_receive_context.buffer_length && !g_async_receive_context.completed)
        {
            g_async_receive_context.buffer[g_async_receive_context.index++] = b;
        }
    }

    if (USART_GetITStatus(USART1, USART_IT_IDLE) != RESET)
    {
        // clear IDLE flag
        USART_ReceiveData(USART1);

        // notify receive completed
        g_async_receive_context.completed = true;
    }

    if (USART_GetITStatus(USART1, USART_IT_TXE) != RESET) {
        if (g_async_send_context.index < g_async_send_context.buffer_length) {
            // still has data to send
            USART_SendData(USART1, g_async_send_context.buffer[g_async_send_context.index++]);
        }
        else {
            // last byte sending, wait TC by disable TXE interrupt and enable TC interrupt
            USART_ITConfig(USART1, USART_IT_TXE, DISABLE);
            USART_ITConfig(USART1, USART_IT_TC, ENABLE);
        }
    }

    if (USART_GetITStatus(USART1, USART_IT_TC) != RESET) {
        // transmission complete, disable TC interrupt
        USART_ClearITPendingBit(USART1, USART_IT_TC);
        USART_ITConfig(USART1, USART_IT_TC, DISABLE);

        rs485_enable_receive();

        // notify send completed
        g_async_send_context.completed = true;
    }
}
