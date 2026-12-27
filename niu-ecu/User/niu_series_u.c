
#include "niu_series_u.h"

#include "niu_controller.h"
#include "rs485.h"
#include "global_data.h"
#include "user_common.h"
#include "adc_util.h"
#include "global_devices.h"
#include "rtc_sd3078.h"
#include "memory_util.h"

#include "niu_setting.h"
#include "setting_util.h"
#include "niu_bms_const.h"


bool g_foc_unlocked = false;
bool g_bms_ok = false;

uint64_t g_mileage_mm = 0;
uint32_t g_last_time = 0;
uint32_t g_vdd_voltage_mv = 0;

struct StaticBMSInfo g_static_bms_info = {0};


const struct PayloadFOCUnlockRequest PayloadFOCUnlockRequestDefault = {
    0x03
};

const struct PayloadFOCUnlock2Request PayloadFOCUnlock2RequestDefault = {
    0x73, 0x80
};

const struct PayloadFOCInfoRequest PayloadFOCInfoRequestDefault = {
    0x05, 0x08
};

const struct PayloadBMSInfoRequest PayloadBMSInfoRequestDefault = {
    0x2D, 0x0F
};


enum {
    NIU_RUNTIME_START = 4,
    SPEED_NUMERATOR = 12,
    SPEED_DENOMINATOR = 25,
};


int transact_foc_unlock(struct PayloadFOCUnlockResponse *p_response) {

    int out_payload_length = transact_frame(
        DEVICE_FOC, FOC_Unlock_Operation, (uint8_t*)&PayloadFOCUnlockRequestDefault, sizeof(PayloadFOCUnlockRequestDefault),
        (uint8_t*)p_response, sizeof(*p_response)
    );
    if (out_payload_length <= 0) {
        return out_payload_length;
    }
    if (out_payload_length != sizeof(*p_response)) {
        return -10;
    }

    return 1;  // success
}

int transact_foc_unlock2(const struct PayloadFOCUnlock2Request *p_request) {
    struct PayloadFOCUnlock2Response response = {0};

    int out_payload_length = transact_frame(
        DEVICE_FOC, FOC_Unlock2_Operation, (uint8_t*)p_request, sizeof(*p_request),
        (uint8_t*)&response, sizeof(response)
    );
    if (out_payload_length <= 0) {
        return out_payload_length;
    }
    if (out_payload_length != sizeof(response)) {
        return -10;
    }

    return 1;  // success
}

int transact_foc_info(struct PayloadFOCInfoResponse *p_response) {

    int out_payload_length = transact_frame(
        DEVICE_FOC, FOC_Info_Operation, (uint8_t*)&PayloadFOCInfoRequestDefault, sizeof(PayloadFOCInfoRequestDefault),
        (uint8_t*)p_response, sizeof(*p_response)
    );
    if (out_payload_length <= 0) {
        return out_payload_length;
    }
    if (out_payload_length != sizeof(*p_response)) {
        return -10;
    }

    return 1;  // success
}


int transact_bms_info(struct PayloadBMSInfoResponse *p_response) {

    int out_payload_length = transact_frame(
        DEVICE_BMS, BMS_Info_Operation, (uint8_t*)&PayloadBMSInfoRequestDefault, sizeof(PayloadBMSInfoRequestDefault),
        (uint8_t*)p_response, sizeof(*p_response)
    );
    if (out_payload_length <= 0) {
        return out_payload_length;
    }
    if (out_payload_length != sizeof(*p_response)) {
        return -10;
    }

    return 1;  // success
}


int transact_bms_state(uint8_t *bms_state, uint8_t bms_state_length) {
    if (!g_bms_ok) {
        return -1;
    }
    const uint8_t niu_bms_state_length = 100;
    struct PayloadBMSInfoRequest request = {0};
    request.req_0 = 0x00;
    request.req_1 = niu_bms_state_length;
    int out_payload_length = transact_frame(
        DEVICE_BMS, BMS_Info_Operation, (uint8_t*)&request, sizeof(request),
        (uint8_t*)bms_state, bms_state_length
    );
    if (out_payload_length <= 0) {
        return out_payload_length;
    }
    if (out_payload_length != bms_state_length) {
        return -10;
    }

    return 1;  // success
}


int transact_dash_display(struct PayloadDashDisplayRequest *p_request) {
    struct PayloadDashDisplayResponse response = {0};

    int out_payload_length = transact_frame(
        DEVICE_DASH, Dash_Display_Operation, (uint8_t*)p_request, sizeof(*p_request),
        (uint8_t*)&response, sizeof(response)
    );
    if (out_payload_length <= 0) {
        return out_payload_length;
    }
    if (out_payload_length != sizeof(response)) {
        return -10;
    }

    return 1;  // success
}

