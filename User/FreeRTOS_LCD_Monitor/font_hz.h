#ifndef __FONT_HZ_H
#define __FONT_HZ_H

#include "stm32f10x.h"

/* 16x16 汉字点阵，每个汉字 32 字节，逐行、MSB 在左；用 GBK 内码查表 */
#define HZ_FONT_W 16
#define HZ_FONT_H 16

typedef struct
{
    uint16_t code;              /* GBK 内码，高字节在前 */
    unsigned char data[32];     /* 16 行 x 2 字节 */
} HZ16_TypeDef;

extern const HZ16_TypeDef hz16_table[];
extern const uint16_t hz16_count;

const HZ16_TypeDef *HZ16_Find(uint16_t gbk_code);

#endif /* __FONT_HZ_H */
