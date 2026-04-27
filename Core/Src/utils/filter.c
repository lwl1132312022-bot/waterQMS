#include "utils/filter.h"

float Filter_Smooth(float current, float new_val, float alpha)
{
    return current + alpha * (new_val - current);
}
