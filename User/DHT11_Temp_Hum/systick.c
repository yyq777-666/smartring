#include "systick.h"

/* 系统毫秒计数：SysTick 中断里每 1ms 加 1 */
volatile uint32_t g_sys_tick_ms = 0;

/**
  * @brief  SysTick 中断服务函数，每 1ms 进入一次
  * @note   SystemCoreClock = 72MHz 时重装值为 72000
  */
void SysTick_Handler(void)
{
	g_sys_tick_ms++;
}

/**
  * @brief  SysTick 初始化，配置为 1ms 中断一次
  * @note   需要在 NVIC_PriorityGroupConfig 之后调用
  */
void SysTick_Init(void)
{
	if (SysTick_Config(SystemCoreClock / 1000) != 0)
	{
		/* 重装值超出 24 位说明时钟配置异常，停在这里方便调试 */
		while (1);
	}
}

/**
  * @brief  获取当前系统毫秒数
  */
uint32_t SysTick_GetTick(void)
{
	return g_sys_tick_ms;
}

/**
  * @brief  基于 SysTick 的毫秒级延时（忙等，靠 1ms 中断累加保证精度）
  * @param  ms：延时毫秒数
  */
void SysTick_DelayMs(uint32_t ms)
{
	uint32_t start = g_sys_tick_ms;

	while ((g_sys_tick_ms - start) < ms)
	{
		/* 等待 SysTick 中断把计数加上去 */
	}
}
