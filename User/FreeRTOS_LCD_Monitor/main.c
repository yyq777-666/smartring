#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include <string.h>

#include "usart.h"
#include "led.h"
#include "beep.h"
#include "key.h"
#include "lcd.h"
#include "dht11.h"
#include "rtc.h"
#include "touch.h"
#include "mpu6050.h"

/**
  * FreeRTOS + 温湿度 + 时钟 + LCD 显示（野火指南者 STM32F103ZE）
  *
  * 硬件：
  *   K1 -> PA0（EXTI0）    K2 -> PC13（EXTI15_10）
  *   RGB 灯 -> PB5/PB0/PB1 蜂鸣器 -> PA8
  *   USART1 -> PA9/PA10（115200-8-N-1）
  *   DHT11 -> PE6
  *   LCD（3.2 寸 ILI9341 + FSMC）-> 见 lcd.h
  *
  * 功能：
  *   页面 0：温度、湿度、时间、日期（白底黑字）
  *   页面 1：姓名 + 学号
  *   K1 每按一次切换一次页面
  *   K2 蜂鸣器响 150ms
  *   RGB 灯自动七彩循环
  *   串口每 2s 打印一次状态，支持 SET 命令校时
  */

/* ==================== 个人信息：改成你自己的 ==================== */
#define STUDENT_NAME	"杨韵琪"
#define STUDENT_ID		"000000000000"	/* TODO 换成你的学号 */

/* 页面编号 */
#define PAGE_ENV		0
#define PAGE_INFO		1
#define PAGE_NUM		2

/* 任务优先级（数值越大优先级越高，0 是空闲任务） */
#define ENV_TASK_PRIO	4
#define KEY_TASK_PRIO	3
#define LED_TASK_PRIO	2
#define LCD_TASK_PRIO	2
#define PRINT_TASK_PRIO	1
#define IMU_TASK_PRIO	3

/* 任务栈大小，单位是“字”（1 字 = 4 字节） */
#define ENV_TASK_STACK		192
#define KEY_TASK_STACK		192		/* 要 printf 触摸日志，给大一点 */
#define LED_TASK_STACK		128
#define LCD_TASK_STACK		320		/* 要 sprintf，给大一点 */
#define PRINT_TASK_STACK	384
#define IMU_TASK_STACK		192		/* 浮点/乘法都用不上，够用 */

static TaskHandle_t s_task_led   = NULL;
static TaskHandle_t s_task_key   = NULL;
static TaskHandle_t s_task_env   = NULL;
static TaskHandle_t s_task_lcd   = NULL;
static TaskHandle_t s_task_print = NULL;
static TaskHandle_t s_task_imu   = NULL;

/* 任务之间共享的数据：8 位变量在 Cortex-M3 上单次读写是原子的，
 * 这些量只是显示用，允许偶尔读到旧值，所以不加锁 */
static volatile uint8_t s_page    = PAGE_ENV;	/* 当前页面 */
static volatile uint16_t s_steps   = 0;			/* 计步数 */
static volatile uint8_t  s_mpu_ok  = 0;			/* MPU6050 是否在线 */
static volatile uint8_t s_dht_ok  = 0;			/* 最近一次温湿度是否读到 */
static volatile uint8_t s_temp_i  = 0;
static volatile uint8_t s_temp_d  = 0;
static volatile uint8_t s_humi    = 0;

static void Task_LED(void *pvParameters);
static void Task_KEY(void *pvParameters);
static void Task_IMU(void *pvParameters);
static void Task_ENV(void *pvParameters);
static void Task_LCD(void *pvParameters);
static void Task_PRINT(void *pvParameters);

static void DrawPageEnv(void);
static void DrawPageInfo(void);
static void RefreshEnvValues(void);
static void RefreshTimeValues(void);

/* ============================ 工具函数 ============================ */
/**
  * @brief  水平居中显示一段文本
  */
