/**
  ******************************************************************************
  * @file    mpu6050.c
  * @brief   MPU6050 六轴传感器驱动（软件模拟 I2C，接口：SCL=PB6、SDA=PB7）
  ******************************************************************************
  * 说明：
  *   1. 采用“开漏输出 + 外部上拉”的方式模拟 I2C，和野火模块例程一致；
  *   2. 只用到加速度计做“晃一下就计一步”，陀螺仪接口保留但不参与判定；
  *   3. 初始化把加速度量程设成 ±4g，晃动力度大也不会饱和。
  ******************************************************************************
  */

#include "mpu6050.h"

/* ------------------------------ 引脚与地址 ------------------------------ */
#define MPU_SCL_PORT    GPIOB
#define MPU_SCL_PIN     GPIO_Pin_6
#define MPU_SDA_PORT    GPIOB
#define MPU_SDA_PIN     GPIO_Pin_7

#define MPU_ADDR        0x68		/* AD0 接地 */
#define MPU_ADDR_W      ((MPU_ADDR << 1) | 0)
#define MPU_ADDR_R      ((MPU_ADDR << 1) | 1)

/* 常用寄存器 */
#define MPU_REG_SMPLRT_DIV   0x19
#define MPU_REG_CONFIG       0x1A
#define MPU_REG_GYRO_CONFIG  0x1B
#define MPU_REG_ACCEL_CONFIG 0x1C
#define MPU_REG_ACCEL_XOUT_H 0x3B
#define MPU_REG_PWR_MGMT_1   0x6B
#define MPU_REG_PWR_MGMT_2   0x6C
#define MPU_REG_WHO_AM_I     0x75

/* ------------------------------ 底层工具 ------------------------------ */
#define SCL_H()   GPIO_SetBits(MPU_SCL_PORT, MPU_SCL_PIN)
#define SCL_L()   GPIO_ResetBits(MPU_SCL_PORT, MPU_SCL_PIN)
#define SDA_H()   GPIO_SetBits(MPU_SDA_PORT, MPU_SDA_PIN)
#define SDA_L()   GPIO_ResetBits(MPU_SDA_PORT, MPU_SDA_PIN)
#define SDA_READ() GPIO_ReadInputDataBit(MPU_SDA_PORT, MPU_SDA_PIN)

static void I2C_Delay(void)
{
	volatile uint8_t i = 10;
	while (i--)
	{
		__NOP();
	}
}

static void I2C_Start(void)
{
	SDA_H();
	SCL_H();
	I2C_Delay();
	SDA_L();
	I2C_Delay();
	SCL_L();
	I2C_Delay();
}

static void I2C_Stop(void)
{
	SDA_L();
	SCL_H();
	I2C_Delay();
	SDA_H();
	I2C_Delay();
}

/* 返回 0 表示从机应答 */
static uint8_t I2C_WriteByte(uint8_t dat)
{
	uint8_t i, ack;

	for (i = 0; i < 8; i++)
	{
		if (dat & 0x80)
		{
			SDA_H();
		}
		else
		{
			SDA_L();
		}
		dat <<= 1;
		I2C_Delay();
		SCL_H();
		I2C_Delay();
		SCL_L();
		I2C_Delay();
	}

	SDA_H();				/* 释放 SDA，准备读应答 */
	I2C_Delay();
	SCL_H();
	I2C_Delay();
	ack = (SDA_READ() == Bit_RESET) ? 0 : 1;
	SCL_L();
	I2C_Delay();

	return ack;
}

static uint8_t I2C_ReadByte(uint8_t ack)
{
	uint8_t i, dat = 0;

	SDA_H();
	for (i = 0; i < 8; i++)
	{
		dat <<= 1;
		SCL_H();
		I2C_Delay();
		if (SDA_READ() != Bit_RESET)
		{
			dat |= 0x01;
		}
		SCL_L();
		I2C_Delay();
	}

	if (ack)
	{
		SDA_L();			/* 继续读：给应答 */
	}
	else
	{
		SDA_H();			/* 最后一字节：不应答 */
	}
	I2C_Delay();
	SCL_H();
	I2C_Delay();
	SCL_L();
	I2C_Delay();
	SDA_H();

	return dat;
}

