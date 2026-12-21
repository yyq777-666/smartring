#ifndef __MPU6050_H
#define __MPU6050_H

#include "stm32f10x.h"

/* ==========================================================================
 * MPU6050 六轴惯性测量单元（软件模拟 I2C）
 *   SCL -> PB6
 *   SDA -> PB7
 *   AD0 悬空或接地 -> 器件地址 0x68（7 位）
 *   INT 可不用
 * 量程：加速度 ±4g（8192 LSB/g），陀螺 ±2000dps
 * ========================================================================== */

void MPU6050_I2C_Init(void);

/* 初始化成功返回 0，未检测到器件返回 1 */
uint8_t MPU6050_Init(void);

/* 读 WHO_AM_I(0x75)，正常为 0x68（兼容片为 0x70/0x98）*/
uint8_t MPU6050_WhoAmI(void);

/* 读一次三轴加速度原始值，成功返回 0 */
uint8_t MPU6050_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az);

/* 读一次三轴角速度原始值，成功返回 0 */
uint8_t MPU6050_ReadGyro(int16_t *gx, int16_t *gy, int16_t *gz);

uint8_t MPU6050_WriteReg(uint8_t reg, uint8_t val);
uint8_t MPU6050_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len);

#endif /* __MPU6050_H */
