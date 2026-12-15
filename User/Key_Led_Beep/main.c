#include "stm32f10x.h"
#include "delay.h"
#include "led.h"
#include "beep.h"
#include "key.h"

/**
  * @brief  主函数
  *         功能：K1(PA0) 外部中断  -> 七彩灯切换颜色（红/绿/蓝/黄/紫/青/白 循环）
  *               K2(PC13) 外部中断 -> 蜂鸣器响一下（约 150ms）
  *         说明：中断服务函数里只置标志位，真正的动作在 main 的循环里完成
  */
int main(void)
{
	/* 中断优先级分组：2 位抢占优先级，2 位子优先级 */
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

	delay_init();		/* 延时函数初始化 */
	LED_Init();			/* 七彩灯 PB5/PB0/PB1 */
	BEEP_Init();		/* 蜂鸣器 PA8 */
	KEY_EXTI_Init();	/* K1(PA0)、K2(PC13) 外部中断 */

	while (1)
	{
		/* K1 按下：切换到下一种颜色 */
		if (g_key1_flag)
		{
			g_key1_flag = 0;
			LED_NextColor();
		}

		/* K2 按下：蜂鸣器响一下 */
		if (g_key2_flag)
		{
			g_key2_flag = 0;

			BEEP_ON();
			delay_ms(150);
			BEEP_OFF();
		}
	}
}

/*********************************************END OF FILE**********************/
