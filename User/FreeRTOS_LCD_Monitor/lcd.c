#include "lcd.h"
#include "font_ascii.h"
#include "font_hz.h"
#include "font_name32.h"

/* ============================ 硬件引脚 ============================ */
#define ILI_CS_PORT		GPIOD
#define ILI_CS_PIN		GPIO_Pin_7
#define ILI_DC_PORT		GPIOD
#define ILI_DC_PIN		GPIO_Pin_11
#define ILI_WR_PORT		GPIOD
#define ILI_WR_PIN		GPIO_Pin_5
#define ILI_RD_PORT		GPIOD
#define ILI_RD_PIN		GPIO_Pin_4
#define ILI_RST_PORT	GPIOE
#define ILI_RST_PIN		GPIO_Pin_1
#define ILI_BK_PORT		GPIOD
#define ILI_BK_PIN		GPIO_Pin_12

/**
  * FSMC 访问地址：
  *   0x6000 0000        -> A16 输出低电平 -> LCD 的 DC/RS 为低 -> 写命令
  *   0x6002 0000        -> A16 输出高电平 -> LCD 的 DC/RS 为高 -> 写数据
  *   数据线是 16 位，HADDR 左移一位，所以 A16 对应内部地址的第 17 位
  *
  * 如果烧录后屏幕全白、串口打印的 ID 不是 0x9341，把下面这行改成 1 再编译一次
  * （说明你这块屏的 RS 极性接法与上面相反，交换命令/数据地址即可）
  */
#define LCD_SWAP_CMD_DATA	0

#if LCD_SWAP_CMD_DATA
#define ILI_CMD_ADDR	((volatile uint16_t *)0x60020000UL)
#define ILI_DATA_ADDR	((volatile uint16_t *)0x60000000UL)
#else
#define ILI_CMD_ADDR	((volatile uint16_t *)0x60000000UL)
#define ILI_DATA_ADDR	((volatile uint16_t *)0x60020000UL)
#endif

/* ILI9341 常用命令 */
#define ILI_CMD_SWRESET		0x01
#define ILI_CMD_SLPOUT		0x11
#define ILI_CMD_DISPON		0x29
#define ILI_CMD_CASET		0x2A	/* 列地址（X 窗口） */
#define ILI_CMD_PASET		0x2B	/* 行地址（Y 窗口） */
#define ILI_CMD_RAMWR		0x2C	/* 写显存 */
#define ILI_CMD_MADCTL		0x36	/* 扫描方向 */
#define ILI_CMD_PIXFMT		0x3A	/* 像素格式 */

/* 当前屏幕尺寸（随扫描方向变化，本工程固定竖屏 240x320） */
static uint16_t g_lcd_w = LCD_W;
static uint16_t g_lcd_h = LCD_H;

/* ============================ 底层读写 ============================ */
static void ILI_WriteCmd(uint16_t cmd)
{
	*ILI_CMD_ADDR = cmd;
}

static void ILI_WriteData(uint16_t dat)
{
	*ILI_DATA_ADDR = dat;
}

static uint16_t ILI_ReadData(void)
{
	return *ILI_DATA_ADDR;
}

/**
  * @brief  粗略延时（LCD 初始化时调度器还没跑起来，不能用 vTaskDelay）
  * @note   72MHz 下大约 1ms，只用于上电时序，精度要求不高
  */
static void LCD_DelayMs(uint32_t ms)
{
	volatile uint32_t i;

	while (ms--)
	{
		for (i = 0; i < 8000; i++)
		{
		}
	}
}

/* ============================ 初始化 ============================ */
/**
  * @brief  配置 LCD 用到的所有 GPIO
  * @note   FSMC 信号线用复用推挽，复位脚和背光脚用普通推挽
  */
