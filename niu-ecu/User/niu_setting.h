#ifndef NIU_SETTING_H_
#define NIU_SETTING_H_

#include <stdint.h>
#include <stdbool.h>


struct OverrideDisplayInfo {
    bool active;
    uint8_t setting_id;
    int32_t setting_value;
};

void niu_setting_init();


void niu_setting_update(uint8_t gear, bool parking, int32_t signed_speed, struct OverrideDisplayInfo *out_override_display_info);

uint8_t read_speed_multiplier();

uint8_t read_voltage_coeff();

void coeff_to_fraction(uint8_t coeff, uint32_t *out_numerator, uint32_t *out_denominator);

#endif
