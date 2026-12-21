#ifndef __TOUCH_H
#define __TOUCH_H

#include "stm32f10x.h"

/* ==========================================================================
 * XPT2046 电阻触摸屏（野火指南者 3.2 寸 ILI9341 屏模组）
 *   TP_CS   -> PD13
 *   TP_CLK  -> PE0
 *   TP_MOSI -> PE2
 *   TP_MISO -> PE3
 *   TP_IRQ  -> PE4（有触摸时为低电平）
 * 软件模拟 SPI，不需要占用硬件 SPI 外设。
 * ========================================================================== */

#define TOUCH_WIDTH     240
#define TOUCH_HEIGHT    320

void     Touch_Init(void);

/* 每 20ms 调用一次；返回 1 表示发生一次有效点击（已去抖，一次按下只报一次） */
uint8_t  Touch_Scan(void);

/* 读一次原始 ADC 值，返回 0 表示读数无效（未接触/干扰） */
uint8_t  Touch_ReadRaw(uint16_t *x, uint16_t *y);

/* 原始 ADC 值 -> 屏幕像素坐标 */
void     Touch_RawToScreen(uint16_t rx, uint16_t ry, uint16_t *sx, uint16_t *sy);

/* 校准：填入四个角实测的原始值；swap 用于 X/Y 交换，inv_* 用于方向反转 */
void     Touch_Calibrate(uint16_t x_min, uint16_t x_max,
                         uint16_t y_min, uint16_t y_max);
void     Touch_SetOrientation(uint8_t swap, uint8_t inv_x, uint8_t inv_y);

uint16_t Touch_LastRawX(void);
uint16_t Touch_LastRawY(void);

#endif /* __TOUCH_H */
