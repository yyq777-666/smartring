#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"

/**
  * 野火指南者 板载 DHT11 接口（原理图 U16）
  * 1 - VCC(3.3V)   2 - DATA -> PE6   3 - NC   4 - GND
  * DATA 线上已有 4.7K 上拉电阻到 3.3V
  *
  * 注意：这是 FreeRTOS 版本
  *   1) 20ms 起始信号用 vTaskDelay，不阻塞其它任务
  *   2) 应答 + 40 位数据这段约 5ms 要一次性读完，期间关中断（taskENTER_CRITICAL）
  *   3) 微秒延时用 TIM4 计数，不用 SysTick（SysTick 已经给 FreeRTOS 当心跳了）
  */
#define DHT11_GPIO_PORT		GPIOE
#define DHT11_GPIO_PIN		GPIO_Pin_6
#define DHT11_GPIO_CLK		RCC_APB2Periph_GPIOE

/* DHT11_Read 返回值 */
#define DHT11_OK				0		/* 读取成功 */
#define DHT11_ERR_NO_RESPONSE	1		/* 传感器无应答 */
#define DHT11_ERR_TIMEOUT		2		/* 等待电平超时 */
#define DHT11_ERR_CHECKSUM		3		/* 校验和不正确 */
#define DHT11_ERR_PARAM			4		/* 入参为空 */

typedef struct
{
	uint8_t humi_int;		/* 湿度整数部分，单位 %RH */
	uint8_t humi_dec;		/* 湿度小数部分 */
	uint8_t temp_int;		/* 温度整数部分，单位 ℃ */
	uint8_t temp_dec;		/* 温度小数部分 */
	uint8_t temp_sign;		/* 符号：1 表示负温度，0 表示正温度 */
	uint8_t check_sum;		/* 校验字节 */
} DHT11_DataTypeDef;

/* 初始化（内部会等 1.2s 让传感器稳定，只能在任务里调用） */
void DHT11_Init(void);

/* 读一次温湿度，两次读取间隔要大于 1s */
uint8_t DHT11_Read(DHT11_DataTypeDef *data);

/* 基于 TIM4 的微秒延时 */
void DHT11_DelayUs(uint32_t us);

#endif /* __DHT11_H */
