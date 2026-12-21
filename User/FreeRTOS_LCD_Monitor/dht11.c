#include "dht11.h"
#include "FreeRTOS.h"
#include "task.h"

/* 读引脚电平 / 写引脚电平 */
#define DHT11_READ_PIN()		GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN)
#define DHT11_WRITE_PIN(x)		GPIO_WriteBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN, (BitAction)(x))

/* 用 TIM4 做 1us 计数：72MHz / 72 = 1MHz，一个计数刚好 1us */
#define DHT11_TIM				TIM4
#define DHT11_TIM_CLK			RCC_APB1Periph_TIM4
#define DHT11_TIM_PSC			(SystemCoreClock / 1000000 - 1)

/**
  * @brief  基于 TIM4 的微秒级延时
  * @note   不能用 SysTick：SysTick 已经是 FreeRTOS 的心跳了
  */
void DHT11_DelayUs(uint32_t us)
{
	uint16_t start = (uint16_t)DHT11_TIM->CNT;

	while ((uint16_t)(DHT11_TIM->CNT - start) < (uint16_t)us)
	{
	}
}

static void DHT11_TimerInit(void)
{
	TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;

	RCC_APB1PeriphClockCmd(DHT11_TIM_CLK, ENABLE);

	TIM_TimeBaseStructure.TIM_Period        = 0xFFFF;
	TIM_TimeBaseStructure.TIM_Prescaler     = (uint16_t)DHT11_TIM_PSC;
	TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
	TIM_TimeBaseStructure.TIM_CounterMode   = TIM_CounterMode_Up;
	TIM_TimeBaseInit(DHT11_TIM, &TIM_TimeBaseStructure);

	TIM_Cmd(DHT11_TIM, ENABLE);
}

/* 开漏输出：写 1 就是释放总线（板上有上拉） */
static void DHT11_PinOutput(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_OD;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

/* 上拉输入：读传感器返回的电平 */
static void DHT11_PinInput(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

/**
  * @brief  等引脚变成指定电平，带超时
  * @retval 0 等到了，1 超时
  */
static uint8_t DHT11_WaitLevel(BitAction level, uint16_t timeout_us)
{
	uint16_t start = (uint16_t)DHT11_TIM->CNT;

	while (DHT11_READ_PIN() != (uint8_t)level)
	{
		if ((uint16_t)(DHT11_TIM->CNT - start) > timeout_us)
		{
			return 1;
		}
	}

	return 0;
}

/**
  * @brief  读 1 位：每位的低电平结束后，40us 后还是高电平就是 1
  */
static uint8_t DHT11_ReadBit(uint8_t *bit)
{
	if (DHT11_WaitLevel(Bit_SET, 100) != 0)		/* 等 50us 低电平结束 */
	{
		return 1;
	}

	DHT11_DelayUs(40);
	if (DHT11_READ_PIN() == Bit_SET)
	{
		*bit = 1;
		if (DHT11_WaitLevel(Bit_RESET, 100) != 0)	/* 等 70us 高电平结束 */
		{
			return 1;
		}
	}
	else
	{
		*bit = 0;
	}

	return 0;
}

void DHT11_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);

	GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);

	DHT11_TimerInit();

	/* 上电后传感器要稳定 1s 以上，这里等 1.2s（任务调度器跑起来后才能调用） */
	vTaskDelay(pdMS_TO_TICKS(1200));
}

/**
  * @brief  读一次温湿度
  * @note   两次读取间隔要大于 1s，建议 2s
  */
uint8_t DHT11_Read(DHT11_DataTypeDef *data)
{
	uint8_t i;
	uint8_t bit = 0;
	uint8_t buf[5] = { 0, 0, 0, 0, 0 };
	uint8_t err = DHT11_OK;

	if (data == 0)
	{
		return DHT11_ERR_PARAM;
	}

	/* ---- 1. 主机拉低总线 20ms（要求 18~30ms）----
	 * 用 vTaskDelay，这 20ms 里其它任务照常运行 */
	DHT11_PinOutput();
	DHT11_WRITE_PIN(Bit_RESET);
	vTaskDelay(pdMS_TO_TICKS(20));

	/* ---- 2. 释放总线：拉高 30us 后切成输入 ---- */
	DHT11_WRITE_PIN(Bit_SET);
	DHT11_DelayUs(30);

	/* ---- 3. 应答 + 40 位数据（约 5ms）必须一口气读完，关中断保证时序 ---- */
	taskENTER_CRITICAL();
	{
		DHT11_PinInput();

		if (DHT11_WaitLevel(Bit_RESET, 100) != 0)
		{
			err = DHT11_ERR_NO_RESPONSE;
		}
		else if (DHT11_WaitLevel(Bit_SET, 100) != 0)
		{
			err = DHT11_ERR_NO_RESPONSE;
		}
		else if (DHT11_WaitLevel(Bit_RESET, 100) != 0)
		{
			err = DHT11_ERR_NO_RESPONSE;
		}
		else
		{
			for (i = 0; i < 40; i++)
			{
				if (DHT11_ReadBit(&bit) != 0)
				{
					err = DHT11_ERR_TIMEOUT;
					break;
				}

				buf[i / 8] = (uint8_t)((buf[i / 8] << 1) | bit);
			}
		}
	}
	taskEXIT_CRITICAL();

	if (err != DHT11_OK)
	{
		DHT11_PinInput();
		return err;
	}

	/* ---- 4. 校验 ---- */
	if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
	{
		return DHT11_ERR_CHECKSUM;
	}

	/* ---- 5. 解析 ---- */
	data->humi_int   = buf[0];
	data->humi_dec   = buf[1];
	data->temp_int   = (uint8_t)(buf[2] & 0x7F);
	data->temp_dec   = buf[3];
	data->temp_sign  = ((buf[2] & 0x80) != 0) ? 1 : 0;
	data->check_sum  = buf[4];

	return DHT11_OK;
}

/*********************************************END OF FILE**********************/
