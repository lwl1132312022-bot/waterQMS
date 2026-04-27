#ifndef SENSOR_TEMP_DS18B20_H
#define SENSOR_TEMP_DS18B20_H

#include <stdint.h>

typedef struct {
    uint8_t available;
    int32_t temp_x100;
    float current_temp_c;
} TempSensorState;

void TempSensor_Init(TempSensorState *state);
uint8_t TempSensor_LastInitCode(void);
void TempSensor_Update(TempSensorState *state);

#endif
