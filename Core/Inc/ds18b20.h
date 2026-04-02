#ifndef __DS18B20_H
#define	__DS18B20_H

#include "main.h"
#include "delay.h"

#define HIGH  GPIO_PIN_SET
#define LOW   GPIO_PIN_RESET

/* DS18B20 引脚定义 */
#define DS18B20_DQ_GPIO_PORT        GPIOB
#define DS18B20_DQ_GPIO_PIN         GPIO_PIN_12
#define DS18B20_DQ_GPIO_CLK_ENABLE() __HAL_RCC_GPIOB_CLK_ENABLE()

/* 数据输出宏 */
#define DS18B20_DATA_OUT(level)    HAL_GPIO_WritePin(DS18B20_DQ_GPIO_PORT, DS18B20_DQ_GPIO_PIN, level)

/* 数据输入宏 */
#define DS18B20_DATA_IN()          HAL_GPIO_ReadPin(DS18B20_DQ_GPIO_PORT, DS18B20_DQ_GPIO_PIN)

typedef struct
{
	uint8_t  humi_int;
	uint8_t  humi_deci;
	uint8_t  temp_int;
	uint8_t  temp_deci;
	uint8_t  check_sum;

}DS18B20_Data_TypeDef;

/* 函数声明 */
uint8_t DS18B20_Init(void);
int32_t DS18B20_Get_Temp_x100(void);
uint8_t DS18B20_Test_Pin(void);

#endif /* __DS18B20_H */
