#include "stm32f10x.h"
#include "systick.h"
#include "usart.h"
#include "dht11.h"

/* 错误码转提示文字 */
static const char *DHT11_ErrText(uint8_t err)
{
	switch (err)
	{
		case DHT11_ERR_NO_RESPONSE:
			return "No response! Check DATA(PE6) wiring / pull-up";
		case DHT11_ERR_TIMEOUT:
			return "Timeout! bus timing error";
		case DHT11_ERR_CHECKSUM:
			return "Checksum error! data dropped";
		case DHT11_ERR_PARAM:
			return "Invalid parameter";
		default:
			return "Unknown error";
	}
}

/**
  * @brief  主函数：每 2s 读一次 DHT11，通过串口 1 送到野火多功能调试助手
  * @note   连线：DHT11 插在板上 DHT11/DS18B20 接口（DATA -> PE6）
  *         USB 线接板载 USB 转串口，调试助手波特率 115200
  */
int main(void)
{
	DHT11_DataTypeDef dht11;
	uint8_t ret;
	uint8_t err_count = 0;
	uint32_t tick;

	/* 中断优先级分组：2 位抢占 + 2 位子优先级 */
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

	SysTick_Init();			/* 1ms 系统时基 */
	USART1_Init(115200);	/* 串口 115200-8-N-1 */

	printf("\r\n================================================\r\n");
	printf("        DHT11 Temp & Humidity Monitor\r\n");
	printf("        Board : Fire Guide STM32F103ZE\r\n");
	printf("        DHT11 : DATA -> PE6\r\n");
	printf("        UART1 : PA9(TX) / PA10(RX)  115200-8-N-1\r\n");
	printf("================================================\r\n");

	/* DHT11 初始化（内部等待 1.2s 上电稳定） */
	DHT11_Init();
	printf("DHT11 init done, start sampling ...\r\n\r\n");

	while (1)
	{
		ret = DHT11_Read(&dht11);
		tick = SysTick_GetTick();

		if (ret == DHT11_OK)
		{
			err_count = 0;

			/* 正常数据行 */
			printf("[%6u ms] Temp: %s%u.%u C   Humi: %u.%u %%RH\r\n",
				   (unsigned int)tick,
				   (dht11.temp_sign != 0) ? "-" : "",
				   (unsigned int)dht11.temp_int,
				   (unsigned int)dht11.temp_dec,
				   (unsigned int)dht11.humi_int,
				   (unsigned int)dht11.humi_dec);
		}
		else
		{
			err_count++;

			/* 错误行：连续出错时提示检查硬件 */
			printf("[%6u ms] Read failed (err=%u): %s\r\n",
				   (unsigned int)tick,
				   (unsigned int)ret,
				   DHT11_ErrText(ret));

			if (err_count >= 3)
			{
				err_count = 0;
				printf("          >> Check: DHT11 plugged in? VCC=3.3V? DATA on PE6?\r\n");
			}
		}

		/* DHT11 两次通信间隔必须大于 1s，这里取 2s 更稳定 */
		SysTick_DelayMs(2000);
	}
}
