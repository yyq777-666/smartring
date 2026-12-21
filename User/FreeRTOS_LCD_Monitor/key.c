#include "key.h"

/* 按键标志：在外部中断服务函数里置 1，main 里处理完清零 */
volatile uint8_t g_key1_flag = 0;
volatile uint8_t g_key2_flag = 0;

/**
  * @brief  K1 / K2 外部中断初始化
  * @note   K1 -> PA0  -> EXTI0      -> EXTI0_IRQHandler
  *         K2 -> PC13 -> EXTI13     -> EXTI15_10_IRQHandler
  *         按键按下为高电平，所以用上升沿触发
  */
void KEY_EXTI_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	EXTI_InitTypeDef EXTI_InitStructure;
	NVIC_InitTypeDef NVIC_InitStructure;

	/* 打开 GPIOA、GPIOC 以及 AFIO（外部中断必须开 AFIO 时钟） */
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);

	/* K1：PA0 下拉输入（板上已有 4.7K 下拉，这里再加内部下拉更稳定） */
	GPIO_InitStructure.GPIO_Pin = KEY1_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(KEY1_PORT, &GPIO_InitStructure);

	/* K2：PC13 下拉输入 */
	GPIO_InitStructure.GPIO_Pin = KEY2_PIN;
	GPIO_Init(KEY2_PORT, &GPIO_InitStructure);

	/* 把 PA0 映射到 EXTI0，PC13 映射到 EXTI13 */
	GPIO_EXTILineConfig(KEY1_PORT_SRC, KEY1_PIN_SRC);
	GPIO_EXTILineConfig(KEY2_PORT_SRC, KEY2_PIN_SRC);

	/* 配置 EXTI0：中断模式、上升沿触发 */
	EXTI_InitStructure.EXTI_Line = KEY1_EXTI_LINE;
	EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
	EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
	EXTI_InitStructure.EXTI_LineCmd = ENABLE;
	EXTI_Init(&EXTI_InitStructure);

	/* 配置 EXTI13：中断模式、上升沿触发 */
	EXTI_InitStructure.EXTI_Line = KEY2_EXTI_LINE;
	EXTI_Init(&EXTI_InitStructure);

	/* 配置 NVIC：EXTI0 中断 */
	NVIC_InitStructure.NVIC_IRQChannel = KEY1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 6;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);

	/* 配置 NVIC：EXTI13 属于 EXTI15_10 中断通道 */
	NVIC_InitStructure.NVIC_IRQChannel = KEY2_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 6;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);
}

/**
  * @brief  K1（PA0）中断服务函数
  * @note   只置标志，具体动作放到 main 里做，中断尽量短
  */
void EXTI0_IRQHandler(void)
{
	if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET)
	{
		g_key1_flag = 1;

		EXTI_ClearITPendingBit(KEY1_EXTI_LINE);	/* 必须清中断标志，否则会一直进中断 */
	}
}

/**
  * @brief  K2（PC13）中断服务函数，与 EXTI10~EXTI15 共用
  */
void EXTI15_10_IRQHandler(void)
{
	if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET)
	{
		g_key2_flag = 1;

		EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
	}
}

/**
  * @brief  读取 K1 当前电平，非 0 表示正被按下
  */
uint8_t KEY1_IsPressed(void)
{
	return (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) != 0);
}

/**
  * @brief  读取 K2 当前电平，非 0 表示正被按下
  */
uint8_t KEY2_IsPressed(void)
{
	return (GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN) != 0);
}
