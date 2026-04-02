/* USER CODE END Header */

#ifndef SENSOR4_DELAY_H
#define SENSOR4_DELAY_H

#include "stm32f1xx_hal.h"

/* DWT 寄存器定义 */
#define DWT_CR      *(volatile uint32_t*)0xE0001000
#define DWT_CYCCNT  *(volatile uint32_t*)0xE0001004
#define DEM_CR      *(volatile uint32_t*)0xE000EDFC

#define DEM_CR_TRCENA     (1UL << 24)
#define DWT_CR_CYCCNTENA  (1UL << 0)

/* 函数声明 */
uint32_t delay_init(void);
uint32_t delay_get_tick(void);
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);

#endif /* SENSOR4_DELAY_H */