static void LCD_GPIO_Config(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE, ENABLE);

	/* ---- 数据线 D0~D15 ---- */
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;

	/* D0=PD14  D1=PD15  D2=PD0  D3=PD1  D13=PD8  D14=PD9  D15=PD10 */
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 |
	                              GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 |
	                              GPIO_Pin_14 | GPIO_Pin_15;
	GPIO_Init(GPIOD, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_7 | GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 |
	                              GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 |
	                              GPIO_Pin_15;
	GPIO_Init(GPIOE, &GPIO_InitStructure);

	/* ---- 控制线 CS(PD7) / DC(PD11) / WR(PD5) / RD(PD4) ---- */
	GPIO_InitStructure.GPIO_Pin = ILI_CS_PIN | ILI_DC_PIN | ILI_WR_PIN | ILI_RD_PIN;
	GPIO_Init(GPIOD, &GPIO_InitStructure);

	/* ---- 复位脚 PE1：普通推挽 ---- */
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Pin  = ILI_RST_PIN;
	GPIO_Init(ILI_RST_PORT, &GPIO_InitStructure);

	/* ---- 背光 PD12：普通推挽，低电平点亮 ---- */
	GPIO_InitStructure.GPIO_Pin = ILI_BK_PIN;
	GPIO_Init(ILI_BK_PORT, &GPIO_InitStructure);
}

/**
  * @brief  把 FSMC 配置成异步 NOR FLASH 模式 B，用来模拟 8080 并口时序
  */
static void LCD_FSMC_Config(void)
{
	FSMC_NORSRAMInitTypeDef     FSMC_NORSRAMInitStructure;
	FSMC_NORSRAMTimingInitTypeDef readWriteTiming;

	RCC_AHBPeriphClockCmd(RCC_AHBPeriph_FSMC, ENABLE);

	readWriteTiming.FSMC_AddressSetupTime      = 0x01;	/* ADDSET = 1，地址建立时间 */
	readWriteTiming.FSMC_DataSetupTime         = 0x04;	/* DATAST = 4，数据建立时间 */
	readWriteTiming.FSMC_AccessMode            = FSMC_AccessMode_B;
	readWriteTiming.FSMC_AddressHoldTime       = 0x00;
	readWriteTiming.FSMC_BusTurnAroundDuration = 0x00;
	readWriteTiming.FSMC_CLKDivision           = 0x00;
	readWriteTiming.FSMC_DataLatency           = 0x00;

	FSMC_NORSRAMInitStructure.FSMC_Bank                  = FSMC_Bank1_NORSRAM1;
	FSMC_NORSRAMInitStructure.FSMC_DataAddressMux        = FSMC_DataAddressMux_Disable;
	FSMC_NORSRAMInitStructure.FSMC_MemoryType            = FSMC_MemoryType_NOR;
	FSMC_NORSRAMInitStructure.FSMC_MemoryDataWidth       = FSMC_MemoryDataWidth_16b;
	FSMC_NORSRAMInitStructure.FSMC_BurstAccessMode       = FSMC_BurstAccessMode_Disable;
	FSMC_NORSRAMInitStructure.FSMC_WaitSignalPolarity    = FSMC_WaitSignalPolarity_Low;
	FSMC_NORSRAMInitStructure.FSMC_WrapMode              = FSMC_WrapMode_Disable;
	FSMC_NORSRAMInitStructure.FSMC_WaitSignalActive      = FSMC_WaitSignalActive_BeforeWaitState;
	FSMC_NORSRAMInitStructure.FSMC_WriteOperation        = FSMC_WriteOperation_Enable;
	FSMC_NORSRAMInitStructure.FSMC_WaitSignal            = FSMC_WaitSignal_Disable;
	FSMC_NORSRAMInitStructure.FSMC_ExtendedMode          = FSMC_ExtendedMode_Disable;
	FSMC_NORSRAMInitStructure.FSMC_WriteBurst            = FSMC_WriteBurst_Disable;
	FSMC_NORSRAMInitStructure.FSMC_ReadWriteTimingStruct = &readWriteTiming;
	FSMC_NORSRAMInitStructure.FSMC_WriteTimingStruct     = &readWriteTiming;

	FSMC_NORSRAMInit(&FSMC_NORSRAMInitStructure);
	FSMC_NORSRAMCmd(FSMC_Bank1_NORSRAM1, ENABLE);
}

/**
  * @brief  设置显示窗口
  */
static void LCD_OpenWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
	uint16_t x1 = (uint16_t)(x + w - 1);
	uint16_t y1 = (uint16_t)(y + h - 1);

	ILI_WriteCmd(ILI_CMD_CASET);
	ILI_WriteData((uint16_t)(x >> 8));
	ILI_WriteData((uint16_t)(x & 0xFF));
	ILI_WriteData((uint16_t)(x1 >> 8));
	ILI_WriteData((uint16_t)(x1 & 0xFF));

	ILI_WriteCmd(ILI_CMD_PASET);
	ILI_WriteData((uint16_t)(y >> 8));
	ILI_WriteData((uint16_t)(y & 0xFF));
	ILI_WriteData((uint16_t)(y1 >> 8));
	ILI_WriteData((uint16_t)(y1 & 0xFF));

	ILI_WriteCmd(ILI_CMD_RAMWR);
}

