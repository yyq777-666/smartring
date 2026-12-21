#ifndef __RTC_H
#define __RTC_H

#include "stm32f10x.h"

/**
  * 片内 RTC（32.768kHz 晶振 LSE 优先，起振失败自动退回 LSI）
  * 时基：2000-01-01 00:00:00 起算的秒数，掉电后靠纽扣电池继续走
  */

/* 初始化（只在上电第一次配置时钟源并写默认时间，之后不再改动） */
void RTC_Init(void);

/* 读日期时间 */
void RTC_GetDateTime(uint16_t *year, uint8_t *month, uint8_t *day,
                     uint8_t *hour, uint8_t *minute, uint8_t *second);

/* 设置日期时间，成功返回 1，参数非法返回 0 */
uint8_t RTC_SetDateTime(uint16_t year, uint8_t month, uint8_t day,
                        uint8_t hour, uint8_t minute, uint8_t second);

/* 读取/写入原始秒计数（相对 2000-01-01 00:00:00） */
uint32_t RTC_GetSeconds(void);
void RTC_SetSeconds(uint32_t sec);

/* 当前用的是 LSE 还是 LSI：1 = LSE（准），0 = LSI（有误差） */
uint8_t RTC_IsLSE(void);

#endif /* __RTC_H */
