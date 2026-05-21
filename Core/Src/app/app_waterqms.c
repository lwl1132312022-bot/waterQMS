#include "app/app_waterqms.h"

#include "adc.h"
#include "delay.h"
#include "ds18b20.h"
#include "sensors/sensor_tds_ph.h"
#include "sensors/sensor_temp_ds18b20.h"
#include "sensors/sensor_turbidity.h"
#include "services/water_quality_service.h"
#include "usart.h"

#include <stdio.h>
#include <string.h>

#define SAMPLE_PERIOD_MS    200U
#define OUTPUT_PERIOD_MS    1000U
#define TEMP_PERIOD_MS      2000U

static TempSensorState g_temp;
static TdsPhSensorState g_tds_ph;
static TurbiditySensorState g_turb;
static WaterDisplayState g_display;

static uint32_t g_t_sample;
static uint32_t g_t_output;
static uint32_t g_t_temp;

static char g_uart_tx_buf[256];
static char g_kv_buf[128];

void App_WaterQms_Init(void)
{
    HAL_Delay(100);
    delay_init();

    HAL_ADCEx_Calibration_Start(&hadc1);
    HAL_ADCEx_Calibration_Start(&hadc2);

    snprintf(g_uart_tx_buf, sizeof(g_uart_tx_buf), "\r\n=== System Initialization ===\r\n");
    HAL_UART_Transmit(&huart1, (uint8_t *)g_uart_tx_buf, strlen(g_uart_tx_buf), 0xFFFF);

    TempSensor_Init(&g_temp);
    if (g_temp.available) {
        snprintf(g_uart_tx_buf, sizeof(g_uart_tx_buf), "[OK] DS18B20 Initialization Success!\r\n");
        HAL_UART_Transmit(&huart1, (uint8_t *)g_uart_tx_buf, strlen(g_uart_tx_buf), 0xFFFF);

        HAL_Delay(750);
        g_temp.temp_x100 = DS18B20_Get_Temp_x100();
        if (g_temp.temp_x100 > -6000 && g_temp.temp_x100 < 13000) {
            g_temp.current_temp_c = (float)g_temp.temp_x100 / 100.0f;
            snprintf(g_uart_tx_buf, sizeof(g_uart_tx_buf), "[INFO] Initial Temp: %.2f C\r\n", g_temp.current_temp_c);
            HAL_UART_Transmit(&huart1, (uint8_t *)g_uart_tx_buf, strlen(g_uart_tx_buf), 0xFFFF);
        }
    } else {
        snprintf(g_uart_tx_buf, sizeof(g_uart_tx_buf), "[ERROR] DS18B20 Init Failed (Code: %u)\r\n",
                 (unsigned)TempSensor_LastInitCode());
        HAL_UART_Transmit(&huart1, (uint8_t *)g_uart_tx_buf, strlen(g_uart_tx_buf), 0xFFFF);
    }

    snprintf(g_uart_tx_buf, sizeof(g_uart_tx_buf), "=============================\r\n\r\n");
    HAL_UART_Transmit(&huart1, (uint8_t *)g_uart_tx_buf, strlen(g_uart_tx_buf), 0xFFFF);

    TdsPhSensor_Init(&g_tds_ph);
    TurbiditySensor_Init(&g_turb);
    WaterQualityService_Init(&g_display);

    g_t_sample = HAL_GetTick();
    g_t_output = HAL_GetTick();
    g_t_temp = HAL_GetTick();
}

void App_WaterQms_Process(void)
{
    uint32_t now = HAL_GetTick();

    if (now - g_t_temp >= TEMP_PERIOD_MS) {
        TempSensor_Update(&g_temp);
        g_t_temp = HAL_GetTick();
        now = g_t_temp;
    }

    if (now - g_t_sample >= SAMPLE_PERIOD_MS) {
        g_t_sample = now;

        TdsPhSensor_Update(&g_tds_ph, &hadc1, &hadc2, g_temp.current_temp_c);
        TurbiditySensor_Update(&g_turb, &hadc3, g_temp.current_temp_c);
        WaterQualityService_UpdateDisplay(&g_display, &g_temp, &g_tds_ph);
    }

    if (now - g_t_output >= OUTPUT_PERIOD_MS) {
        g_t_output = now;

        WaterQualityService_BuildReport(g_uart_tx_buf, sizeof(g_uart_tx_buf),
                                        &g_display, &g_temp, &g_tds_ph, &g_turb);
        HAL_UART_Transmit(&huart1, (uint8_t *)g_uart_tx_buf, strlen(g_uart_tx_buf), 100);

        WaterQualityService_BuildKeyValueReport(g_kv_buf, sizeof(g_kv_buf),
                                                &g_display, &g_temp, &g_tds_ph, &g_turb);
        HAL_UART_Transmit(&huart3, (uint8_t *)g_kv_buf, strlen(g_kv_buf), 100);
    }
}
