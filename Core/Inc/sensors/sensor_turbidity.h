#ifndef SENSOR_TURBIDITY_H
#define SENSOR_TURBIDITY_H

#include "adc.h"
#include <stdint.h>

typedef struct {
    uint8_t err_turb;
    uint32_t turbidity_compensated_x10;
} TurbiditySensorState;

void TurbiditySensor_Init(TurbiditySensorState *state);
void TurbiditySensor_Update(TurbiditySensorState *state, ADC_HandleTypeDef *hadc_turb, float temp_c);

#endif