static void ShowTextCenter(uint16_t y, const char *str, uint16_t fg, uint16_t bg, uint8_t scale)
{
	uint16_t w = LCD_TextWidth(str, scale);
	uint16_t x;

	x = (w >= LCD_W) ? 0 : (uint16_t)((LCD_W - w) / 2);
	LCD_ShowText(x, y, str, fg, bg, scale);
}

/**
  * @brief  姓名用 32x32 大字居中显示
  */
static void ShowNameCenter(uint16_t y, const char *name)
{
	uint16_t w = LCD_Name32Width(name);
	uint16_t x;

	x = (w >= LCD_W) ? 0 : (uint16_t)((LCD_W - w) / 2);
	LCD_ShowName32(x, y, name, LCD_BLACK, LCD_WHITE);
}

/* ============================ 页面 0：环境数据 ============================ */
static void DrawPageEnv(void)
{
	LCD_Clear(LCD_WHITE);

	ShowTextCenter(16, "环境监测", LCD_BLACK, LCD_WHITE, 2);
	LCD_DrawHLine(20, 62, 200, LCD_GRAY);

	LCD_ShowText(16, 78,  "温度", LCD_BLACK, LCD_WHITE, 2);
	LCD_ShowText(16, 122, "湿度", LCD_BLACK, LCD_WHITE, 2);
	LCD_ShowText(16, 166, "步数", LCD_BLACK, LCD_WHITE, 2);
	LCD_ShowText(16, 210, "时间", LCD_BLACK, LCD_WHITE, 2);
	LCD_ShowText(16, 252, "日期", LCD_BLACK, LCD_WHITE, 1);

	RefreshEnvValues();
	RefreshTimeValues();

	ShowTextCenter(296, "K1/TAP NEXT PAGE", LCD_GRAY, LCD_WHITE, 1);
}

static void RefreshEnvValues(void)
{
	char buf[16];

	if (s_dht_ok)
	{
		sprintf(buf, " %2d.%d C ", s_temp_i, s_temp_d);
		LCD_ShowText(96, 78, buf, LCD_BLACK, LCD_WHITE, 2);

		sprintf(buf, " %2d %%  ", s_humi);
		LCD_ShowText(96, 122, buf, LCD_BLACK, LCD_WHITE, 2);
	}
	else
	{
		LCD_ShowText(96, 78,  " -- ", LCD_BLACK, LCD_WHITE, 2);
		LCD_ShowText(96, 122, " -- ", LCD_BLACK, LCD_WHITE, 2);
	}

	/* 步数：显示在温湿度下面，MPU6050 没接上就显示 -- */
	if (s_mpu_ok)
	{
		sprintf(buf, " %4d 步", s_steps);
		LCD_ShowText(96, 166, buf, LCD_BLACK, LCD_WHITE, 2);
	}
	else
	{
		LCD_ShowText(96, 166, " -- ", LCD_BLACK, LCD_WHITE, 2);
	}
}

static void RefreshTimeValues(void)
{
	char buf[20];
	uint16_t year;
	uint8_t month, day, hour, minute, second;

	RTC_GetDateTime(&year, &month, &day, &hour, &minute, &second);

	sprintf(buf, "%02d:%02d:%02d", hour, minute, second);
	LCD_ShowText(96, 210, buf, LCD_BLACK, LCD_WHITE, 2);

	sprintf(buf, "%04d-%02d-%02d", year, month, day);
	LCD_ShowText(60, 252, buf, LCD_BLACK, LCD_WHITE, 1);
}

/* ============================ 页面 1：个人信息 ============================ */
static void DrawPageInfo(void)
{
	LCD_Clear(LCD_WHITE);

	ShowTextCenter(16, "个人信息", LCD_BLACK, LCD_WHITE, 2);
	LCD_DrawHLine(20, 62, 200, LCD_GRAY);

	LCD_ShowText(24, 78, "姓名", LCD_BLACK, LCD_WHITE, 2);
	ShowNameCenter(118, STUDENT_NAME);

	LCD_DrawHLine(20, 178, 200, LCD_GRAY);

	LCD_ShowText(24, 192, "学号", LCD_BLACK, LCD_WHITE, 2);
	ShowTextCenter(232, STUDENT_ID, LCD_BLACK, LCD_WHITE, 2);

	ShowTextCenter(296, "K1/TAP NEXT PAGE", LCD_GRAY, LCD_WHITE, 1);
}

