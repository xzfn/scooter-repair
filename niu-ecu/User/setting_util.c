#include "setting_util.h"

#include <stdbool.h>
#include <stddef.h>  // for: NULL


struct SettingInternals {
    struct Setting* settings;
    int num_settings;
    setting_callback_t on_setting;
    bool is_active;
    int current_index;
} g_setting_internals;

void init_settings(struct Setting *settings, int num_settings, setting_callback_t on_setting) {
    g_setting_internals.settings = settings;
    g_setting_internals.num_settings = num_settings;
    g_setting_internals.on_setting = on_setting;
    g_setting_internals.is_active = false;
    g_setting_internals.current_index = 0;
}

void _call_setting_enter(int index) {
    struct Setting *setting = &g_setting_internals.settings[index];
    (g_setting_internals.on_setting)(setting, SETTING_ENTER, 0);
}

void _call_setting_leave(int index) {
    struct Setting *setting = &g_setting_internals.settings[index];
    (g_setting_internals.on_setting)(setting, SETTING_LEAVE, 0);
    if (setting->touched) {
        setting->touched = false;
    }
}

void input_setting_begin() {
    if (g_setting_internals.is_active) {
        return;
    }
    for (int i = 0; i < g_setting_internals.num_settings; ++i) {
        struct Setting *setting = &g_setting_internals.settings[i];
        setting->touched = false;
    }
    g_setting_internals.is_active = true;
    g_setting_internals.current_index = 0;
    int current_index = g_setting_internals.current_index;
    _call_setting_enter(current_index);
}

void input_setting_end() {
    if (!g_setting_internals.is_active) {
        return;
    }
    int current_index = g_setting_internals.current_index;
    _call_setting_leave(current_index);
    g_setting_internals.is_active = false;
}

void input_setting_next() {
    if (!g_setting_internals.is_active) {
        return;
    }
    int current_index = g_setting_internals.current_index;
    int next_index = (current_index + 1) % g_setting_internals.num_settings;
    _call_setting_leave(current_index);
    g_setting_internals.current_index = next_index;
    _call_setting_enter(next_index);
}

void input_setting_prev() {
    if (!g_setting_internals.is_active) {
        return;
    }
    int current_index = g_setting_internals.current_index;
    int next_index = (current_index - 1 + g_setting_internals.num_settings) % g_setting_internals.num_settings;
    _call_setting_leave(current_index);
    g_setting_internals.current_index = next_index;
    _call_setting_enter(next_index);
}

void input_setting_change(int32_t delta) {
    if (!g_setting_internals.is_active) {
        return;
    }
    int current_index = g_setting_internals.current_index;
    struct Setting *setting = &g_setting_internals.settings[current_index];
    if (setting->readonly) {
        return;
    }
    setting->touched = true;
    setting->value += delta * setting->step;
    if (setting->value < setting->min) {
        setting->value = setting->min;
    }
    if (setting->value > setting->max) {
        setting->value = setting->max;
    }
    (g_setting_internals.on_setting)(setting, SETTING_CHANGE, delta);
}

struct Setting* get_current_setting() {
    if (!g_setting_internals.is_active) {
        return NULL;
    }
    int current_index = g_setting_internals.current_index;
    return &g_setting_internals.settings[current_index];
}

bool is_settings_active() {
    return g_setting_internals.is_active;
}
