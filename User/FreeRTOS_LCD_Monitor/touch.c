/**
  ******************************************************************************
  * @file    touch.c
  * @brief   XPT2046 电阻触摸屏驱动（软件模拟 SPI），配合 FreeRTOS 任务轮询
  ******************************************************************************
  * 接线（野火指南者 3.2 寸 ILI9341 屏模组，液晶接口 JP8）：
  *   TP_CS   -> PD13
  *   TP_CLK  -> PE0
  *   TP_MOSI -> PE2
  *   TP_MISO -> PE3
  *   TP_IRQ  -> PE4（有触摸时为低电平）
  *
  * 说明：本驱动只做“有没有被点一下”的判定，用于实现“点屏幕 = 按 K1 切屏”。
  *       若要拿来做画板之类的应用，需先用 Touch_Calibrate 做四点校准。
  ******************************************************************************
  */

#include "touch.h"

/* ---------------------------- 引脚定义 ---------------------------- */
#define TP_CS_PORT      GPIOD
#define TP_CS_PIN       GPIO_Pin_13
#define TP_CLK_PORT     GPIOE
#define TP_CLK_PIN      GPIO_Pin_0
#define TP_MOSI_PORT    GPIOE
#define TP_MOSI_PIN     GPIO_Pin_2
#define TP_MISO_PORT    GPIOE
#define TP_MISO_PIN     GPIO_Pin_3
#define TP_IRQ_PORT     GPIOE
#define TP_IRQ_PIN      GPIO_Pin_4

#define TP_CS_LOW()     GPIO_ResetBits(TP_CS_PORT, TP_CS_PIN)
#define TP_CS_HIGH()    GPIO_SetBits(TP_CS_PORT, TP_CS_PIN)
#define TP_CLK_LOW()    GPIO_ResetBits(TP_CLK_PORT, TP_CLK_PIN)
#define TP_CLK_HIGH()   GPIO_SetBits(TP_CLK_PORT, TP_CLK_PIN)
#define TP_MOSI_LOW()   GPIO_ResetBits(TP_MOSI_PORT, TP_MOSI_PIN)
#define TP_MOSI_HIGH()  GPIO_SetBits(TP_MOSI_PORT, TP_MOSI_PIN)
#define TP_MISO_READ()  GPIO_ReadInputDataBit(TP_MISO_PORT, TP_MISO_PIN)
#define TP_IS_DOWN()    (GPIO_ReadInputDataBit(TP_IRQ_PORT, TP_IRQ_PIN) == Bit_RESET)

/* ---------------------------- 命令与参数 ---------------------------- */
#define TP_CMD_X        0x90		/* 测 X 方向（Y+ 通道采样） */
#define TP_CMD_Y        0xD0		/* 测 Y 方向（X+ 通道采样） */

#define TP_ADC_MIN      60			/* 有效 ADC 下限，超出认为是干扰 */
#define TP_ADC_MAX      4040		/* 有效 ADC 上限 */
#define TP_PRESS_CNT    3			/* 连续 3 次（约 60ms）按下才算一次点击 */

/* 默认的原始值范围（未校准时用，够判断“点没点”，坐标仅供演示） */
static uint16_t s_x_min = 220, s_x_max = 3850;
static uint16_t s_y_min = 260, s_y_max = 3820;

static uint8_t  s_swap = 0, s_inv_x = 0, s_inv_y = 0;
static uint16_t s_raw_x = 0, s_raw_y = 0;
static uint8_t  s_cnt = 0, s_hold = 0;

/* ---------------------------- 底层时序 ---------------------------- */
static void TP_Delay(void)
{
	volatile uint8_t i = 30;
	while (i--)
	{
		__NOP();
	}
}

static void TP_WriteCmd(uint8_t cmd)
{
	uint8_t i;

	TP_CLK_LOW();
	for (i = 0; i < 8; i++)
	{
		if (cmd & 0x80)
		{
			TP_MOSI_HIGH();
		}
		else
		{
			TP_MOSI_LOW();
		}
		cmd <<= 1;

		TP_Delay();
		TP_CLK_HIGH();
		TP_Delay();
		TP_CLK_LOW();
	}
}

static uint16_t TP_ReadData(void)
{
	uint8_t  i;
	uint16_t v = 0;

	TP_MOSI_LOW();
	for (i = 0; i < 12; i++)
	{
		TP_CLK_HIGH();
		TP_Delay();
		TP_CLK_LOW();

		v <<= 1;
		if (TP_MISO_READ() != Bit_RESET)
		{
			v |= 0x0001;
		}
		TP_Delay();
	}
	return v;
}

