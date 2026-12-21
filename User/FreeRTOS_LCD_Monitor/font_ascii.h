#ifndef __FONT_ASCII_H
#define __FONT_ASCII_H

#include "stm32f10x.h"

/* 8x16 点阵 ASCII 字库，字符 0x20~0x7E（95 个），每个字符 16 字节，逐行、MSB 在左 */
#define ASC_FONT_W   8
#define ASC_FONT_H   16
#define ASC_FONT_NUM 95

extern const unsigned char asc8x16[ASC_FONT_NUM][ASC_FONT_H];

#endif /* __FONT_ASCII_H */
