#ifndef WATER_MATH_H
#define WATER_MATH_H

float WaterMath_CalcPh(float voltage, float temp_c, float temp_coeff);
float WaterMath_CalcTds(float voltage, float temp_c, float tds_k);

#endif
