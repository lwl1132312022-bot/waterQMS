#ifndef ADC_HELPER_H
#define ADC_HELPER_H

#include "main.h"
#include <stdint.h>

uint16_t AdcHelper_TrimmedMean(uint16_t *buf, int len, float trim_ratio);
float AdcHelper_ReadVoltage(ADC_HandleTypeDef *hadc, uint8_t read_times, float trim_ratio, uint8_t *err_flag);

#endif
