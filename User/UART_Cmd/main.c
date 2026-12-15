#include "stm32f10x.h"
#include "systick.h"
#include "usart.h"
#include "led.h"
#include "beep.h"

/**
  * @brief  串口命令控制七彩灯与蜂鸣器
  * @note   用野火多功能调试助手发送单个字符（可带回车换行）：
  *         '0' -> 灯灭 + 蜂鸣器不响（全部复位）
  *         '1' -> 灯亮（红绿蓝三色全亮 = 白光）
  *         '2' -> 灯灭
  *         '3' -> 蜂鸣器响
  *         '4' -> 蜂鸣器不响
  *         SystemCoreClock = 72MHz，SysTick 作为 1ms 时基
  */
int main(void)
{
	uint8_t cmd;

	/* 中断优先级分组：2 位抢占、2 位子优先级 */
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

	SysTick_Init();		/* SysTick 1ms 中断，作为系统时基 */
	USART1_Init(115200);/* 串口：115200-8-N-1 */
	LED_Init();			/* 七彩灯 PB5/PB0/PB1，共阳低电平点亮 */
	BEEP_Init();		/* 蜂鸣器 PA8，高电平响 */

	/* 上电先全灭，再用 SysTick 延时等串口稳定后打印提示 */
	LED_AllOff();
	BEEP_OFF();
	SysTick_DelayMs(300);
	printf("\r\nUART CMD READY\r\n");
	printf("0:ALL OFF  1:LED ON  2:LED OFF  3:BEEP ON  4:BEEP OFF\r\n");

	while (1)
	{
		/* 串口中断收到一个字节后，这里统一解析 */
		if (USART1_HasData())
		{
			cmd = USART1_GetData();

			switch (cmd)
			{
				case '0':	/* 灯和蜂鸣器全部关掉 */
					LED_AllOff();
					BEEP_OFF();
					printf("CMD 0 -> LED OFF, BEEP OFF\r\n");
					break;

				case '1':	/* 灯亮：三色全亮即白光 */
					LED_SetColor(1, 1, 1);
					printf("CMD 1 -> LED ON\r\n");
					break;

				case '2':	/* 灯灭 */
					LED_AllOff();
					printf("CMD 2 -> LED OFF\r\n");
					break;

				case '3':	/* 蜂鸣器响（一直响，直到收到 4 或 0） */
					BEEP_ON();
					printf("CMD 3 -> BEEP ON\r\n");
					break;

				case '4':	/* 蜂鸣器不响 */
					BEEP_OFF();
					printf("CMD 4 -> BEEP OFF\r\n");
					break;

				default:	/* 回车、换行、空格等直接忽略 */
					break;
			}
		}
	}
}

/*********************************************END OF FILE**********************/
