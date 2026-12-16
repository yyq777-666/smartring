#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"

/**
  * 野火指南者 板载 DHT11/DS18B20 接口（原理图 U16）
  * 1 - VCC(3.3V)   2 - DATA -> PE6   3 - NC   4 - GND
  * DATA 线上已有 4.7K 上拉电阻到 3.3V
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

/* 温湿度数据结构体 */
typedef struct
{
	uint8_t humi_int;		/* 湿度整数部分，单位 %RH */
	uint8_t humi_dec;		/* 湿度小数部分 */
	uint8_t temp_int;		/* 温度整数部分，单位 ℃ */
	uint8_t temp_dec;		/* 温度小数部分 */
	uint8_t temp_sign;		/* 符号：1 表示负温度，0 表示正温度 */
	uint8_t check_sum;		/* 校验字节 */
} DHT11_DataTypeDef;

void DHT11_Init(void);
uint8_t DHT11_Read(DHT11_DataTypeDef *data);
void DHT11_DelayUs(uint32_t us);

#endif /* __DHT11_H */
