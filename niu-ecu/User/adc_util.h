#ifndef ADC_UTIL_H_
#define ADC_UTIL_H_

// PC4 as ADC input

#include <stdint.h>


void adc_init();

uint16_t adc_measure();

uint16_t adc_measure_vref();

uint32_t adc_calc_vdd_mv(uint16_t adc_vref_val);

#endif