#ifndef __SYSTICK_H
#define __SYSTICK_H

#include "stm32f10x.h"

/* SysTick 作为系统时基：1ms 一次中断，累加全局毫秒计数 */
extern volatile uint32_t g_sys_tick_ms;

void SysTick_Init(void);
uint32_t SysTick_GetTick(void);
void SysTick_DelayMs(uint32_t ms);

#endif /* __SYSTICK_H */