int niu_try_unlock(uint8_t try_times, uint32_t retry_duration) {
    int result = 0;
    bool unlock1_success = false;

    struct PayloadFOCUnlockResponse response = {0};

    for (uint8_t i = 0; i < try_times; ++i) {
        result = transact_foc_unlock(&response);
        if (result > 0) {
            unlock1_success = true;
            break;
        }
        delay_ms(retry_duration);
    }

    if (!unlock1_success) {
        return -1;
    }

    uint16_t serial_number_crc16 = calc_serial_number_crc16(response.serial_number, sizeof(response.serial_number));
    struct PayloadFOCUnlock2Request request = {0};
    request.crc16_0 = (serial_number_crc16 >> 8) & 0xFF;
    request.crcl6_1 = serial_number_crc16 & 0xFF;

    delay_ms(100);  // NOTE this delay is needed! Otherwise the following unlock2 receives no response from foc.

    result = transact_foc_unlock2(&request);
    if (result > 0) {
        g_foc_unlocked = true;
        return 1;
    }
    return -2;
}


void niu_start() {

    niu_try_unlock(6, 500);

    int result = 0;
    struct PayloadBMSInfoResponse bms_response = {0};
    result = transact_bms_info(&bms_response);
    if (result > 0) {
        g_bms_ok = true;
    }

    g_last_time = get_ms();
}


void niu_update() {
    struct PayloadFOCInfoResponse foc_response = {0};
    struct PayloadBMSInfoResponse bms_response = {0};

    bool foc_info_ok = false;
    bool bms_info_ok = false;
    int result = 0;

    uint32_t now = get_ms();
    uint32_t delta_time_ms = now - g_last_time;
    g_last_time = now;

    if (!g_foc_unlocked) {
        niu_try_unlock(1, 0);
    }
    else {
        result = transact_foc_info(&foc_response);
        if (result > 0) {
            foc_info_ok = true;
        }
    }

    if (g_bms_ok) {
        result = transact_bms_info(&bms_response);
        if (result > 0) {
            bms_info_ok = true;
        }
    }

    struct PayloadDashDisplayRequest dash_request = {0};

    // build dash display request
    uint8_t foc_speed = 0;
    uint8_t gear = 0;
    bool parking = false;
    int8_t signed_foc_speed = 0;

    if (foc_info_ok) {
        // speed
        signed_foc_speed = (int8_t)foc_response.speed;
        if (signed_foc_speed >= 0) {
            foc_speed = signed_foc_speed;
        }
        else {
            foc_speed = 0;
        }

        int8_t signed_speed = signed_foc_speed * SPEED_NUMERATOR * read_speed_multiplier() / SPEED_DENOMINATOR / 100;
        dash_request.speed = signed_speed >= 0 ? signed_speed : 0;
        // drive mode
        if (foc_response.flag_0 & FOC_INFO_FLAG_0_DRIVE_MODE_1) {
            dash_request.drive_mode = 1;
            gear = 1;
        }
        else if (foc_response.flag_0 & FOC_INFO_FLAG_0_DRIVE_MODE_2) {
            dash_request.drive_mode = 2;
            gear = 2;
        }
        // parking led
        if (foc_response.flag_1 & FOC_INFO_FLAG_1_PARKING) {
            dash_request.flags_0 |= DASH_FLAG_0_PARKING_LED;
            parking = true;
        }
        // energy recovery icon
        if (foc_response.flag_1 & FOC_INFO_FLAG_1_ENERGY_RECOVERY) {
            dash_request.flags_0 |= DASH_FLAG_0_ENERGY_RECOVERY_ICON;
        }
        // TODO cruising icon
    }
    else {
        dash_request.speed = 0;
        dash_request.flags_0 |= DASH_FLAG_0_SHOW_ERROR_CODE;
        dash_request.error_code = 190;  // FOC communication error
    }

    if (bms_info_ok) {
        // battery soc percent
        dash_request.soc_percent = bms_response.soc_percent;
    }
    else {
        // use adc
        uint32_t voltage_mv = measure_voltage_mv(0);
        dash_request.soc_percent = (uint8_t)(voltage_mv / 1000);
    }

    // mileage
    g_mileage_mm += (uint32_t)foc_speed * SPEED_NUMERATOR * read_speed_multiplier()  * delta_time_ms * 10 / 36 / SPEED_DENOMINATOR / 100;  // (foc_speed * 12 / 25) km/h / 3.6 * dt
    uint32_t mileage_m = g_mileage_mm / 1000;
    uint32_t mileage_km = mileage_m / 1000;
    dash_request.mileage_0 = mileage_km & 0xff;
    dash_request.mileage_1 = (mileage_km >> 8) & 0xff;
    dash_request.mileage_2 = (mileage_km >> 16) & 0xff;

    // time
    if (g_has_sd3078) {
        struct RtcTime time = sd3078_read_time();
        dash_request.time_hour = time.hour;
        dash_request.time_minute = time.minute;
    }
    else {
        uint32_t seconds = get_ms() / 1000;
        uint32_t minutes = seconds / 60 + 1;
        dash_request.time_hour = minutes / 60;
        dash_request.time_minute = minutes % 60;
    }

    // setting
    struct OverrideDisplayInfo override_display_info = {0};
    niu_setting_update(gear, parking, signed_foc_speed, &override_display_info);
    if (override_display_info.active) {
        // setting is active. override display info
        // setting id as error code
        dash_request.flags_0 |= DASH_FLAG_0_SHOW_ERROR_CODE;
        dash_request.error_code = override_display_info.setting_id;
        // setting value as mileage
        dash_request.mileage_0 = override_display_info.setting_value & 0xff;
        dash_request.mileage_1 = (override_display_info.setting_value >> 8) & 0xff;
        dash_request.mileage_2 = (override_display_info.setting_value >> 16) & 0xff;
    }

    result = transact_dash_display(&dash_request);
    if (result > 0) {
        // dash display ok
    }

    // save mileage to memory every 1 minute or mileage changed by 1 km
    static uint32_t last_mileage_save_km = 0;
    static uint32_t last_mileage_save_time = 0;
    if (mileage_km - last_mileage_save_km >= 1 || now - last_mileage_save_time >= 60000) {
        last_mileage_save_km = mileage_km;
        last_mileage_save_time = now;
        save_niu_mileage();
    }
}