static void MPU_DelayMs(uint32_t ms)
{
	volatile uint32_t i;

	while (ms--)
	{
		for (i = 0; i < 7200; i++)
		{
			__NOP();
		}
	}
}

/* ------------------------------ 对外接口 ------------------------------ */
void MPU6050_I2C_Init(void)
{
	GPIO_InitTypeDef g;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

	g.GPIO_Speed = GPIO_Speed_50MHz;
	g.GPIO_Mode  = GPIO_Mode_Out_OD;		/* 开漏，靠模块上的上拉电阻 */
	g.GPIO_Pin   = MPU_SCL_PIN;
	GPIO_Init(MPU_SCL_PORT, &g);
	g.GPIO_Pin   = MPU_SDA_PIN;
	GPIO_Init(MPU_SDA_PORT, &g);

	SCL_H();
	SDA_H();
}

uint8_t MPU6050_WriteReg(uint8_t reg, uint8_t val)
{
	uint8_t err = 0;

	I2C_Start();
	err |= I2C_WriteByte(MPU_ADDR_W);
	err |= I2C_WriteByte(reg);
	err |= I2C_WriteByte(val);
	I2C_Stop();

	return err;
}

uint8_t MPU6050_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len)
{
	uint8_t i, err = 0;

	I2C_Start();
	err |= I2C_WriteByte(MPU_ADDR_W);
	err |= I2C_WriteByte(reg);
	I2C_Start();
	err |= I2C_WriteByte(MPU_ADDR_R);

	for (i = 0; i < len; i++)
	{
		buf[i] = I2C_ReadByte((i + 1 < len) ? 1 : 0);
	}
	I2C_Stop();

	return err;
}

uint8_t MPU6050_WhoAmI(void)
{
	uint8_t id = 0;

	if (MPU6050_ReadRegs(MPU_REG_WHO_AM_I, &id, 1) != 0)
	{
		return 0xFF;
	}
	return id;
}

uint8_t MPU6050_Init(void)
{
	uint8_t id;

	MPU6050_I2C_Init();
	MPU_DelayMs(20);

	id = MPU6050_WhoAmI();
	if ((id == 0xFF) || (id == 0x00))
	{
		return 1;					/* 没应答：接线/供电/地址不对 */
	}

	MPU6050_WriteReg(MPU_REG_PWR_MGMT_1, 0x80);	/* 复位 */
	MPU_DelayMs(100);
	MPU6050_WriteReg(MPU_REG_PWR_MGMT_1, 0x01);	/* 退出睡眠，用 X 轴陀螺时钟 */
	MPU_DelayMs(10);
	MPU6050_WriteReg(MPU_REG_PWR_MGMT_2, 0x00);	/* 六轴都不待机 */

	MPU6050_WriteReg(MPU_REG_SMPLRT_DIV,   0x07);	/* 1kHz/8 = 125Hz 采样 */
	MPU6050_WriteReg(MPU_REG_CONFIG,       0x03);	/* DLPF 44Hz */
	MPU6050_WriteReg(MPU_REG_GYRO_CONFIG,  0x18);	/* ±2000 dps */
	MPU6050_WriteReg(MPU_REG_ACCEL_CONFIG, 0x08);	/* ±4g，8192 LSB/g */

	return 0;
}

uint8_t MPU6050_ReadAccel(int16_t *ax, int16_t *ay, int16_t *az)
{
	uint8_t b[6];

	if (MPU6050_ReadRegs(MPU_REG_ACCEL_XOUT_H, b, 6) != 0)
	{
		return 1;
	}

	*ax = (int16_t)(((uint16_t)b[0] << 8) | b[1]);
	*ay = (int16_t)(((uint16_t)b[2] << 8) | b[3]);
	*az = (int16_t)(((uint16_t)b[4] << 8) | b[5]);

	return 0;
}

uint8_t MPU6050_ReadGyro(int16_t *gx, int16_t *gy, int16_t *gz)
{
	uint8_t b[6];

	if (MPU6050_ReadRegs(0x43, b, 6) != 0)
	{
		return 1;
	}

	*gx = (int16_t)(((uint16_t)b[0] << 8) | b[1]);
	*gy = (int16_t)(((uint16_t)b[2] << 8) | b[3]);
	*gz = (int16_t)(((uint16_t)b[4] << 8) | b[5]);

	return 0;
}
