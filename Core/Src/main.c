/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "delay.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ds18b20.h"
#include "string.h"
#include "stdio.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define OLED_PE                 1000    // OLED 刷新周期 500ms
#define SAMPLE_PERIOD_MS        200    // 传感器计算周期 200ms
#define TEMP_PERIOD_MS          2000

#define VREF                    3.3f
#define ADC_MAX                 4095.0f

#define ADC_READ_TIMES          20     // 采样次数
#define TRIM_RATIO              0.20f  // 掐头去尾剔除噪点比例

// 探头校准系数
#define TDS_K                   1.67f
#define PH_VOLTAGE_4_00_MV      2335.0f
#define PH_VOLTAGE_6_86_MV      2000.0f
#define PH_VOLTAGE_9_18_MV      1870.0f
#define PH_TEMP_COEFF           0.003f

// 丝滑显示系数 (0.01~1.0，越小越平滑，越大反应越快。1.0则完全不平滑)
#define SMOOTH_ALPHA_TDS        0.4f   // TDS反应略快
#define SMOOTH_ALPHA_PH         0.3f   // pH要求极稳
#define QUICK_START_COUNT      5    // 前5次采样不滤波，直接赋值

#define TURBIDITY_TEMP_REF      2500
#define TURBIDITY_TEMP_COEF     7
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static float tds_display  = 0.0f;
static float ph_display   = 7.0f;
static float temp_display = 25.0f;
static uint16_t boot_counter = 0;      // 启动计数器
static  float current_real_temp = 25.0f;
char uart_tx_buf[256];

static uint8_t err_tds = 0;
static uint8_t err_ph = 0;
static uint8_t err_turb = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
// 内部滤波函数
static float smooth(float current, float new_val, float alpha) {
  if (boot_counter < QUICK_START_COUNT) return new_val; // 启动期不滤波
  return current + alpha * (new_val - current);
}

// ADC排序与剔除均值
static uint16_t Get_Trimmed_Mean(uint16_t *buf, int len) {
  if (len == 0) return 0;
  if (len <= 4) { // 数据太少不剔除，直接求平均
    uint32_t sum = 0;
    for (int i = 0; i < len; i++) sum += buf[i];
    return (uint16_t)(sum / len);
  }
  for (int i = 0; i < len - 1; i++) {
    for (int j = i + 1; j < len; j++) {
      if (buf[i] > buf[j]) { uint16_t t = buf[i]; buf[i] = buf[j]; buf[j] = t; }
    }
  }
  int cut = (int)(len * TRIM_RATIO);
  uint32_t sum = 0; int count = 0;
  for (int i = cut; i < len - cut; i++) { sum += buf[i]; count++; }
  return (uint16_t)(sum / count);
}

// 轮询读取指定 ADC 的平均电压
static float Read_ADC_Voltage(ADC_HandleTypeDef *hadc, uint8_t *err_flag) {
  uint16_t buf[ADC_READ_TIMES] = {0};
  int valid_count = 0;

  for (int i = 0; i < ADC_READ_TIMES; i++) {
    HAL_ADC_Start(hadc);
    if (HAL_ADC_PollForConversion(hadc, 10) == HAL_OK) {
      buf[valid_count++] = HAL_ADC_GetValue(hadc);
    }
    HAL_ADC_Stop(hadc);
    HAL_Delay(2); // 给高阻抗传感器充电时间
  }

  // 1. 如果大量转换失败，说明硬件或者ADC外设卡死
  if (valid_count < ADC_READ_TIMES / 2) {
    if (err_flag) *err_flag = 1;
    return 0.0f;
  }

  uint16_t raw = Get_Trimmed_Mean(buf, valid_count);

  // 2. 模拟针脚掉线检测：引脚悬空或对地短路通常会读到接近 0 (≤10) 或满载满偏 (≥4085)
  if (raw <= 10 || raw >= 4085) {
    if (err_flag) *err_flag = 1; // 判定为传感器丢失/断开
  } else {
    if (err_flag) *err_flag = 0; // 传感器恢复正常
  }

  return (VREF * (float)raw) / ADC_MAX;
}


// pH 转换公式
static float Calc_PH(float v, float temp) {
  // 辰哥公式: PH = -5.7541 * V + 16.654
  float ph = -5.7541f * v + 16.654f;
  ph += (temp - 25.0f) * PH_TEMP_COEFF;
  // 限制范围在 0 ~ 14 之间
  if (ph < 0.0f) ph = 0.0f;
  if (ph > 14.0f) ph = 14.0f;

  return ph;
}

