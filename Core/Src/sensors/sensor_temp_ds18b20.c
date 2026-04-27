#include "sensors/sensor_temp_ds18b20.h"

#include "ds18b20.h"

#define TEMP_MIN_X100    (-6000)
#define TEMP_MAX_X100    (13000)
#define TEMP_INVALID_X100 (8500)

static uint8_t g_last_init_code = 0;

void TempSensor_Init(TempSensorState *state)
{
    if (state == 0) {
        return;
    }

    state->available = 0;
    state->temp_x100 = 2500;
    state->current_temp_c = 25.0f;

    g_last_init_code = DS18B20_Init();
    if (g_last_init_code == 0) {
        state->available = 1;
    }
}

uint8_t TempSensor_LastInitCode(void)
{
    return g_last_init_code;
}

void TempSensor_Update(TempSensorState *state)
{
    if (state == 0) {
        return;
    }

    if (!state->available) {
        if (DS18B20_Init() == 0) {
            state->available = 1;
        }
    }

    if (state->available) {
        state->temp_x100 = DS18B20_Get_Temp_x100();
        if (state->temp_x100 > TEMP_MIN_X100 &&
            state->temp_x100 < TEMP_MAX_X100 &&
            state->temp_x100 != TEMP_INVALID_X100) {
            state->current_temp_c = (float)state->temp_x100 / 100.0f;
        } else {
            state->available = 0;
            DS18B20_Init();
        }
    }
}
