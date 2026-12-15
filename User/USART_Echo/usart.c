#include "usart.h"

/**
  * @brief  串口1初始化
  * @param  bound：波特率，例如 115200
  * @note   PA9 为 TX，PA10 为 RX，开启接收中断用于回响
  */
void USART1_Init(uint32_t bound)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	USART_InitTypeDef USART_InitStructure;
	NVIC_InitTypeDef NVIC_InitStructure;

	/* 使能 USART1 与 GPIOA 时钟 */
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);

	/* PA9 复用推挽输出，作为 TX */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	/* PA10 浮空输入，作为 RX */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	/* 串口参数配置 */
	USART_InitStructure.USART_BaudRate = bound;
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
	USART_Init(USART1, &USART_InitStructure);

	/* 开启接收非空中断 */
	USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);

	/* 配置 NVIC，使能串口1中断 */
	NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);

	/* 使能串口 */
	USART_Cmd(USART1, ENABLE);
}

/**
  * @brief  串口1中断服务函数：收到一个字节就原样发回，实现回响
  */
void USART1_IRQHandler(void)
{
	uint8_t data;

	if (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
	{
		/* 读取数据寄存器，同时清除 RXNE 标志 */
		data = (uint8_t)USART_ReceiveData(USART1);

		/* 原样发回 */
		USART_SendData(USART1, data);
		while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
	}
}

/**
  * @brief  printf 重定向到串口1
  * @note   需要在工程选项 Target 中勾选 Use MicroLIB
  */
int fputc(int ch, FILE *f)
{
	USART_SendData(USART1, (uint8_t)ch);
	while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
	return ch;
}