/* ============================ 任务 ============================ */
static void Task_LED(void *pvParameters)
{
	(void)pvParameters;

	for (;;)
	{
		LED_NextColor();
		vTaskDelay(pdMS_TO_TICKS(800));
	}
}

static void Task_KEY(void *pvParameters)
{
	(void)pvParameters;

	Touch_Init();		/* XPT2046 电阻触摸：点屏幕等于按 K1 */

	for (;;)
	{
		/* K1：切换页面 */
		if (g_key1_flag)
		{
			g_key1_flag = 0;
			s_page = (uint8_t)((s_page + 1) % PAGE_NUM);
			printf("[K1] 切到第 %d 页\r\n", s_page);
		}

		/* 触摸屏：点一下屏幕 = 按一次 K1，切换页面 */
		if (Touch_Scan())
		{
			uint16_t tx, ty;

			s_page = (uint8_t)((s_page + 1) % PAGE_NUM);
			Touch_RawToScreen(Touch_LastRawX(), Touch_LastRawY(), &tx, &ty);
			printf("[TOUCH] raw(%d,%d) -> 屏幕(%d,%d)，切到第 %d 页\r\n",
			       (int)Touch_LastRawX(), (int)Touch_LastRawY(), (int)tx, (int)ty, s_page);
		}

		/* K2：蜂鸣器响 150ms */
		if (g_key2_flag)
		{
			g_key2_flag = 0;
			BEEP_ON();
			vTaskDelay(pdMS_TO_TICKS(150));
			BEEP_OFF();
		}

		vTaskDelay(pdMS_TO_TICKS(20));
	}
}

/* ===================== MPU6050 计步参数 ===================== */
/* 加速度平方和判定：1g 时原始值 8192（±4g 量程），各轴先 /4 再平方，
   静止时约 2048^2 = 4.19e6；用力晃一下能到 1.3g 以上 */
#define STEP_Q_HI		7650000L	/* 上阈值：约 1.35g，超过认为“晃起来了” */
#define STEP_Q_LO		4700000L	/* 下阈值：约 1.06g，回落到这里才允许下一次 */
#define STEP_MIN_MS		280			/* 两次计步最小间隔，防止一次晃动算多步 */

static int32_t AccelQ(int16_t ax, int16_t ay, int16_t az)
{
	int32_t x = ax / 4;
	int32_t y = ay / 4;
	int32_t z = az / 4;

	return x * x + y * y + z * z;
}

/* ===================== 任务：MPU6050 计步 ===================== */
static void Task_IMU(void *pvParameters)
{
	int16_t ax, ay, az;
	int32_t q;
	uint8_t armed = 0;
	TickType_t t_last = 0;
	TickType_t t_now;

	(void)pvParameters;

	s_mpu_ok = (MPU6050_Init() == 0) ? 1 : 0;

	if (s_mpu_ok)
	{
		printf("[IMU] MPU6050 在线，WHO_AM_I=0x%02X，计步已启动\r\n",
		       (unsigned int)MPU6050_WhoAmI());
	}
	else
	{
		printf("[IMU] 没检测到 MPU6050，检查 PB6(SCL)/PB7(SDA)/3.3V/GND\r\n");
	}

	for (;;)
	{
		if (s_mpu_ok && (MPU6050_ReadAccel(&ax, &ay, &az) == 0))
		{
			q = AccelQ(ax, ay, az);

			if (!armed)
			{
				if (q > STEP_Q_HI)			/* 晃起来了 */
				{
					armed = 1;
					t_now = xTaskGetTickCount();

					/* 间隔够了才记一步，而且要从低位回落才能再记 */
					if ((uint32_t)(t_now - t_last) >= pdMS_TO_TICKS(STEP_MIN_MS))
					{
						t_last = t_now;
						s_steps++;
						printf("[STEP] %u\r\n", (unsigned int)s_steps);
					}
				}
			}
			else if (q < STEP_Q_LO)
			{
				armed = 0;					/* 回到平静状态，准备下一次 */
			}
		}

		vTaskDelay(pdMS_TO_TICKS(20));		/* 50Hz 采样，足够抓晃动 */
	}
}