void init_niu_runtime_data() {
    if (!g_has_sd3078) {
        return;
    }
    uint32_t mileage_m = 0;
    bool success = false;

    success = memory_read(NIU_RUNTIME_START, (uint8_t *)&mileage_m, 4);
    if (!success) {
        mileage_m = 8000000;  // default mileage
        memory_write(NIU_RUNTIME_START, (uint8_t*)&mileage_m, 4);
    }

    uint64_t mileage_mm = (uint64_t)mileage_m * 1000;  // convert to millimeters. CAUTION overflow if use uint32_t
    // write to runtime mileage variable
    g_mileage_mm = mileage_mm;

    // read VDD voltage
    uint32_t adc_vref_val_10 = 0;
    for (uint8_t i = 0; i < 10; ++i) {
        adc_vref_val_10 += adc_measure_vref();
    }
    // VDD = 1.2 * 1023 / ADCvref
    g_vdd_voltage_mv = 1227600 * 10 / adc_vref_val_10;
}

void save_niu_mileage() {
    if (!g_has_sd3078) {
        return;
    }
    uint32_t mileage_m = g_mileage_mm / 1000;
    memory_write(NIU_RUNTIME_START, (uint8_t*)&mileage_m, 4);
}

uint32_t read_niu_mileage() {
    uint32_t mileage_km = g_mileage_mm / 1000000;
    return mileage_km;
}

void write_niu_mileage(uint32_t mileage) {
    g_mileage_mm = (uint64_t)mileage * 1000000;
    save_niu_mileage();
}

uint32_t measure_voltage_mv(uint8_t coeff) {
    uint32_t adc_val = (uint32_t)adc_measure();
    if (coeff == 0) {
        coeff = read_voltage_coeff();
    }
    uint32_t fraction_numerator = 0, fraction_denominator = 0;
    coeff_to_fraction(coeff, &fraction_numerator, &fraction_denominator);
    // voltage divider resistor values
    const uint32_t divider_r1 = 1000000;
    const uint32_t divider_r2 = 51000;
    uint32_t divider_value = (divider_r1 + divider_r2) / divider_r2;
    // pin voltage
    uint32_t pin_voltage_mv = g_vdd_voltage_mv * adc_val / 1023;
    // battery voltage
    uint32_t voltage_mv = pin_voltage_mv * divider_value * fraction_numerator / fraction_denominator;
    if (voltage_mv > 100000) {
        voltage_mv = 100000;
    }
    if (voltage_mv < 1000) {
        voltage_mv = 1000;
    }
    return voltage_mv;
}

void refresh_static_bms_info() {
    if (!g_bms_ok) {
        return;
    }
    if (g_static_bms_info.valid) {
        return;
    }

    uint8_t bms_state[BMS_STATE_LENGTH];
    int result = transact_bms_state(bms_state, sizeof(bms_state));
    if (result < 0) {
        return;
    }

    uint16_t cycles = ((uint16_t)bms_state[INDEX_CYCLES_0] << 8) | bms_state[INDEX_CYCLES_1];

    uint16_t cell_min_voltage = 5000;
    uint16_t cell_max_voltage = 0;
    for (uint8_t i = 0; i < 20; ++i) {
        uint8_t offset = i * 2;
        uint16_t voltage = ((uint16_t)bms_state[INDEX_CELL_1_VOLTAGE_0 + offset] << 8) | bms_state[INDEX_CELL_1_VOLTAGE_1 + offset];
        if (voltage != 0) {
            if (voltage < cell_min_voltage) {
                cell_min_voltage = voltage;
            }
            if (voltage > cell_max_voltage) {
                cell_max_voltage = voltage;
            }
        }
    }

    g_static_bms_info.cycles = cycles;
    g_static_bms_info.cell_min_voltage = cell_min_voltage;
    g_static_bms_info.cell_max_voltage = cell_max_voltage;
    g_static_bms_info.valid = true;
}

void niu_main() {
    init_niu_runtime_data();
    niu_setting_init();

    niu_start();

    while (1) {
        uint32_t t_begin = get_ms();
        niu_update();
        uint32_t t_end = get_ms();

        if (t_end - t_begin < 200) {
            delay_ms(200 - (t_end - t_begin));
        }
    }
}
