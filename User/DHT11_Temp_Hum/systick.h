#ifndef __SYSTICK_H
#define __SYSTICK_H

#include "stm32f10x.h"

void SysTick_Init(void);
uint32_t SysTick_GetTick(void);
void SysTick_DelayMs(uint32_t ms);

#endif /* __SYSTICK_H */
