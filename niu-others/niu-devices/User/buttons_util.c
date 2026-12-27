
#include "buttons_util.h"

static buttons_t s_previous = 0;
static buttons_t s_key_down = 0;
static buttons_t s_key_up = 0;

#if DEBOUNCE_METHOD == DEBOUNCE_METHOD_TIME
#include "user_common.h"  // Ensure this header provides get_ms() function
static buttons_t debounce_time(buttons_t current) {
    static buttons_t last_state = 0;
    static uint32_t last_time = 0;
    const uint32_t debounce_delay = DEBOUNCE_TIME;  // milliseconds

    uint32_t current_time = get_ms();

    if (current != last_state) {
        last_time = current_time;
        last_state = current;
    } else if ((current_time - last_time) > debounce_delay) {
        // State has been stable for debounce_delay, update the current state
        return current;
    }
    return last_state;
}
#elif DEBOUNCE_METHOD == DEBOUNCE_METHOD_COUNTS
static buttons_t debounce_counts(buttons_t current) {
    static buttons_t last_state = 0;
    static uint32_t count = 0;
    const uint32_t debounce_count = DEBOUNCE_COUNTS;  // number of stable readings required

    if (current != last_state) {
        count = 0;
        last_state = current;
    } else {
        if (count < debounce_count) {
            count++;
        }
    }

    if (count >= debounce_count) {
        return current;
    }
    return last_state;
}
#endif

static buttons_t debounce(buttons_t current) {
#if DEBOUNCE_METHOD == DEBOUNCE_METHOD_TIME
    return debounce_time(current);   
#elif DEBOUNCE_METHOD == DEBOUNCE_METHOD_COUNTS
    return debounce_counts(current);
#elif DEBOUNCE_METHOD == DEBOUNCE_METHOD_NONE
    return current;
#else
    return current;
#endif
}

void buttons_update(buttons_t current) {
    current = debounce(current);
    s_key_down = (current) & (~s_previous);
    s_key_up = (~current) & (s_previous);
    s_previous = current;
}

bool buttons_get_key(uint8_t index) {
    return (s_previous & (1 << index)) != 0;
}

bool buttons_get_key_down(uint8_t index) {
    return (s_key_down & (1 << index)) != 0;
}

bool buttons_get_key_up(uint8_t index) {
    return (s_key_up & (1 << index)) != 0;
}
