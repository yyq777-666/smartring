#include "usart.h"

/* 串口接收到的字节 + 收到新数据的标志（中断里写，main 里读） */
static volatile uint8_t s_rx_data = 0;
static volatile uint8_t s_rx_flag = 0;

/**
  * @brief  USART1 初始化：115200-8-N-1，开启接收中断
  * @param  bound：波特率，例如 115200
  */
void USART1_Init(uint32_t bound)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	USART_InitTypeDef USART_InitStructure;
	NVIC_InitTypeDef NVIC_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

	/* TX：PA9 复用推挽输出 */
	GPIO_InitStructure.GPIO_Pin = USART1_TX_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(USART1_PORT, &GPIO_InitStructure);

	/* RX：PA10 浮空输入 */
	GPIO_InitStructure.GPIO_Pin = USART1_RX_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
	GPIO_Init(USART1_PORT, &GPIO_InitStructure);

	USART_InitStructure.USART_BaudRate = bound;
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
	USART_Init(USART1, &USART_InitStructure);

	/* 开启接收非空中断 RXNE */
	USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);

	NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);

	USART_Cmd(USART1, ENABLE);
}

/**
  * @brief  查询是否有新收到的数据
  * @retval 1：有新数据；0：没有
  */
uint8_t USART1_HasData(void)
{
	return s_rx_flag;
}

/**
  * @brief  取出收到的字节，同时清标志
  */
uint8_t USART1_GetData(void)
{
	s_rx_flag = 0;

	return s_rx_data;
}

/**
  * @brief  串口接收中断：每收到一个字节进一次
  * @note   只负责收数据、置标志，解析放到 main 里做
  */
void USART1_IRQHandler(void)
{
	if (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
	{
		s_rx_data = (uint8_t)USART_ReceiveData(USART1);	/* 读 DR 会自动清 RXNE */
		s_rx_flag = 1;
	}
}

/**
  * @brief  printf 重定向到 USART1（需要勾选 Use MicroLIB）
  */
int fputc(int ch, FILE *f)
{
	USART_SendData(USART1, (uint8_t)ch);

	while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);

	return ch;
}
