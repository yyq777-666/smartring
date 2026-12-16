#include "dht11.h"
#include "systick.h"

/* 读引脚电平 / 写引脚电平 */
#define DHT11_READ_PIN()		GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN)
#define DHT11_WRITE_PIN(x)		GPIO_WriteBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN, (BitAction)(x))

/* 用 TIM4 做 1us 计数：72MHz / 72 = 1MHz，一个计数刚好 1us */
#define DHT11_TIM				TIM4
#define DHT11_TIM_CLK			RCC_APB1Periph_TIM4
#define DHT11_TIM_PSC			(SystemCoreClock / 1000000 - 1)

/**
  * @brief  基于 TIM4 的微秒级延时
  * @param  us：延时微秒数（建议 1~1000）
  * @note   单总线时序要求 us 级精度，SysTick 的 1ms 中断无法满足，故用 TIM4 计数
  */
void DHT11_DelayUs(uint32_t us)
{
	uint16_t start = (uint16_t)DHT11_TIM->CNT;

	while ((uint16_t)(DHT11_TIM->CNT - start) < (uint16_t)us)
	{
		/* 忙等，1 个计数 = 1us */
	}
}

/**
  * @brief  初始化 TIM4 为 1us 递增计数器
  */
static void DHT11_TimerInit(void)
{
	TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;

	RCC_APB1PeriphClockCmd(DHT11_TIM_CLK, ENABLE);

	TIM_TimeBaseStructure.TIM_Period = 0xFFFF;				/* 16 位计数，溢出周期约 65ms */
	TIM_TimeBaseStructure.TIM_Prescaler = DHT11_TIM_PSC;	/* 分频到 1MHz */
	TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
	TIM_TimeBaseInit(DHT11_TIM, &TIM_TimeBaseStructure);

	TIM_Cmd(DHT11_TIM, ENABLE);
}

/**
  * @brief  把 DATA 引脚配置为开漏输出（主机驱动总线用）
  * @note   板上已有 4.7K 上拉，开漏输出写 1 即释放总线为高电平
  */
static void DHT11_PinOutput(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	GPIO_InitStructure.GPIO_Pin = DHT11_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

/**
  * @brief  把 DATA 引脚配置为上拉输入（主机释放总线、读传感器数据用）
  */
static void DHT11_PinInput(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	GPIO_InitStructure.GPIO_Pin = DHT11_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

/**
  * @brief  等待引脚电平变为指定值，带超时保护
  * @param  level：等待的目标电平
  * @param  timeout_us：超时时间，单位 us
  * @retval 0：等到了；1：超时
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
  * @brief  读 1 位数据
  * @param  bit：读到的位，0 或 1
  * @retval 0：成功；1：超时
  * @note   每一位都以 50us 低电平开始：高电平持续 26~28us 为 0，70us 为 1
  */
static uint8_t DHT11_ReadBit(uint8_t *bit)
{
	/* 等这一位开头的 50us 低电平结束 */
	if (DHT11_WaitLevel(Bit_SET, 100) != 0)
	{
		return 1;
	}

	/* 延时 40us 后采样：此时仍为高电平说明是数据 1 */
	DHT11_DelayUs(40);

	if (DHT11_READ_PIN() == Bit_SET)
	{
		*bit = 1;

		/* 等这一位剩余的高电平结束 */
		if (DHT11_WaitLevel(Bit_RESET, 100) != 0)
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

/**
  * @brief  DHT11 初始化
  * @note   上电后传感器需要至少 1s 稳定，这里等 1.2s
  */
void DHT11_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	/* 使能 GPIOE 时钟 */
	RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);

	/* 总线空闲状态：主机不驱动，引脚为上拉输入 */
	GPIO_InitStructure.GPIO_Pin = DHT11_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);

	/* 1us 计数器 */
	DHT11_TimerInit();

	/* 等待传感器上电稳定 */
	SysTick_DelayMs(1200);
}

/**
  * @brief  读一次温湿度
  * @param  data：存放结果的结构体指针
  * @retval DHT11_OK 或对应错误码
  * @note   两次读取间隔必须大于 1s，建议 2s
  */
uint8_t DHT11_Read(DHT11_DataTypeDef *data)
{
	uint8_t i;
	uint8_t bit = 0;
	uint8_t buf[5] = {0, 0, 0, 0, 0};

	if (data == 0)
	{
		return DHT11_ERR_PARAM;
	}

	/* ---- 1. 主机发送起始信号：拉低总线 20ms（要求 18~30ms）---- */
	DHT11_PinOutput();
	DHT11_WRITE_PIN(Bit_RESET);
	SysTick_DelayMs(20);

	/* ---- 2. 主机释放总线：拉高 30us 后转为输入 ---- */
	DHT11_WRITE_PIN(Bit_SET);
	DHT11_DelayUs(30);
	DHT11_PinInput();

	/* ---- 3. 等待 DHT11 应答：80us 低电平 + 80us 高电平 ---- */
	if (DHT11_WaitLevel(Bit_RESET, 100) != 0)	/* 等应答信号拉低 */
	{
		return DHT11_ERR_NO_RESPONSE;
	}
	if (DHT11_WaitLevel(Bit_SET, 100) != 0)		/* 等 80us 低电平结束 */
	{
		return DHT11_ERR_NO_RESPONSE;
	}
	if (DHT11_WaitLevel(Bit_RESET, 100) != 0)	/* 等 80us 高电平结束 */
	{
		return DHT11_ERR_NO_RESPONSE;
	}

	/* ---- 4. 连续读取 40 位数据，高位在前 ---- */
	for (i = 0; i < 40; i++)
	{
		if (DHT11_ReadBit(&bit) != 0)
		{
			return DHT11_ERR_TIMEOUT;
		}

		/* 每 8 位拼成一个字节 */
		buf[i / 8] = (uint8_t)((buf[i / 8] << 1) | bit);
	}

	/* ---- 5. 校验：前 4 字节之和的低 8 位应等于校验字节 ---- */
	if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
	{
		return DHT11_ERR_CHECKSUM;
	}

	/* ---- 6. 解析数据 ---- */
	data->humi_int = buf[0];
	data->humi_dec = buf[1];
	data->temp_int = (uint8_t)(buf[2] & 0x7F);		/* 最高位为符号位，先屏蔽 */
	data->temp_dec = buf[3];
	data->temp_sign = ((buf[2] & 0x80) != 0) ? 1 : 0;
	data->check_sum = buf[4];

	return DHT11_OK;
}