static uint16_t TP_ReadAdc(uint8_t cmd)
{
	uint16_t v;

	TP_CS_LOW();
	TP_Delay();
	TP_WriteCmd(cmd);
	v = TP_ReadData();
	TP_CS_HIGH();

	return v;
}

/* ---------------------------- 对外接口 ---------------------------- */
void Touch_Init(void)
{
	GPIO_InitTypeDef g;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOE | RCC_APB2Periph_GPIOD, ENABLE);

	g.GPIO_Speed = GPIO_Speed_50MHz;
	g.GPIO_Mode  = GPIO_Mode_Out_PP;
	g.GPIO_Pin   = TP_CS_PIN;		GPIO_Init(TP_CS_PORT,   &g);
	g.GPIO_Pin   = TP_CLK_PIN;		GPIO_Init(TP_CLK_PORT,  &g);
	g.GPIO_Pin   = TP_MOSI_PIN;		GPIO_Init(TP_MOSI_PORT, &g);

	g.GPIO_Mode  = GPIO_Mode_IPU;
	g.GPIO_Pin   = TP_MISO_PIN;		GPIO_Init(TP_MISO_PORT, &g);
	g.GPIO_Pin   = TP_IRQ_PIN;		GPIO_Init(TP_IRQ_PORT,  &g);

	TP_CS_HIGH();
	TP_CLK_LOW();
	TP_MOSI_LOW();

	s_cnt  = 0;
	s_hold = 0;
}

uint8_t Touch_ReadRaw(uint16_t *x, uint16_t *y)
{
	uint16_t rx = 0, ry = 0;
	uint8_t  i;

	for (i = 0; i < 3; i++)
	{
		rx += TP_ReadAdc(TP_CMD_X);
		ry += TP_ReadAdc(TP_CMD_Y);
	}
	rx = (uint16_t)(rx / 3);
	ry = (uint16_t)(ry / 3);

	if ((rx < TP_ADC_MIN) || (rx > TP_ADC_MAX) || (ry < TP_ADC_MIN) || (ry > TP_ADC_MAX))
	{
		return 0;
	}

	s_raw_x = rx;
	s_raw_y = ry;

	if (x != 0)
	{
		*x = rx;
	}
	if (y != 0)
	{
		*y = ry;
	}

	return 1;
}

uint8_t Touch_Scan(void)
{
	uint16_t x, y;

	/* 松开：清状态，等下一次按下 */
	if (TP_IS_DOWN() == 0)
	{
		s_cnt  = 0;
		s_hold = 0;
		return 0;
	}

	if (s_cnt < TP_PRESS_CNT)
	{
		s_cnt++;
	}

	/* 连续按下确认 + 一次按下只报一次（s_hold 锁存，松手才复位） */
	if ((s_cnt >= TP_PRESS_CNT) && (s_hold == 0))
	{
		if (Touch_ReadRaw(&x, &y))
		{
			s_hold = 1;
			return 1;
		}
	}

	return 0;
}

void Touch_RawToScreen(uint16_t rx, uint16_t ry, uint16_t *sx, uint16_t *sy)
{
	int32_t a = rx, b = ry;
	int32_t px, py;

	if (s_swap)
	{
		a = ry;
		b = rx;
	}

	if (a < (int32_t)s_x_min) a = s_x_min;
	if (a > (int32_t)s_x_max) a = s_x_max;
	if (b < (int32_t)s_y_min) b = s_y_min;
	if (b > (int32_t)s_y_max) b = s_y_max;

	px = (a - s_x_min) * (TOUCH_WIDTH  - 1) / (int32_t)(s_x_max - s_x_min);
	py = (b - s_y_min) * (TOUCH_HEIGHT - 1) / (int32_t)(s_y_max - s_y_min);

	if (s_inv_x)
	{
		px = (TOUCH_WIDTH - 1) - px;
	}
	if (s_inv_y)
	{
		py = (TOUCH_HEIGHT - 1) - py;
	}

	if (sx != 0)
	{
		*sx = (uint16_t)px;
	}
	if (sy != 0)
	{
		*sy = (uint16_t)py;
	}
}

void Touch_Calibrate(uint16_t x_min, uint16_t x_max, uint16_t y_min, uint16_t y_max)
{
	if (x_max > x_min)
	{
		s_x_min = x_min;
		s_x_max = x_max;
	}
	if (y_max > y_min)
	{
		s_y_min = y_min;
		s_y_max = y_max;
	}
}

void Touch_SetOrientation(uint8_t swap, uint8_t inv_x, uint8_t inv_y)
{
	s_swap  = swap;
	s_inv_x = inv_x;
	s_inv_y = inv_y;
}

uint16_t Touch_LastRawX(void)
{
	return s_raw_x;
}

uint16_t Touch_LastRawY(void)
{
	return s_raw_y;
}
