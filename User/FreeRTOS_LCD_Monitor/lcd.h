#ifndef __LCD_H
#define __LCD_H

#include "stm32f10x.h"

/**
  * 野火指南者 3.2 寸 LCD（ILI9341，320x240，8080 并口 16 位，FSMC 驱动）
  *
  * 接线（FSMC Bank1 NOR/SRAM1，NE1 片选）：
  *   CS  -> PD7  (FSMC_NE1)
  *   DC  -> PD11 (FSMC_A16，高电平=数据，低电平=命令)
  *   WR  -> PD5  (FSMC_NWE)
  *   RD  -> PD4  (FSMC_NOE)
  *   RST -> PE1  (普通推挽)
  *   BK  -> PD12 (普通推挽，低电平点亮背光)
  *   D0..D15 -> PD14 PD15 PD0 PD1 PE7 PE8 PE9 PE10 PE11 PE12 PE13 PE14 PE15 PD8 PD9 PD10
  *
  * 屏幕方向：竖屏 240x320（GRAM 扫描模式 6）
  */

#define LCD_W		240
#define LCD_H		320

/* RGB565 常用颜色 */
#define LCD_WHITE	0xFFFF
#define LCD_BLACK	0x0000
#define LCD_RED		0xF800
#define LCD_GREEN	0x07E0
#define LCD_BLUE	0x001F
#define LCD_YELLOW	0xFFE0
#define LCD_GRAY	0xCE79	/* 浅灰，用来画分隔线 */
#define LCD_DARK	0x4208

void LCD_Init(void);
uint16_t LCD_ReadID(void);

void LCD_Clear(uint16_t color);
void LCD_Fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color);
void LCD_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color);

/**
  * 显示一段文本，自动区分 ASCII（8x16）和汉字（16x16，GBK 编码）
  * @param scale 放大倍数，1 为原始大小，2 为两倍
  * @retval 文本结束后的 X 坐标
  */
uint16_t LCD_ShowText(uint16_t x, uint16_t y, const char *str,
                      uint16_t fg, uint16_t bg, uint8_t scale);

/* 32x32 汉字（姓名用），str 只放汉字 */
uint16_t LCD_ShowName32(uint16_t x, uint16_t y, const char *str, uint16_t fg, uint16_t bg);
uint16_t LCD_Name32Width(const char *str);

/* 文本像素宽度（用于居中计算） */
uint16_t LCD_TextWidth(const char *str, uint8_t scale);

#endif /* __LCD_H */
