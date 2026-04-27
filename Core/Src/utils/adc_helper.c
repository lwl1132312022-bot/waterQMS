#include "utils/adc_helper.h"

#define ADCH_VREF           3.3f
#define ADCH_MAX            4095.0f
#define ADCH_MIN_VALID_RAW  10U
#define ADCH_MAX_VALID_RAW  4085U

uint16_t AdcHelper_TrimmedMean(uint16_t *buf, int len, float trim_ratio)
{
    if (len == 0) {
        return 0;
    }

    if (len <= 4) {
        uint32_t sum = 0;
        for (int i = 0; i < len; ++i) {
            sum += buf[i];
        }
        return (uint16_t)(sum / (uint32_t)len);
    }

    for (int i = 0; i < len - 1; ++i) {
        for (int j = i + 1; j < len; ++j) {
            if (buf[i] > buf[j]) {
                uint16_t t = buf[i];
                buf[i] = buf[j];
                buf[j] = t;
            }
        }
    }

    int cut = (int)((float)len * trim_ratio);
    uint32_t sum = 0;
    int count = 0;

    for (int i = cut; i < len - cut; ++i) {
        sum += buf[i];
        ++count;
    }

    if (count == 0) {
        return 0;
    }

    return (uint16_t)(sum / (uint32_t)count);
}

float AdcHelper_ReadVoltage(ADC_HandleTypeDef *hadc, uint8_t read_times, float trim_ratio, uint8_t *err_flag)
{
    uint16_t buf[32] = {0};
    int valid_count = 0;

    if (read_times > (uint8_t)(sizeof(buf) / sizeof(buf[0]))) {
        read_times = (uint8_t)(sizeof(buf) / sizeof(buf[0]));
    }

    for (uint8_t i = 0; i < read_times; ++i) {
        HAL_ADC_Start(hadc);
        if (HAL_ADC_PollForConversion(hadc, 10) == HAL_OK) {
            buf[valid_count++] = HAL_ADC_GetValue(hadc);
        }
        HAL_ADC_Stop(hadc);
        HAL_Delay(2);
    }

    if (valid_count < ((int)read_times / 2)) {
        if (err_flag != NULL) {
            *err_flag = 1;
        }
        return 0.0f;
    }

    uint16_t raw = AdcHelper_TrimmedMean(buf, valid_count, trim_ratio);

    if (raw <= ADCH_MIN_VALID_RAW || raw >= ADCH_MAX_VALID_RAW) {
        if (err_flag != NULL) {
            *err_flag = 1;
        }
    } else {
        if (err_flag != NULL) {
            *err_flag = 0;
        }
    }

    return (ADCH_VREF * (float)raw) / ADCH_MAX;
}
