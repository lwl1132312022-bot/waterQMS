#include "sensors/sensor_turbidity.h"

#define TURBIDITY_TEMP_REF      2500
#define TURBIDITY_TEMP_COEF     7

void TurbiditySensor_Init(TurbiditySensorState *state)
{
    if (state == 0) {
        return;
    }

    state->err_turb = 0;
    state->turbidity_compensated_x10 = 0;
}

void TurbiditySensor_Update(TurbiditySensorState *state, ADC_HandleTypeDef *hadc_turb, float temp_c)
{
    if (state == 0) {
        return;
    }

    uint32_t turbidity_x10 = 0;
    state->err_turb = 1;

    HAL_ADC_Start(hadc_turb);
    if (HAL_ADC_PollForConversion(hadc_turb, 10) == HAL_OK) {
        uint16_t adc_val = HAL_ADC_GetValue(hadc_turb);
        if (adc_val > 10U && adc_val < 4085U) {
            state->err_turb = 0;

            uint32_t voltage_mv = (uint32_t)adc_val * 3300U / 4096U;
            if (voltage_mv >= 2400U) {
                turbidity_x10 = 0;
            } else if (voltage_mv <= 800U) {
                turbidity_x10 = 4000U;
            } else {
                turbidity_x10 = (2400U - voltage_mv) * 4000U / 1600U;
            }

            int32_t temp_diff_x100 = (int32_t)TURBIDITY_TEMP_REF - (int32_t)(temp_c * 100.0f);
            int32_t compensation_factor = 1000L + (TURBIDITY_TEMP_COEF * temp_diff_x100 / 10);
            if (compensation_factor < 500) {
                compensation_factor = 500;
            } else if (compensation_factor > 1500) {
                compensation_factor = 1500;
            }

            state->turbidity_compensated_x10 = (uint32_t)((uint64_t)turbidity_x10 * (uint32_t)compensation_factor / 1000U);
            if (state->turbidity_compensated_x10 > 4000U) {
                state->turbidity_compensated_x10 = 4000U;
            }
        }
    }
    HAL_ADC_Stop(hadc_turb);
}
