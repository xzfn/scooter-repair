#include "global_devices.h"
#include "rtc_sd3078.h"

bool g_has_sd3078 = false;


void global_devices_init() {
    g_has_sd3078 = sd3078_init();
}
