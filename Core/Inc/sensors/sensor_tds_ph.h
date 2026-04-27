#ifndef SENSOR_TDS_PH_H
#define SENSOR_TDS_PH_H

#include "adc.h"
#include <stdint.h>

typedef struct {
    uint8_t err_tds;
    uint8_t err_ph;
    float raw_tds;
    float raw_ph;
} TdsPhSensorState;

void TdsPhSensor_Init(TdsPhSensorState *state);
void TdsPhSensor_Update(TdsPhSensorState *state, ADC_HandleTypeDef *hadc_tds, ADC_HandleTypeDef *hadc_ph, float temp_c);

#endif
