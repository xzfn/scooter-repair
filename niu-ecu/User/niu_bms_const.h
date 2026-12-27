#ifndef NIU_BMS_CONST_H_
#define NIU_BMS_CONST_H_

enum {
    BMS_STATE_LENGTH = 100,
};

enum {
    INDEX_CYCLES_0 = 0x2B,
    INDEX_CYCLES_1 = 0x2C,  // 2 bytes, big endian
    INDEX_VOLTAGE_0 = 0x2D,
    INDEX_VOLTAGE_1 = 0x2E,  // 2 bytes, big endian, unit: 0.1V
    INDEX_CURRENT = 0x32,
    INDEX_SOC_PERCENT = 0x33,
    INDEX_TEMPERATURE_0 = 0x37,
    INDEX_TEMPERATURE_1 = 0x38,
    INDEX_TEMPERATURE_2 = 0x39,
    INDEX_TEMPERATURE_3 = 0x3A,
    INDEX_TEMPERATURE_4 = 0x3B,
    INDEX_CELL_1_VOLTAGE_0 = 0x3C,
    INDEX_CELL_1_VOLTAGE_1 = 0x3D,  // 2 bytes, big endian, unit: mV
    INDEX_CELL_20_VOLTAGE_0 = 0x62,
    INDEX_CELL_20_VOLTAGE_1 = 0x63,
};

#endif
