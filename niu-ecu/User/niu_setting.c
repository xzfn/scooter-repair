#include "niu_setting.h"
#include "setting_util.h"
#include "user_common.h"
#include "niu_series_u.h"
#include "rtc_sd3078.h"
#include "flash_util.h"
#include "niu_series_u.h"

#include <string.h>


enum {
    SETTING_BEGIN_END_GEAR_INTERVAL = 1000,
    SETTING_BEGIN_END_GEAR_COUNT = 6,
    SETTING_CHANGE_INTERVAL = 700,
    SETTING_CHANGE_DIVIDER = 3,
    SETTING_RESET_PARKING_INTERVAL = 1000,
    SETTING_RESET_PARKING_COUNT = 20,
};

enum {
    SETTING_ID_TIME_MINUTE = 1,
    SETTING_ID_TIME_HOUR,
    SETTING_ID_SPEED_MULTIPLIER,
    SETTING_ID_MILEAGE,
    SETTING_ID_BATTERY_CYCLES,
    SETTING_ID_CELL_VOLTAGE_MIN,
    SETTING_ID_CELL_VOLTAGE_MAX,
    SETTING_ID_VOLTAGE_MULTIPLIER,
};

struct Setting niu_settings[] = {
    {SETTING_ID_TIME_MINUTE, 0, 0, 59, 1, false, false},
    {SETTING_ID_TIME_HOUR, 0, 0, 23, 1, false, false},
    {SETTING_ID_SPEED_MULTIPLIER, 100, 1, 255, 1, false, false},
    {SETTING_ID_MILEAGE, 0, 0, 0x7fffffff, 1000, false, false},
    {SETTING_ID_BATTERY_CYCLES, 0, 0, 0xffff, 1, true, false},
    {SETTING_ID_CELL_VOLTAGE_MIN, 0, 0, 5000, 1, true, false},
    {SETTING_ID_CELL_VOLTAGE_MAX, 0, 0, 5000, 1, true, false},
    {SETTING_ID_VOLTAGE_MULTIPLIER, 100, 1, 255, 1, false, false},
};


uint8_t read_speed_multiplier() {
    uint8_t data0 = 0, data1 = 0;
    flash_read_option_bytes_data(&data0, &data1);
    if (data0 == 0) {
        data0 = 100;
    }
    return data0;
}

void write_speed_multiplier(uint8_t val) {
    uint8_t data0 = 0, data1 = 0;
    flash_read_option_bytes_data(&data0, &data1);
    data0 = val;
    flash_write_option_bytes_data(data0, data1);
}

uint8_t read_voltage_coeff() {
    uint8_t data0 = 0, data1 = 0;
    flash_read_option_bytes_data(&data0, &data1);
    if (data1 == 0) {
        data1 = 128;
    }
    return data1;
}

void coeff_to_fraction(uint8_t coeff, uint32_t *out_numerator, uint32_t *out_denominator) {
    // [0, 255] to [-128, 127]
    int32_t diff = (int32_t)coeff - 128;
    // [87.2%, 112.8%]
    int32_t multiplier = 1000 + diff;

    *out_numerator = multiplier;
    *out_denominator = 1000;
}

void write_voltage_coeff(uint8_t val) {
    uint8_t data0 = 0, data1 = 0;
    flash_read_option_bytes_data(&data0, &data1);
    data1 = val;
    flash_write_option_bytes_data(data0, data1);
}


void on_niu_setting_msg(struct Setting *setting, enum SettingOp op, int32_t param) {
    // assume write setting on every change is expensive
    // here we only read when setting entered, only write when setting leaved and is touched
    switch (op) {
    case SETTING_ENTER:
        // read value from device and write to setting->value
        if (setting->id == SETTING_ID_SPEED_MULTIPLIER) {
            setting->value = read_speed_multiplier();
        }
        else if (setting->id == SETTING_ID_TIME_MINUTE) {
            struct RtcTime time = sd3078_read_time();
            setting->value = time.minute;
        }
        else if (setting->id == SETTING_ID_TIME_HOUR) {
            struct RtcTime time = sd3078_read_time();
            setting->value = time.hour;
        }
        else if (setting->id == SETTING_ID_MILEAGE) {
            setting->value = read_niu_mileage();
        }
        else if (setting->id == SETTING_ID_BATTERY_CYCLES) {
            refresh_static_bms_info();
            setting->value = g_static_bms_info.cycles;
        }
        else if (setting->id == SETTING_ID_CELL_VOLTAGE_MIN) {
            refresh_static_bms_info();
            setting->value = g_static_bms_info.cell_min_voltage;
        }
        else if (setting->id == SETTING_ID_CELL_VOLTAGE_MAX) {
            refresh_static_bms_info();
            setting->value = g_static_bms_info.cell_max_voltage;
        }
        else if (setting->id == SETTING_ID_VOLTAGE_MULTIPLIER) {
            setting->value = read_voltage_coeff();
        }
        break;
    case SETTING_LEAVE:
        // write final setting->value to device
        if (setting->touched) {
            if (setting->id == SETTING_ID_SPEED_MULTIPLIER) {
                write_speed_multiplier(setting->value);
            }
            else if (setting->id == SETTING_ID_TIME_MINUTE) {
                struct RtcTime time = sd3078_read_time();
                time.minute = setting->value;
                sd3078_write_time(time);
            }
            else if (setting->id == SETTING_ID_TIME_HOUR) {
                struct RtcTime time = sd3078_read_time();
                time.hour = setting->value;
                sd3078_write_time(time);
            }
            else if (setting->id == SETTING_ID_MILEAGE) {
                write_niu_mileage(setting->value);
            }
            else if (setting->id == SETTING_ID_VOLTAGE_MULTIPLIER) {
                write_voltage_coeff(setting->value);
            }
        }
        break;
    case SETTING_CHANGE:
        // current setting's value changed to setting->value
        break;
    default:
        break;
    }

}