/**
  * @brief  设置 GRAM 扫描方向
  * @param  mode 0~7，本工程用 6（竖屏，从左到右、从上到下）
  */
static void LCD_SetScan(uint8_t mode)
{
	if (mode > 7)
	{
		mode = 6;
	}

	if ((mode % 2) == 0)
	{
		g_lcd_w = 240;
		g_lcd_h = 320;
	}
	else
	{
		g_lcd_w = 320;
		g_lcd_h = 240;
	}

	ILI_WriteCmd(ILI_CMD_MADCTL);
	ILI_WriteData((uint16_t)(0x08 | (mode << 5)));	/* 0x08：BGR 顺序 */
}

/**
  * @brief  写入 ILI9341 初始化参数
  */
static void LCD_REG_Config(void)
{
	ILI_WriteCmd(0xCF);
	ILI_WriteData(0x00); ILI_WriteData(0xC1); ILI_WriteData(0x30);

	ILI_WriteCmd(0xED);
	ILI_WriteData(0x64); ILI_WriteData(0x03); ILI_WriteData(0x12); ILI_WriteData(0x81);

	ILI_WriteCmd(0xE8);
	ILI_WriteData(0x85); ILI_WriteData(0x00); ILI_WriteData(0x78);

	ILI_WriteCmd(0xCB);
	ILI_WriteData(0x39); ILI_WriteData(0x2C); ILI_WriteData(0x00);
	ILI_WriteData(0x34); ILI_WriteData(0x02);

	ILI_WriteCmd(0xF7);
	ILI_WriteData(0x20);

	ILI_WriteCmd(0xEA);
	ILI_WriteData(0x00); ILI_WriteData(0x00);

	ILI_WriteCmd(0xC0);	/* 电源控制 1 */
	ILI_WriteData(0x23);

	ILI_WriteCmd(0xC1);	/* 电源控制 2 */
	ILI_WriteData(0x10);

	ILI_WriteCmd(0xC5);	/* VCOM 控制 1 */
	ILI_WriteData(0x3E); ILI_WriteData(0x28);

	ILI_WriteCmd(0xC7);	/* VCOM 控制 2 */
	ILI_WriteData(0x86);

	ILI_WriteCmd(ILI_CMD_PIXFMT);
	ILI_WriteData(0x55);	/* 16 位 RGB565 */

	ILI_WriteCmd(0xB1);	/* 帧率 */
	ILI_WriteData(0x00); ILI_WriteData(0x18);

	ILI_WriteCmd(0xB6);	/* 显示功能控制 */
	ILI_WriteData(0x08); ILI_WriteData(0x82); ILI_WriteData(0x27);

	ILI_WriteCmd(0xF2);	/* 关闭 3Gamma */
	ILI_WriteData(0x00);

	ILI_WriteCmd(0x26);	/* Gamma 曲线 1 */
	ILI_WriteData(0x01);

	ILI_WriteCmd(0xE0);	/* 正极 Gamma */
	ILI_WriteData(0x0F); ILI_WriteData(0x31); ILI_WriteData(0x2B); ILI_WriteData(0x0C);
	ILI_WriteData(0x0E); ILI_WriteData(0x08); ILI_WriteData(0x4E); ILI_WriteData(0xF1);
	ILI_WriteData(0x37); ILI_WriteData(0x07); ILI_WriteData(0x10); ILI_WriteData(0x03);
	ILI_WriteData(0x0E); ILI_WriteData(0x09); ILI_WriteData(0x00);

	ILI_WriteCmd(0xE1);	/* 负极 Gamma */
	ILI_WriteData(0x00); ILI_WriteData(0x0E); ILI_WriteData(0x14); ILI_WriteData(0x03);
	ILI_WriteData(0x11); ILI_WriteData(0x07); ILI_WriteData(0x31); ILI_WriteData(0xC1);
	ILI_WriteData(0x48); ILI_WriteData(0x08); ILI_WriteData(0x0F); ILI_WriteData(0x0C);
	ILI_WriteData(0x31); ILI_WriteData(0x36); ILI_WriteData(0x0F);

	ILI_WriteCmd(ILI_CMD_SLPOUT);	/* 退出睡眠 */
	LCD_DelayMs(120);

	ILI_WriteCmd(ILI_CMD_DISPON);	/* 开显示 */
	LCD_DelayMs(20);
}

