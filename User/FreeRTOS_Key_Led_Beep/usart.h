#ifndef __USART_H
#define __USART_H

#include "stm32f10x.h"
#include <stdio.h>

/**
  * 野火指南者 板载串口（USB转串口 CH340G）：
  * PA9  -> USART1_TX
  * PA10 -> USART1_RX
  */
#define USART1_PORT		GPIOA
#define USART1_TX_PIN	GPIO_Pin_9
#define USART1_RX_PIN	GPIO_Pin_10

void USART1_Init(uint32_t bound);
uint8_t USART1_HasData(void);
uint8_t USART1_GetData(void);

#endif /* __USART_H */
