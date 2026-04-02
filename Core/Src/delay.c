/* USER CODE END Header */

#include "delay.h"

/**
 * @brief  初始化 DWT 计数器（用于精确微秒延时）
 * @return 错误码
 *         0: 初始化成功
 *         1: 初始化失败
 */
uint32_t delay_init(void)
{
    /* 使能 DWT 计数器 */
    CoreDebug->DEMCR &= ~CoreDebug_DEMCR_TRCENA_Msk;
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    /* 禁用计数周期计数器 */
    DWT->CTRL &= ~DWT_CTRL_CYCCNTENA_Msk;
    /* 使能计数周期计数器 */
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    /* 重置计数器值为 0 */
    DWT->CYCCNT = 0;

    /* 3 个空操作指令 */
    __ASM volatile ("NOP");
    __ASM volatile ("NOP");
    __ASM volatile ("NOP");

    /* 检查计数器是否启动 */
    if(DWT->CYCCNT)
    {
        return 0; /* 启动成功 */
    }
    else
    {
        return 1; /* 启动失败 */
    }
}

/**
 * @brief  获取当前 DWT 计数值（单位：CPU 周期）
 * @return DWT 计数值
 */
uint32_t delay_get_tick(void)
{
    return DWT->CYCCNT;
}

/**
 * @brief  微秒级延时
 * @param  us: 延时的微秒数
 */
void delay_us(volatile uint32_t us)
{
    uint32_t start = DWT->CYCCNT;

    /* 计算需要的 CPU 周期数 */
    /* SystemCoreClock 是系统时钟频率（Hz），除以 1000000 得到每微秒的周期数 */
    uint32_t cycles = us * (SystemCoreClock / 1000000U);

    /* 等待直到达到指定的周期数 */
    while((DWT->CYCCNT - start) < cycles);
}

/**
 * @brief  毫秒级延时
 * @param  ms: 延时的毫秒数
 */
void delay_ms(uint32_t ms)
{
    HAL_Delay(ms);
}
