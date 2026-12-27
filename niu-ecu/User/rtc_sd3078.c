#include "rtc_sd3078.h"
#include "i2c_util.h"
#include <stdio.h>
#include <string.h>

const bool SD3078_F32K_RESET_ENABLE = false;

enum {
    SD3078_ADDR7 = 0x32,  // 7-bit address
};

enum {
    REG_TIME = 0x00,

    REG_CTR1 = 0x0f,
    REG_CTR2 = 0x10,
    REG_CTR3 = 0x11,
    REG_TEMP = 0x16,
    REG_TEMP_HIS_L = 0x1e,
    REG_TEMP_HIS_H = 0x1f,
    REG_CTR5 = 0x1a,
    REG_BAT_VAL = 0x1b,
    REG_USER_RAM = 0x2c,
    USER_RAM_SIZE = 70,
    REG_CHIP_ID = 0x72,

    CTR1_WRTC2 = 0x04,
    CTR1_WRTC3 = 0x80,
    CTR1_RTCF = 0x01,  // all power lost, cleared by any valid write
    CTR1_PMF = 0x02,  // Vdd=0, Vbat=1
    CTR1_BLF = 0x08,  // Vbat < 2.2v
    CTR1_OSF = 0x40,  // oscillation stopped recently

    CTR2_WRTC1 = 0x80,

    CTR3_F32K = 0x40,
};

enum {
    CTR1_VAL = 0x00,
    CTR2_VAL = 0x00,
    CTR3_VAL = 0x00,
};

static void write_enable() {
    // write 1 to CTR2_WRTC1, write 1 to CTR1_WRTC2 CTR1_WRTC3
    uint8_t ctr1 = CTR1_VAL;
    uint8_t ctr2 = CTR2_VAL;
    i2c_write(SD3078_ADDR7, (uint8_t[]){REG_CTR2, ctr2 | CTR2_WRTC1}, 2);
    i2c_write(SD3078_ADDR7, (uint8_t[]){REG_CTR1, ctr1 | (CTR1_WRTC2 | CTR1_WRTC3)}, 2);
}

static void write_disable() {
    // write 0 to CTR1_WRTC2 CTR1_WRTC3, write 0 to CTR2_WRTC1
    uint8_t ctr1 = CTR1_VAL;
    uint8_t ctr2 = CTR2_VAL;
    // CTR1, CTR2 is adjacent, can write in one transaction
    i2c_write(SD3078_ADDR7, (uint8_t[]){REG_CTR1, ctr1 & ~(CTR1_WRTC2 | CTR1_WRTC3), ctr2 & ~CTR2_WRTC1}, 3);
}

uint8_t bcd_to_int(uint8_t bcd) {
    return ((bcd >> 4) * 10) + (bcd & 0x0f);
}

uint8_t int_to_bcd(uint8_t val) {
    return ((val / 10) << 4) | (val % 10);
}

void sd3078_time_to_bytes(struct RtcTime time, uint8_t *out_data, uint8_t out_data_length) {
    if (out_data_length < SD3078_TIME_SIZE) {
        return;
    }
    out_data[0] = int_to_bcd(time.second);
    out_data[1] = int_to_bcd(time.minute);
    // only support 24-hour mode for now
    uint8_t hour_24_mode_bit = 0x80;
    out_data[2] = int_to_bcd(time.hour) | hour_24_mode_bit;
    out_data[3] = int_to_bcd(time.weekday);
    out_data[4] = int_to_bcd(time.day);
    out_data[5] = int_to_bcd(time.month);
    out_data[6] = int_to_bcd(time.year % 100);
}

struct RtcTime sd3078_bytes_to_time(uint8_t *data, uint8_t data_length) {
    struct RtcTime time = {0};
    if (data_length < SD3078_TIME_SIZE) {
        return time;
    }
    time.second = bcd_to_int(data[0]);
    time.minute = bcd_to_int(data[1]);
    uint8_t hour_byte = data[2];
    if (hour_byte & 0x80) {
        // 24-hour mode
        time.hour = bcd_to_int(hour_byte & 0x3f);
    } else {
        // 12-hour mode with AM/PM bit
        uint8_t hour = bcd_to_int(hour_byte & 0x1f);
        if (hour_byte & 0x20) {
            // PM
            if (hour != 12) {
                hour += 12;
            }
        } else {
            // AM
            if (hour == 12) {
                hour = 0;
            }
        }
        time.hour = hour;
    }
    time.weekday = bcd_to_int(data[3]);
    time.day = bcd_to_int(data[4]);
    time.month = bcd_to_int(data[5]);
    time.year = 2000 + bcd_to_int(data[6]);  // assume year is 2000+
    return time;
}

void set_f32k_enable(bool is_enable) {
    uint8_t ctr3 = 0x00;
    if (is_enable) {
        ctr3 &= ~CTR3_F32K;
    }
    else {
        ctr3 |= CTR3_F32K;
    }
    write_enable();
    i2c_write(SD3078_ADDR7, (uint8_t[]){REG_CTR3, ctr3}, 2);
    write_disable();
}

