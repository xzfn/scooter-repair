#ifndef BUTTONS_UTIL_H_
#define BUTTONS_UTIL_H_

#include <stdint.h>
#include <stdbool.h>

#define DEBOUNCE_METHOD_NONE 0
#define DEBOUNCE_METHOD_TIME 1
#define DEBOUNCE_METHOD_COUNTS 2

#define DEBOUNCE_METHOD DEBOUNCE_METHOD_COUNTS

enum {
    DEBOUNCE_TIME = 50,
    DEBOUNCE_COUNTS = 3
};

typedef uint8_t buttons_t;

// 1 is button down
void buttons_update(buttons_t current);

// current key state
bool buttons_get_key(uint8_t index);

// key down event
bool buttons_get_key_down(uint8_t index);

// key up event
bool buttons_get_key_up(uint8_t index);


#endif
