#include "delay.h"

/**
  * @brief  延时初始化
  * @note   关闭 SysTick，交给 delay_us / delay_ms 轮询使用（不开中断）
  */
void delay_init(void)
{
	SysTick->CTRL = 0x00;
	SysTick->LOAD = 0x00;
	SysTick->VAL  = 0x00;
}

/**
  * @brief  微秒级延时（SysTick 轮询方式，系统时钟 72MHz）
  * @param  us：要延时的微秒数，最大约 233015us（LOAD 为 24 位）
  */
void delay_us(uint32_t us)
{
	uint32_t temp = 0;

	/* 72MHz 时钟下，计数 72 次为 1us */
	SysTick->LOAD = 72 * us;
	SysTick->VAL  = 0x00;
	SysTick->CTRL = 0x01;	/* 使能 SysTick，时钟源为 HCLK，不产生中断 */

	do
	{
		temp = SysTick->CTRL;
	} while ((temp & 0x01) && !(temp & (1 << 16)));		/* 等待计数到 0（COUNTFLAG 置位） */

	SysTick->CTRL = 0x00;	/* 关闭 SysTick */
	SysTick->VAL  = 0x00;
}

/**
  * @brief  毫秒级延时
  * @param  ms：要延时的毫秒数
  */
void delay_ms(uint32_t ms)
{
	while (ms--)
	{
		delay_us(1000);
	}
}