void sd3078_reset() {
    struct RtcTime reset_time = {0, 0, 8, 1, 1, 1, 5};  // reset to 2000-01-01 08:00:00, weekday=5 (Saturday)
    uint8_t reg_time_bytes[1 + SD3078_TIME_SIZE] = {0};
    reg_time_bytes[0] = REG_TIME;
    sd3078_time_to_bytes(reset_time, reg_time_bytes + 1, SD3078_TIME_SIZE);
    write_enable();
    i2c_write(SD3078_ADDR7, reg_time_bytes, 1 + SD3078_TIME_SIZE);
    write_disable();

    set_f32k_enable(SD3078_F32K_RESET_ENABLE);
}

void sd3078_clear_user_ram() {
    uint8_t memory_buffer[SD3078_USER_RAM_SIZE] = {0};
    sd3078_write_user_ram(0, memory_buffer, sizeof(memory_buffer));
}

void rtc_time_to_string(struct RtcTime time, char *out_str, uint8_t out_str_length) {
    if (out_str_length < RTC_TIME_STRING_SIZE) {
        return;
    }
    snprintf(out_str, out_str_length, "%04d-%02d-%02d %02d:%02d:%02d", time.year, time.month, time.day, time.hour, time.minute, time.second);
}

bool sd3078_init() {
    bool ack = i2c_check_addr_ack(SD3078_ADDR7);
    if (!ack) {
        return false;
    }

    // check RTCF reset
    uint8_t ctr1 = 0;
    i2c_write_read(SD3078_ADDR7, (uint8_t[]){REG_CTR1}, 1, &ctr1, 1);
    if (ctr1 & CTR1_RTCF) {
        // RTCF is set, reset chip
        sd3078_reset();
        sd3078_clear_user_ram();
    }

    return true;
}

int g_i2c_err = 0;
struct RtcTime sd3078_read_time() {
    uint8_t time_bytes[SD3078_TIME_SIZE] = {0};
    int result = i2c_write_read(SD3078_ADDR7, (uint8_t[]){REG_TIME}, 1, time_bytes, SD3078_TIME_SIZE);
    if (result < 0) {
        g_i2c_err = result;
    }
    return sd3078_bytes_to_time(time_bytes, SD3078_TIME_SIZE);
}

void sd3078_write_time(struct RtcTime time) {
    uint8_t reg_time_bytes[1 + SD3078_TIME_SIZE] = {0};
    reg_time_bytes[0] = REG_TIME;
    sd3078_time_to_bytes(time, reg_time_bytes + 1, SD3078_TIME_SIZE);
    write_enable();
    i2c_write(SD3078_ADDR7, reg_time_bytes, 1 + SD3078_TIME_SIZE);
    write_disable();
}

bool sd3078_write_user_ram(uint8_t start_index, uint8_t *data, uint8_t data_length) {
    if (start_index + data_length > USER_RAM_SIZE) {
        return false;
    }
    // unfortunate copy to a local buffer, but we need to send the register address first
    uint8_t reg_user_ram_bytes[1 + USER_RAM_SIZE] = {0};
    reg_user_ram_bytes[0] = REG_USER_RAM + start_index;
    for (uint8_t i = 0; i < data_length; i++) {
        reg_user_ram_bytes[1 + i] = data[i];
    }
    write_enable();
    i2c_write(SD3078_ADDR7, reg_user_ram_bytes, 1 + data_length);
    write_disable();
    return true;
}

bool sd3078_read_user_ram(uint8_t start_index, uint8_t *out_data, uint8_t out_data_length) {
    if (start_index + out_data_length > USER_RAM_SIZE) {
        return false;
    }
    uint8_t reg_start = REG_USER_RAM + start_index;
    i2c_write_read(SD3078_ADDR7, &reg_start, 1, out_data, out_data_length);
    return true;
}

bool sd3078_set_f32k_enable(bool enable) {
    uint8_t ctr3 = CTR3_VAL;
    if (enable) {
        // set to 0 to enable 32kHz output, default is 0
        ctr3 &= ~CTR3_F32K;
    } else {
        ctr3 |= CTR3_F32K;
    }
    write_enable();
    i2c_write(SD3078_ADDR7, (uint8_t[]){REG_CTR3, ctr3}, 2);
    write_disable();
    return true;
}

bool sd3078_read_chip_id(uint8_t *out_chip_id, uint8_t chip_id_length) {
    if (chip_id_length < SD3078_CHIP_ID_SIZE) {
        return false;
    }
    i2c_write_read(SD3078_ADDR7, (uint8_t[]){REG_CHIP_ID}, 1, out_chip_id, SD3078_CHIP_ID_SIZE);
    return true;
}

int8_t sd3078_read_temperature() {
    int8_t temp_byte = 0;
    i2c_write_read(SD3078_ADDR7, (uint8_t[]){REG_TEMP}, 1, (uint8_t*)&temp_byte, 1);
    return temp_byte;
}

uint16_t sd3078_read_battery_voltage() {
    uint8_t ctr5 = 0;
    i2c_write_read(SD3078_ADDR7, (uint8_t[]){REG_CTR5}, 1, &ctr5, 1);
    uint8_t voltage_reg = 0;
    i2c_write_read(SD3078_ADDR7, (uint8_t[]){REG_BAT_VAL}, 1, &voltage_reg, 1);
    uint16_t voltage = voltage_reg;
    if (ctr5 & 0x80) {
        voltage += 1 << 8;
    }
    return voltage;
}