void hard_reset_time() {
    struct RtcTime time = sd3078_read_time();
    time.hour = 8;
    time.minute = 0;
    sd3078_write_time(time);
}

void niu_setting_init() {
    init_settings(niu_settings, sizeof(niu_settings) / sizeof(struct Setting), &on_niu_setting_msg);

}


extern uint32_t get_ms();

struct AdapterInternals {
    uint32_t last_gear_change_time;
    uint8_t last_gear;
    uint32_t gear_change_count;
    uint32_t last_setting_change_time;
    bool last_parking;
    uint32_t last_parking_change_time;
    uint32_t parking_change_count;
    bool is_in_settings;
} g_adapter_internals;


void niu_setting_update(uint8_t gear, bool parking, int32_t signed_speed, struct OverrideDisplayInfo *out_override_display_info) {
    // consecutive fast gear change -> begin or end setting mode
    // gear in 1 and toggle parking -> prev setting
    // gear in 2 and toggle parking -> next setting
    // gear in 1 and move forward -> change setting value -
    // gear in 2 and move forward -> change setting value +
    // prolonged consecutive parking change -> hard reset time

    uint32_t now = get_ms();
    uint8_t last_gear = g_adapter_internals.last_gear;
    if (gear != last_gear) {
        g_adapter_internals.last_gear = gear;
        // gear changed
        if (signed_speed == 0) {
            uint32_t last_gear_change_time = g_adapter_internals.last_gear_change_time;
            g_adapter_internals.last_gear_change_time = now;
            if (now - last_gear_change_time < SETTING_BEGIN_END_GEAR_INTERVAL) {
                // stationary, and fast gear change, accumulate
                ++g_adapter_internals.gear_change_count;
                if (g_adapter_internals.gear_change_count > SETTING_BEGIN_END_GEAR_COUNT) {
                    g_adapter_internals.gear_change_count = 0;
                    // consecutive fast gear change detected, toggle settings
                    if (!g_adapter_internals.is_in_settings) {
                        // ACTION settings begin
                        g_adapter_internals.is_in_settings = true;
                        input_setting_begin();
                    }
                    else {
                        // ACTION settings end
                        input_setting_end();
                        g_adapter_internals.is_in_settings = false;
                    }
                }
            }
            else {
                g_adapter_internals.gear_change_count = 0;
            }
        }
    }

    bool last_parking = g_adapter_internals.last_parking;
    if (parking != last_parking) {
        g_adapter_internals.last_parking = parking;
        // parking changed
        if (g_adapter_internals.is_in_settings) {
            if (gear != 1) {
                // ACTION next setting
                input_setting_next();
            }
            else {
                // ACTION prev setting
                input_setting_prev();
            }
        }
        else {
            // detect hard reset
            uint32_t last_parking_change_time = g_adapter_internals.last_parking_change_time;
            g_adapter_internals.last_parking_change_time = now;
            if (now - last_parking_change_time < SETTING_RESET_PARKING_INTERVAL) {
                ++g_adapter_internals.parking_change_count;
                if (g_adapter_internals.parking_change_count > SETTING_RESET_PARKING_COUNT) {
                    // HARD RESET
                    hard_reset_time();
                }
            }
            else {
                g_adapter_internals.parking_change_count = 0;
            }
        }
    }

    out_override_display_info->active = false;
    if (g_adapter_internals.is_in_settings) {
        if (signed_speed != 0) {
            uint32_t last_setting_change_time = g_adapter_internals.last_setting_change_time;
            if (now - last_setting_change_time > SETTING_CHANGE_INTERVAL) {
                g_adapter_internals.last_setting_change_time = now;
                // speed to delta
                int32_t speed_mag = signed_speed > 0 ? signed_speed : -signed_speed;
                int32_t speed_sign = signed_speed > 0 ? 1 : -1;
                int32_t gear_sign = gear == 1 ? -1 : 1;  // current gear as sign
                int32_t delta_mag = speed_mag / SETTING_CHANGE_DIVIDER;
                if (delta_mag == 0) {
                    delta_mag = 1;
                }
                int32_t delta = delta_mag * speed_sign * gear_sign;
                // ACTION change setting
                input_setting_change(delta);
            }
        }

        // DISPLAY override
        // override setting id and setting value in display info
        if (out_override_display_info != NULL) {
            struct Setting *setting = get_current_setting();
            if (setting) {
                out_override_display_info->setting_id = setting->id;
                if (setting->id == SETTING_ID_VOLTAGE_MULTIPLIER) {
                    // toggle between setting->value and measured voltage
                    uint32_t seconds = get_ms() / 1000;
                    if (seconds % 3 == 0) {
                        out_override_display_info->setting_value = setting->value;
                    }
                    else {
                        uint8_t realtime_coeff = setting->value;
                        uint32_t voltage_dot01v = measure_voltage_mv(realtime_coeff) / 10;
                        out_override_display_info->setting_value = voltage_dot01v;
                    }
                }
                else {
                    out_override_display_info->setting_value = setting->value;
                }
            }
            out_override_display_info->active = true;
        }
    }

}
