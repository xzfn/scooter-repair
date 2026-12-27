#ifndef RTC_SD3078_H_
#define RTC_SD3078_H_

#include <stdint.h>
#include <stdbool.h>

struct RtcTime {
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t day;
    uint8_t month;
    uint16_t year;
    uint8_t weekday;  // 0-6, 0=Sunday, 1=Monday, ..., 6=Saturday
};

enum {
    SD3078_TIME_SIZE = 7,  // 7 bytes for time data
    SD3078_CHIP_ID_SIZE = 8,  // 8 bytes for chip ID
    SD3078_USER_RAM_SIZE = 70,  // 70 bytes for user RAM
    RTC_TIME_STRING_SIZE = 20,  // "YYYY-MM-DD HH:MM:SS" + null terminator
};

bool sd3078_init();

// data is 7 bytes: second, minute, hour, weekday, day, month, year
struct RtcTime sd3078_bytes_to_time(uint8_t *data, uint8_t data_length);

void sd3078_time_to_bytes(struct RtcTime time, uint8_t *out_data, uint8_t out_data_length);

struct RtcTime sd3078_read_time();

void sd3078_write_time(struct RtcTime time);

bool sd3078_write_user_ram(uint8_t start_index, uint8_t *data, uint8_t data_length);

bool sd3078_read_user_ram(uint8_t start_index, uint8_t *out_data, uint8_t out_data_length);

bool sd3078_set_f32k_enable(bool enable);

bool sd3078_read_chip_id(uint8_t *out_chip_id, uint8_t chip_id_length);

int8_t sd3078_read_temperature();

uint16_t sd3078_read_battery_voltage();


void rtc_time_to_string(struct RtcTime time, char *out_str, uint8_t out_str_length);

#endif