/**
  * @brief  硬件复位
  */
static void LCD_Reset(void)
{
	GPIO_ResetBits(ILI_RST_PORT, ILI_RST_PIN);
	LCD_DelayMs(10);
	GPIO_SetBits(ILI_RST_PORT, ILI_RST_PIN);
	LCD_DelayMs(120);
}

/**
  * @brief  读 LCD 控制器 ID，正常应为 0x9341
  * @note   可以用来判断接线（命令/数据地址）是否正确
  */
uint16_t LCD_ReadID(void)
{
	uint16_t id1, id2;

	ILI_WriteCmd(0x04);		/* Read Display Identification Information */
	ILI_ReadData();			/* 空读一次 */
	id1 = (uint16_t)(ILI_ReadData() & 0xFF);	/* 第 1 字节，固定 0x00 */
	id2 = (uint16_t)(ILI_ReadData() & 0xFF);	/* 第 2 字节，固定 0x93 */

	(void)id1;		/* 0x00 用不上，保留只是为了对齐手册的时序 */

	/* 第 3 字节 0x41，和 0x93 拼起来就是 0x9341 */
	return (uint16_t)((id2 << 8) | (ILI_ReadData() & 0xFF));
}

/**
  * @brief  LCD 初始化
  */
void LCD_Init(void)
{
	LCD_GPIO_Config();
	LCD_FSMC_Config();

	/* 背光脚先拉高（灭），复位完再点亮 */
	GPIO_SetBits(ILI_BK_PORT, ILI_BK_PIN);

	LCD_Reset();
	LCD_REG_Config();

	LCD_SetScan(6);					/* 竖屏 240x320 */
	LCD_Clear(LCD_WHITE);

	/* 低电平点亮背光 */
	GPIO_ResetBits(ILI_BK_PORT, ILI_BK_PIN);
}

/* ============================ 绘图 ============================ */
/**
  * @brief  用单一颜色填满整屏
  */
void LCD_Clear(uint16_t color)
{
	uint32_t n = (uint32_t)g_lcd_w * g_lcd_h;

	LCD_OpenWindow(0, 0, g_lcd_w, g_lcd_h);

	while (n--)
	{
		ILI_WriteData(color);
	}
}

/**
  * @brief  填充矩形
  */
void LCD_Fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
	uint32_t n;

	if ((x >= g_lcd_w) || (y >= g_lcd_h) || (w == 0) || (h == 0))
	{
		return;
	}

	if ((x + w) > g_lcd_w)
	{
		w = (uint16_t)(g_lcd_w - x);
	}
	if ((y + h) > g_lcd_h)
	{
		h = (uint16_t)(g_lcd_h - y);
	}

	LCD_OpenWindow(x, y, w, h);

	n = (uint32_t)w * h;
	while (n--)
	{
		ILI_WriteData(color);
	}
}

/**
  * @brief  画一个点
  */
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
	if ((x >= g_lcd_w) || (y >= g_lcd_h))
	{
		return;
	}

	LCD_OpenWindow(x, y, 1, 1);
	ILI_WriteData(color);
}

/**
  * @brief  画一条水平线（用来做分隔线）
  */
void LCD_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color)
{
	LCD_Fill(x, y, w, 1, color);
}

/**
  * @brief  画一个点阵字模
  * @param  data 字模数据，逐行存放，每行 bytes_per_row 字节，MSB 在左
  */
static void LCD_DrawGlyph(uint16_t x, uint16_t y, const unsigned char *data,
                          uint8_t w, uint8_t h, uint8_t bytes_per_row,
                          uint16_t fg, uint16_t bg, uint8_t scale)
{
	uint8_t row, col;
	unsigned char bits;

	if (scale == 0)
	{
		scale = 1;
	}

	/* 先把整块底色刷掉，避免残影 */
	LCD_Fill(x, y, (uint16_t)(w * scale), (uint16_t)(h * scale), bg);

	for (row = 0; row < h; row++)
	{
		for (col = 0; col < w; col++)
		{
			bits = data[row * bytes_per_row + (col >> 3)];

			if ((bits & (0x80 >> (col & 0x07))) == 0)
			{
				continue;
			}

			if (scale == 1)
			{
				LCD_DrawPoint((uint16_t)(x + col), (uint16_t)(y + row), fg);
			}
			else
			{
				LCD_Fill((uint16_t)(x + col * scale),
				         (uint16_t)(y + row * scale),
				         scale, scale, fg);
			}
		}
	}
}

