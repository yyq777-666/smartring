#ifndef __BEEP_H
#define __BEEP_H

#include "stm32f10x.h"

/**
  * 野火指南者 蜂鸣器：PA8 经 1K 电阻驱动 NPN 三极管（S8550/S8050），
  * 引脚输出高电平 -> 三极管导通 -> 蜂鸣器响；低电平不响
  */
#define BEEP_PORT		GPIOA
#define BEEP_PIN		GPIO_Pin_8
#define BEEP_PORT_CLK	RCC_APB2Periph_GPIOA

#define BEEP_ON()		GPIO_SetBits(BEEP_PORT, BEEP_PIN)
#define BEEP_OFF()		GPIO_ResetBits(BEEP_PORT, BEEP_PIN)

void BEEP_Init(void);

#endif /* __BEEP_H */
