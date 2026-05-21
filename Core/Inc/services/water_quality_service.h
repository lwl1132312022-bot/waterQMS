#ifndef WATER_QUALITY_SERVICE_H
#define WATER_QUALITY_SERVICE_H

#include "sensors/sensor_tds_ph.h"
#include "sensors/sensor_temp_ds18b20.h"
#include "sensors/sensor_turbidity.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    float tds_display;
    float ph_display;
    float temp_display;
    uint16_t boot_counter;
} WaterDisplayState;

void WaterQualityService_Init(WaterDisplayState *state);
void WaterQualityService_UpdateDisplay(WaterDisplayState *state, const TempSensorState *temp, const TdsPhSensorState *tds_ph);
void WaterQualityService_BuildReport(char *out_buf, size_t out_len,
                                     const WaterDisplayState *display,
                                     const TempSensorState *temp,
                                     const TdsPhSensorState *tds_ph,
                                     const TurbiditySensorState *turb);

void WaterQualityService_BuildKeyValueReport(char *out_buf, size_t out_len,
                                             const WaterDisplayState *display,
                                             const TempSensorState *temp,
                                             const TdsPhSensorState *tds_ph,
                                             const TurbiditySensorState *turb);

#endif
