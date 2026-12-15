#include "led.h"

/* 当前颜色（七色循环用） */
static uint8_t s_led_color = LED_COLOR_OFF;

/**
  * @brief  七彩灯初始化：PB5(R)、PB0(G)、PB1(B) 推挽输出
  * @note   共阳极接 3V3，所以先输出高电平，灯全灭
  */
void LED_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

	GPIO_InitStructure.GPIO_Pin = LED_R_PIN | LED_G_PIN | LED_B_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &GPIO_InitStructure);

	LED_AllOff();
}

/**
  * @brief  设置 RGB 三路亮灭（1 亮 0 灭）
  * @note   引脚低电平点亮，所以这里取反输出
  */
void LED_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
	if (r)	{ LED_R_ON();  } else { LED_R_OFF(); }
	if (g)	{ LED_G_ON();  } else { LED_G_OFF(); }
	if (b)	{ LED_B_ON();  } else { LED_B_OFF(); }
}

/**
  * @brief  三色全灭
  */
void LED_AllOff(void)
{
	s_led_color = LED_COLOR_OFF;
	LED_R_OFF();
	LED_G_OFF();
	LED_B_OFF();
}

/**
  * @brief  切换到下一种颜色：红 -> 绿 -> 蓝 -> 黄 -> 紫 -> 青 -> 白 -> 红 ...
  * @note   由 K1 的外部中断标志在 main 中调用
  */
void LED_NextColor(void)
{
	s_led_color++;

	if (s_led_color > LED_COLOR_WHITE)
	{
		s_led_color = LED_COLOR_RED;
	}

	switch (s_led_color)
	{
		case LED_COLOR_RED:		LED_SetColor(1, 0, 0);	break;	/* 红 */
		case LED_COLOR_GREEN:	LED_SetColor(0, 1, 0);	break;	/* 绿 */
		case LED_COLOR_BLUE:	LED_SetColor(0, 0, 1);	break;	/* 蓝 */
		case LED_COLOR_YELLOW:	LED_SetColor(1, 1, 0);	break;	/* 黄 */
		case LED_COLOR_PURPLE:	LED_SetColor(1, 0, 1);	break;	/* 紫 */
		case LED_COLOR_CYAN:	LED_SetColor(0, 1, 1);	break;	/* 青 */
		case LED_COLOR_WHITE:	LED_SetColor(1, 1, 1);	break;	/* 白 */
		default:				LED_AllOff();			break;
	}
}

/**
  * @brief  读取当前颜色编号
  */
uint8_t LED_GetColor(void)
{
	return s_led_color;
}
