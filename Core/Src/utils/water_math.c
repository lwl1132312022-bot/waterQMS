#include "utils/water_math.h"

float WaterMath_CalcPh(float voltage, float temp_c, float temp_coeff)
{
    float ph = -5.7541f * voltage + 16.654f;
    ph += (temp_c - 25.0f) * temp_coeff;

    if (ph < 0.0f) {
        ph = 0.0f;
    }
    if (ph > 14.0f) {
        ph = 14.0f;
    }

    return ph;
}

float WaterMath_CalcTds(float voltage, float temp_c, float tds_k)
{
    float compensation = 1.0f + 0.02f * (temp_c - 25.0f);
    float cv = voltage / compensation;

    if (cv < 0.02f) {
        return 0.0f;
    }

    float tds = (133.42f * cv * cv * cv - 255.86f * cv * cv + 857.39f * cv) * 0.5f * tds_k;
    return (tds < 0.0f) ? 0.0f : tds;
}