static void Task_ENV(void *pvParameters)
{
	DHT11_DataTypeDef d;

	(void)pvParameters;

	DHT11_Init();		/* 里面会等 1.2s，所以放在任务里做 */

	for (;;)
	{
		if (DHT11_Read(&d) == DHT11_OK)
		{
			s_temp_i = d.temp_int;
			s_temp_d = d.temp_dec;
			s_humi   = d.humi_int;
			s_dht_ok = 1;
		}
		else
		{
			s_dht_ok = 0;
		}

		vTaskDelay(pdMS_TO_TICKS(2000));	/* DHT11 两次读取至少间隔 1s */
	}
}

static void Task_LCD(void *pvParameters)
{
	static uint8_t last_page = 0xFF;

	(void)pvParameters;

	for (;;)
	{
		if (s_page != last_page)
		{
			last_page = s_page;

			if (s_page == PAGE_ENV)
			{
				DrawPageEnv();
			}
			else
			{
				DrawPageInfo();
			}
		}
		else if (s_page == PAGE_ENV)
		{
			/* 页面 0 每 500ms 刷新一次数值（先铺白底再写字，不会残影） */
			RefreshEnvValues();
			RefreshTimeValues();
		}

		vTaskDelay(pdMS_TO_TICKS(500));
	}
}

/**
  * @brief  解析 "SET 2026-12-21 10:30:00" 这样的校时命令
  * @note   数字之间用什么分隔都行，只要不是数字就跳过的顺序读
  */
static uint8_t SetTimeFromString(const char *p)
{
	int32_t v[6];
	uint8_t i;

	if (p == 0)
	{
		return 0;
	}

	for (i = 0; i < 6; i++)
	{
		while ((*p != 0) && ((*p < '0') || (*p > '9')))
		{
			p++;
		}

		if (*p == 0)
		{
			return 0;
		}

		v[i] = 0;
		while ((*p >= '0') && (*p <= '9'))
		{
			v[i] = v[i] * 10 + (*p - '0');
			p++;
		}
	}

	return RTC_SetDateTime((uint16_t)v[0], (uint8_t)v[1], (uint8_t)v[2],
	                       (uint8_t)v[3], (uint8_t)v[4], (uint8_t)v[5]);
}

static void Cmd_Handle(const char *cmd)
{
	if (strncmp(cmd, "SET", 3) == 0)
	{
		if (SetTimeFromString(cmd + 3))
		{
			printf("\r\n[OK] 时间已更新\r\n");
		}
		else
		{
			printf("\r\n[ERR] 格式：SET 2026-12-21 10:30:00\r\n");
		}
	}
	else
	{
		printf("\r\n[提示] 设置时间请发：SET 2026-12-21 10:30:00\r\n");
	}
}

static void Task_PRINT(void *pvParameters)
{
	static char line[48];
	uint8_t n = 0;
	uint8_t c;
	uint8_t tick_cnt = 0;
	uint16_t year;
	uint8_t month, day, hour, minute, second;
	char stamp[24];

	(void)pvParameters;

	for (;;)
	{
		/* ---- 串口命令：回车结束一行 ---- */
		while (USART1_HasData())
		{
			c = USART1_GetData();
			putchar(c);					/* 回显 */

			if ((c == '\r') || (c == '\n'))
			{
				if (n > 0)
				{
					line[n] = 0;
					Cmd_Handle(line);
					n = 0;
				}
			}
			else if (n < (sizeof(line) - 1))
			{
				line[n++] = (char)c;
			}
		}

		/* ---- 每 2s 打印一次状态 ---- */
		if (++tick_cnt >= 20)
		{
			tick_cnt = 0;

			RTC_GetDateTime(&year, &month, &day, &hour, &minute, &second);
			sprintf(stamp, "%02d:%02d:%02d", hour, minute, second);

			printf("[状态] 温度=%d.%dC 湿度=%d%% 时钟=%s 页面=%d 空闲内存=%uB 栈余[ENV=%u LCD=%u]\r\n",
			       s_temp_i, s_temp_d, s_humi, stamp, s_page,
			       (unsigned)xPortGetFreeHeapSize(),
			       (unsigned)uxTaskGetStackHighWaterMark(s_task_env),
			       (unsigned)uxTaskGetStackHighWaterMark(s_task_lcd));
		}

		vTaskDelay(pdMS_TO_TICKS(100));
	}
}

