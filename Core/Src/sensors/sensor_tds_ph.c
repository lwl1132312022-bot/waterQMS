#include "sensors/sensor_tds_ph.h"

#include "utils/adc_helper.h"
#include "utils/water_math.h"

#define ADC_READ_TIMES      20U
#define TRIM_RATIO          0.20f
#define TDS_K               1.67f
#define PH_TEMP_COEFF       0.003f

void TdsPhSensor_Init(TdsPhSensorState *state)
{
    if (state == 0) {
        return;
    }

    state->err_tds = 0;
    state->err_ph = 0;
    state->raw_tds = 0.0f;
    state->raw_ph = 0.0f;
}

void TdsPhSensor_Update(TdsPhSensorState *state, ADC_HandleTypeDef *hadc_tds, ADC_HandleTypeDef *hadc_ph, float temp_c)
{
    if (state == 0) {
        return;
    }

    float v_tds = AdcHelper_ReadVoltage(hadc_tds, ADC_READ_TIMES, TRIM_RATIO, &state->err_tds);
    float v_ph = AdcHelper_ReadVoltage(hadc_ph, ADC_READ_TIMES, TRIM_RATIO, &state->err_ph);

    state->raw_tds = 0.0f;
    state->raw_ph = 0.0f;

    if (!state->err_tds) {
        state->raw_tds = WaterMath_CalcTds(v_tds, temp_c, TDS_K);
    }
    if (!state->err_ph) {
        state->raw_ph = WaterMath_CalcPh(v_ph, temp_c, PH_TEMP_COEFF);
    }
}