// TDS 转换公式
static float Calc_TDS(float v, float temp) {
  float compensation = 1.0f + 0.02f * (temp - 25.0f);
  float cv = v / compensation;
  if (cv < 0.02f) return 0.0f;
  float tds = (133.42f*cv*cv*cv - 255.86f*cv*cv + 857.39f*cv) * 0.5f * TDS_K;
  return (tds < 0) ? 0 : tds;
}
// 传感器全局变量
uint8_t ds18b20_available = 0;
int32_t ds18b20_temp_x100 = 2500;
uint32_t turbidity_compensated_x10 = 0;

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_ADC2_Init();
  MX_ADC3_Init();
  MX_USART1_UART_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(100);
  delay_init(); // 初始化 DWT 计数器，提供微秒级延时功能

  HAL_ADCEx_Calibration_Start(&hadc1);
  HAL_ADCEx_Calibration_Start(&hadc2);
  // 打印开机信息
  sprintf(uart_tx_buf, "\r\n=== System Initialization ===\r\n");
  HAL_UART_Transmit(&huart1, (uint8_t*)uart_tx_buf, strlen(uart_tx_buf), 0xFFFF);

  // DS18B20 初始化
  uint8_t ds18b20_init_status = DS18B20_Init();
  if(ds18b20_init_status == 0)
  {
    sprintf(uart_tx_buf, "[OK] DS18B20 Initialization Success!\r\n");
    HAL_UART_Transmit(&huart1, (uint8_t*)uart_tx_buf, strlen(uart_tx_buf), 0xFFFF);
    ds18b20_available = 1;
    HAL_Delay(750); // 等待第一次温度转换完成

    // 获取初始温度
    ds18b20_temp_x100 = DS18B20_Get_Temp_x100();
    if(ds18b20_temp_x100 > -6000 && ds18b20_temp_x100 < 13000) {
      current_real_temp = ds18b20_temp_x100 / 100.0f;
      sprintf(uart_tx_buf, "[INFO] Initial Temp: %.2f C\r\n", current_real_temp);
      HAL_UART_Transmit(&huart1, (uint8_t*)uart_tx_buf, strlen(uart_tx_buf), 0xFFFF);
    }
  }
  else
  {
    ds18b20_available = 0;
    sprintf(uart_tx_buf, "[ERROR] DS18B20 Init Failed (Code: %d)\r\n", ds18b20_init_status);
    HAL_UART_Transmit(&huart1, (uint8_t*)uart_tx_buf, strlen(uart_tx_buf), 0xFFFF);
  }

  sprintf(uart_tx_buf, "=============================\r\n\r\n");
  HAL_UART_Transmit(&huart1, (uint8_t*)uart_tx_buf, strlen(uart_tx_buf), 0xFFFF);

  // 初始化时间戳
  uint32_t t_sample = HAL_GetTick();
  uint32_t t_output = HAL_GetTick();
  uint32_t t_temp   = HAL_GetTick();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t now=HAL_GetTick();

    if (now - t_temp >= 2000)
    {
      if (!ds18b20_available) {
        if (DS18B20_Init() == 0) {
          ds18b20_available = 1;
        }
      }
      if (ds18b20_available) {
        ds18b20_temp_x100 = DS18B20_Get_Temp_x100(); // 注意：库底层有 750ms 的延时！
       if (ds18b20_temp_x100 > -6000 && ds18b20_temp_x100 < 13000 && ds18b20_temp_x100 != 8500) {
          current_real_temp = ds18b20_temp_x100 / 100.0f; // 核心：更新全局真实温度
        } else {
          ds18b20_available = 0;
          DS18B20_Init(); // 异常时尝试复位传感器
        }
      }
      t_temp = HAL_GetTick(); // 更新时间戳
      now = t_temp;           // 修正当前时间(因为 DS18B20 占用了750ms)
    }

        if (now - t_sample >= SAMPLE_PERIOD_MS)
    {
      t_sample = now;

      // 1. 读取并计算 TDS 和 pH (融入了真实温度 current_real_temp)
          float v_tds = Read_ADC_Voltage(&hadc1, &err_tds);
          float v_ph  = Read_ADC_Voltage(&hadc2, &err_ph);
      float raw_tds = 0;
      float raw_ph  = 0;
          if (!err_tds) raw_tds = Calc_TDS(v_tds, current_real_temp);
          if (!err_ph)  raw_ph  = Calc_PH(v_ph, current_real_temp);
      // 2. 读取并计算浊度 (ADC3)
      uint32_t turbidity_x10 = 0;
          err_turb = 1;
      HAL_ADC_Start(&hadc3);
      if(HAL_ADC_PollForConversion(&hadc3, 10) == HAL_OK) {
        uint16_t adc3_val = HAL_ADC_GetValue(&hadc3);
        if (adc3_val > 10 && adc3_val < 4085) {
          err_turb = 0; // 传感器在线
          uint32_t voltage_mv = (uint32_t)adc3_val * 3300 / 4096;

          if(voltage_mv >= 2400) turbidity_x10 = 0;
          else if(voltage_mv <= 800) turbidity_x10 = 4000;
          else turbidity_x10 = (2400 - voltage_mv) * 4000 / 1600;

          // 浊度的温度补偿
          int32_t temp_diff_x100 = (int32_t)TURBIDITY_TEMP_REF - (int32_t)(current_real_temp * 100);
          int32_t compensation_factor = 1000L + (TURBIDITY_TEMP_COEF * temp_diff_x100 / 10);
          if(compensation_factor < 500) compensation_factor = 500;
          else if(compensation_factor > 1500) compensation_factor = 1500;

          turbidity_compensated_x10 = (uint32_t)((uint64_t)turbidity_x10 * compensation_factor / 1000);
          if(turbidity_compensated_x10 > 4000) turbidity_compensated_x10 = 4000;
        }
      }
      HAL_ADC_Stop(&hadc3);

      // 3. 数据平滑滤波
          if (boot_counter < QUICK_START_COUNT) {
            if (!err_tds) tds_display  = raw_tds;
            if (!err_ph)  ph_display   = raw_ph;
            temp_display = current_real_temp;
            boot_counter++;
          }
          else
            {
            if (!err_tds) tds_display  = (tds_display == 0.0f) ? raw_tds : smooth(tds_display, raw_tds, SMOOTH_ALPHA_TDS);
            if (!err_ph)  ph_display   = (ph_display == 7.0f) ? raw_ph : smooth(ph_display, raw_ph, SMOOTH_ALPHA_PH);
            temp_display = smooth(temp_display, current_real_temp, 0.2f);
      }
    }
 // ==========================================
    if (now - t_output >= 1000)
    {
      t_output = now;

      char temp_str[16], ph_str[16], tds_str[16], turb_str[16];
      char water_quality[20];

      // 格式化温度显示 (若掉线显示 ERROR)
      if (ds18b20_available) sprintf(temp_str, "%5.1f C", temp_display);
      else sprintf(temp_str, "  ERROR");

      // 格式化 pH 显示
      if (!err_ph) sprintf(ph_str, "%5.2f", ph_display);
      else sprintf(ph_str, "ERROR");

      // 格式化 TDS 显示
      if (!err_tds) sprintf(tds_str, "%5.0f ppm", tds_display);
      else sprintf(tds_str, "ERROR    ");

      // 格式化浊度显示
      if (!err_turb) sprintf(turb_str, "%3lu.%lu NTU", turbidity_compensated_x10 / 10, turbidity_compensated_x10 % 10);
      else sprintf(turb_str, "ERROR      ");

      // 判定水质状态字符串 (如果任意一个传感器掉线，则标明传感器异常)
      if (!ds18b20_available || err_turb || err_ph || err_tds) {
        strcpy(water_quality, "SENSOR ERR");
      } else {
        if(turbidity_compensated_x10 < 50) strcpy(water_quality, "EXCELLENT");
        else if(turbidity_compensated_x10 < 100) strcpy(water_quality, "GOOD");
        else if(turbidity_compensated_x10 < 300) strcpy(water_quality, "MODERATE");
        else strcpy(water_quality, "POOR");
      }

      // 生成漂亮的统一数据面板
      sprintf(uart_tx_buf,
              "\r\n=== Water Quality Report ===\r\n"
              " Temp      : %s\r\n"
              " pH Value  : %s\r\n"
              " TDS       : %s\r\n"
              " Turbidity : %s (%s)\r\n"
              "============================\r\n",
              temp_str,
              ph_str,
              tds_str,
              turb_str,
              water_quality);

      HAL_UART_Transmit(&huart1, (uint8_t*)uart_tx_buf, strlen(uart_tx_buf), 100);
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
