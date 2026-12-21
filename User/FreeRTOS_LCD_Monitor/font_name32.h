#ifndef __FONT_NAME32_H
#define __FONT_NAME32_H

#include "stm32f10x.h"

/* 32x32 汉字点阵（姓名用），每个字 32 行 x 4 字节 = 128 字节，逐行、MSB 在左 */
typedef struct
{
    uint16_t code;
    unsigned char data[128];
} HZ32_TypeDef;

extern const HZ32_TypeDef hz32_table[];
extern const uint16_t hz32_count;

const HZ32_TypeDef *HZ32_Find(uint16_t gbk_code);

#endif /* __FONT_NAME32_H */