/**
  * @brief  显示一段文本（ASCII + 汉字混排）
  * @param  str 字符串，汉字需要是 GBK 编码（Keil 里直接写中文即可）
  * @retval 显示结束后的 X 坐标
  */
uint16_t LCD_ShowText(uint16_t x, uint16_t y, const char *str,
                      uint16_t fg, uint16_t bg, uint8_t scale)
{
	uint8_t ch;
	uint16_t code;
	const HZ16_TypeDef *hz;

	if (str == 0)
	{
		return x;
	}

	while (*str != 0)
	{
		ch = (uint8_t)(*str);

		if (ch < 0x80)
		{
			/* ---- ASCII：8x16 ---- */
			if ((ch < 0x20) || (ch > 0x7E))
			{
				ch = ' ';
			}

			LCD_DrawGlyph(x, y, asc8x16[ch - 0x20], 8, 16, 1, fg, bg, scale);
			x = (uint16_t)(x + 8 * scale);
			str++;
		}
		else
		{
			/* ---- 汉字：GBK 两字节 ---- */
			code = (uint16_t)((uint16_t)ch << 8);
			str++;

			if (*str == 0)
			{
				break;
			}

			code |= (uint16_t)(uint8_t)(*str);
			str++;

			hz = HZ16_Find(code);
			if (hz != 0)
			{
				LCD_DrawGlyph(x, y, hz->data, 16, 16, 2, fg, bg, scale);
			}
			else
			{
				/* 字库里没有这个字：画个方框，提示缺字 */
				LCD_Fill(x, y, (uint16_t)(16 * scale), (uint16_t)(16 * scale), bg);
				LCD_DrawHLine(x, y, (uint16_t)(16 * scale), fg);
				LCD_DrawHLine(x, (uint16_t)(y + 16 * scale - 1), (uint16_t)(16 * scale), fg);
				LCD_Fill(x, y, 1, (uint16_t)(16 * scale), fg);
				LCD_Fill((uint16_t)(x + 16 * scale - 1), y, 1, (uint16_t)(16 * scale), fg);
			}

			x = (uint16_t)(x + 16 * scale);
		}
	}

	return x;
}

/**
  * @brief  显示 32x32 汉字（姓名用，str 里只放汉字）
  * @retval 显示结束后的 X 坐标
  */
uint16_t LCD_ShowName32(uint16_t x, uint16_t y, const char *str, uint16_t fg, uint16_t bg)
{
	uint16_t code;
	const HZ32_TypeDef *hz;

	while (*str != 0)
	{
		code = (uint16_t)((uint16_t)(uint8_t)(*str) << 8);
		str++;

		if (*str == 0)
		{
			break;
		}

		code |= (uint16_t)(uint8_t)(*str);
		str++;

		hz = HZ32_Find(code);
		if (hz != 0)
		{
			LCD_DrawGlyph(x, y, hz->data, 32, 32, 4, fg, bg, 1);
		}

		x = (uint16_t)(x + 32);
	}

	return x;
}

/**
  * @brief  32x32 汉字串的像素宽度
  */
uint16_t LCD_Name32Width(const char *str)
{
	uint16_t w = 0;
	uint8_t i;

	if (str == 0)
	{
		return 0;
	}

	for (i = 0; str[i] != 0; i++)
	{
		if ((uint8_t)str[i] >= 0x80)
		{
			w = (uint16_t)(w + 32);
			i++;
		}
	}

	return w;
}

/**
  * @brief  计算一段文本的像素宽度（用于水平居中）
  */
uint16_t LCD_TextWidth(const char *str, uint8_t scale)
{
	uint16_t w = 0;

	if (scale == 0)
	{
		scale = 1;
	}

	if (str == 0)
	{
		return 0;
	}

	while (*str != 0)
	{
		if ((uint8_t)(*str) < 0x80)
		{
			w = (uint16_t)(w + 8 * scale);
			str++;
		}
		else
		{
			w = (uint16_t)(w + 16 * scale);
			str++;
			if (*str != 0)
			{
				str++;
			}
		}
	}

	return w;
}

/*********************************************END OF FILE**********************/
