#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/**
  * 野火指南者 七彩 RGB 灯（共阳极接 3V3，引脚输出低电平时点亮）
  * 红 LED_R -> PB5
  * 绿 LED_G -> PB0
  * 蓝 LED_B -> PB1
  */
#define LED_R_PORT		GPIOB
#define LED_R_PIN		GPIO_Pin_5
#define LED_G_PORT		GPIOB
#define LED_G_PIN		GPIO_Pin_0
#define LED_B_PORT		GPIOB
#define LED_B_PIN		GPIO_Pin_1

#define LED_R_ON()		GPIO_ResetBits(LED_R_PORT, LED_R_PIN)
#define LED_R_OFF()		GPIO_SetBits(LED_R_PORT, LED_R_PIN)
#define LED_G_ON()		GPIO_ResetBits(LED_G_PORT, LED_G_PIN)
#define LED_G_OFF()		GPIO_SetBits(LED_G_PORT, LED_G_PIN)
#define LED_B_ON()		GPIO_ResetBits(LED_B_PORT, LED_B_PIN)
#define LED_B_OFF()		GPIO_SetBits(LED_B_PORT, LED_B_PIN)

/* 七色编号，0 表示全灭 */
#define LED_COLOR_OFF	0
#define LED_COLOR_RED	1
#define LED_COLOR_GREEN	2
#define LED_COLOR_BLUE	3
#define LED_COLOR_YELLOW 4	/* 红 + 绿 */
#define LED_COLOR_PURPLE 5	/* 红 + 蓝 */
#define LED_COLOR_CYAN	6	/* 绿 + 蓝 */
#define LED_COLOR_WHITE	7	/* 红 + 绿 + 蓝 */

void LED_Init(void);
void LED_SetColor(uint8_t r, uint8_t g, uint8_t b);
void LED_AllOff(void);
void LED_NextColor(void);
uint8_t LED_GetColor(void);

#endif /* __LED_H */
