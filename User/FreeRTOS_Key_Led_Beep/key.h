#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/**
  * 野火指南者 用户按键（板上有 4.7K 下拉电阻，按下时接 3V3，即按下为高电平）
  * K1 -> PA0
  * K2 -> PC13
  */
#define KEY1_PORT		GPIOA
#define KEY1_PIN		GPIO_Pin_0
#define KEY2_PORT		GPIOC
#define KEY2_PIN		GPIO_Pin_13

#define KEY1_IRQn		EXTI0_IRQn
#define KEY2_IRQn		EXTI15_10_IRQn
#define KEY1_EXTI_LINE	EXTI_Line0
#define KEY2_EXTI_LINE	EXTI_Line13
#define KEY1_PORT_SRC	GPIO_PortSourceGPIOA
#define KEY2_PORT_SRC	GPIO_PortSourceGPIOC
#define KEY1_PIN_SRC	GPIO_PinSource0
#define KEY2_PIN_SRC	GPIO_PinSource13

/* 中断里置位的按键标志，1 表示有一次按键按下 */
extern volatile uint8_t g_key1_flag;
extern volatile uint8_t g_key2_flag;

void KEY_EXTI_Init(void);
uint8_t KEY1_IsPressed(void);
uint8_t KEY2_IsPressed(void);

#endif /* __KEY_H */
