#include "systick.h"

/* 系统毫秒计数，SysTick 中断里每 1ms 加 1 */
volatile uint32_t g_sys_tick_ms = 0;

/**
  * @brief  SysTick 中断服务函数（1ms 进一次）
  * @note   SystemCoreClock = 72MHz，重装值为 72000
  */
void SysTick_Handler(void)
{
	g_sys_tick_ms++;
}

/**
  * @brief  SysTick 时基初始化：配置成 1ms 中断一次
  * @note   必须在 NVIC_PriorityGroupConfig 之后调用
  */
void SysTick_Init(void)
{
	if (SysTick_Config(SystemCoreClock / 1000) != 0)
	{
		/* 重装值超过 24 位说明时钟配置有问题，停在这里方便调试 */
		while (1);
	}
}

/**
  * @brief  读取当前毫秒计数
  */
uint32_t SysTick_GetTick(void)
{
	return g_sys_tick_ms;
}

/**
  * @brief  基于 SysTick 的毫秒延时（非忙等空循环，精度由 1ms 中断保证）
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
