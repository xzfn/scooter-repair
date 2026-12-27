#ifndef SETTING_UTIL_H_
#define SETTING_UTIL_H_

#include <stdint.h>
#include <stdbool.h>

enum SettingOp {
    SETTING_ENTER = 0,
    SETTING_LEAVE = 1,
    SETTING_CHANGE = 2,
};

struct Setting {
    int id;
    int32_t value;
    int32_t min;
    int32_t max;
    int32_t step;
    bool readonly;
    bool touched;
};

typedef void (*setting_callback_t)(struct Setting *setting, enum SettingOp op, int32_t param);


void init_settings(struct Setting *settings, int count, setting_callback_t on_setting);

void input_setting_begin();

void input_setting_end();

void input_setting_next();

void input_setting_prev();

void input_setting_change(int32_t delta);

bool is_settings_active();

struct Setting* get_current_setting();


#endif