/* ============================ main ============================ */
int main(void)
{
	uint16_t lcd_id;

	/* FreeRTOS 要求 4 位全部用作抢占优先级 */
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

	USART1_Init(115200);		/* 串口初始化，后面 printf 才能用 */
	LED_Init();
	BEEP_Init();
	KEY_EXTI_Init();
	LED_AllOff();

	printf("\r\n==================================================\r\n");
	printf(" FreeRTOS V9.0.0   STM32F103ZE   72MHz\r\n");
	printf(" 温湿度 + RTC 时钟 + LCD(ILI9341) 显示\r\n");
	printf(" K1 或 点屏幕 切屏   K2 蜂鸣   RGB 自动七彩\r\n");

	/* ---- LCD：调度器启动前初始化，先读 ID 判断接线对不对 ---- */
	LCD_Init();
	lcd_id = LCD_ReadID();
	printf(" LCD ID = 0x%04X", lcd_id);

	if (lcd_id == 0x9341)
	{
		printf(" (ILI9341，正常)\r\n");
	}
	else
	{
		printf(" (异常！正常应为 0x9341)\r\n");
		printf("   检查：1) 屏幕是否插紧  2) lcd.c 里 LCD_SWAP_CMD_DATA 改成 1 再试\r\n");
	}

	/* ---- RTC：第一次上电写默认时间 2026-12-21 09:00:00 ---- */
	RTC_Init();
	printf(" RTC 时钟源 = %s\r\n", RTC_IsLSE() ? "LSE 32.768kHz" : "LSI（内部低速，会走不准）");
	printf(" 校时命令：SET 2026-12-21 10:30:00\r\n");
	printf(" MPU6050 计步：晃一下就 +1 步，显示在温湿度下面\r\n");
	printf("==================================================\r\n");

	xTaskCreate(Task_ENV,   "ENV",   ENV_TASK_STACK,   NULL, ENV_TASK_PRIO,   &s_task_env);
	xTaskCreate(Task_KEY,   "KEY",   KEY_TASK_STACK,   NULL, KEY_TASK_PRIO,   &s_task_key);
	xTaskCreate(Task_LED,   "LED",   LED_TASK_STACK,   NULL, LED_TASK_PRIO,   &s_task_led);
	xTaskCreate(Task_LCD,   "LCD",   LCD_TASK_STACK,   NULL, LCD_TASK_PRIO,   &s_task_lcd);
	xTaskCreate(Task_PRINT, "PRINT", PRINT_TASK_STACK, NULL, PRINT_TASK_PRIO, &s_task_print);
	xTaskCreate(Task_IMU,   "IMU",   IMU_TASK_STACK,   NULL, IMU_TASK_PRIO,   &s_task_imu);

	vTaskStartScheduler();

	while (1)
	{
		printf("FreeRTOS 启动失败：内存不够，调大 configTOTAL_HEAP_SIZE\r\n");
	}
}

/**
  * @brief  栈溢出钩子（configCHECK_FOR_STACK_OVERFLOW = 2 必须实现）
  */
void vApplicationStackOverflowHook(TaskHandle_t xTask, signed char *pcTaskName)
{
	(void)xTask;

	taskDISABLE_INTERRUPTS();
	printf("\r\n!!! 任务栈溢出：%s\r\n", pcTaskName);

	for (;;)
	{
	}
}

/*********************************************END OF FILE**********************/
