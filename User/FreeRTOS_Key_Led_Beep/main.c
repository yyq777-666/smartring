#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include <stdio.h>

#include "usart.h"
#include "led.h"
#include "beep.h"
#include "key.h"

/**
  * FreeRTOS 版「按键 + 七彩灯 + 蜂鸣器」例程
  * 硬件：STM32F103ZE（野火指南者）
  *   K1 -> PA0（EXTI0）        K2 -> PC13（EXTI15_10）
  *   RGB 灯 -> PB5/PB0/PB1     蜂鸣器 -> PA8
  *   USART1 -> PA9/PA10，115200-8-N-1
  *
  * 三个任务：
  *   Task_LED   优先级 2：每 800ms 换一种颜色（自动七彩）
  *   Task_KEY   优先级 3：每 20ms 查一次按键标志，K1 暂停/恢复自动换色，K2 蜂鸣器响 150ms
  *   Task_PRINT 优先级 1：每 2s 打印节拍、颜色、空闲堆和每个任务的剩余栈
  */

/* 任务句柄：打印任务状态时要用 */
static TaskHandle_t s_task_led_handle   = NULL;
static TaskHandle_t s_task_key_handle   = NULL;
static TaskHandle_t s_task_print_handle = NULL;

/* 优先级：数字越大优先级越高（0 是空闲任务） */
#define LED_TASK_PRIO        2
#define KEY_TASK_PRIO        3
#define PRINT_TASK_PRIO      1

/* 栈大小：单位是“字”，1 字 = 4 字节，128 字 = 512 字节 */
#define LED_TASK_STACK       128
#define KEY_TASK_STACK       128
#define PRINT_TASK_STACK     256	/* printf 比较吃栈，给大一点 */

/* 灯是否处于“自动换色”状态，K1 来回切换 */
static volatile uint8_t s_auto_run = 1;

static void Task_LED(void *pvParameters);
static void Task_KEY(void *pvParameters);
static void Task_PRINT(void *pvParameters);

int main(void)
{
	/* FreeRTOS 要求 4 位优先级全部作为抢占优先级，否则中断优先级判断会出错 */
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

	/* 外设初始化：此时调度器还没启动，还是“裸机”环境 */
	USART1_Init(115200);
	LED_Init();
	BEEP_Init();
	KEY_EXTI_Init();
	LED_AllOff();

	printf("\r\n==================================================\r\n");
	printf(" FreeRTOS V9.0.0   STM32F103ZE   72MHz\r\n");
	printf(" 任务：LED(自动七彩) / KEY(按键) / PRINT(状态)\r\n");
	printf(" K1 -> 暂停或恢复自动换色   K2 -> 蜂鸣器响 150ms\r\n");
	printf("==================================================\r\n");

	/* 创建任务：任务函数、名字、栈大小、参数、优先级、句柄 */
	xTaskCreate(Task_LED,   "LED",   LED_TASK_STACK,   NULL, LED_TASK_PRIO,   &s_task_led_handle);
	xTaskCreate(Task_KEY,   "KEY",   KEY_TASK_STACK,   NULL, KEY_TASK_PRIO,   &s_task_key_handle);
	xTaskCreate(Task_PRINT, "PRINT", PRINT_TASK_STACK, NULL, PRINT_TASK_PRIO, &s_task_print_handle);

	/* 启动调度器：正常情况下不会返回 */
	vTaskStartScheduler();

	/* 只有堆内存不够、创建任务或空闲任务失败时才会走到这里 */
	while (1)
	{
		printf("FreeRTOS 启动失败：堆内存不足，请增大 configTOTAL_HEAP_SIZE\r\n");
	}
}

/**
  * @brief  任务一：自动七彩循环
  * @note   用 vTaskDelay 让出 CPU，不用 delay_ms 死等
  */
static void Task_LED(void *pvParameters)
{
	(void)pvParameters;

	for (;;)
	{
		if (s_auto_run)
		{
			LED_NextColor();
		}

		vTaskDelay(pdMS_TO_TICKS(800));		/* 阻塞 800ms，期间别的任务照常运行 */
	}
}

/**
  * @brief  任务二：按键处理
  * @note   外部中断里只置标志，这里做真正的动作，这是中断与任务配合的常规写法
  */
static void Task_KEY(void *pvParameters)
{
	(void)pvParameters;

	for (;;)
	{
		/* K1：暂停 / 恢复自动换色，并立刻换一个颜色 */
		if (g_key1_flag)
		{
			g_key1_flag = 0;
			s_auto_run = !s_auto_run;
			LED_NextColor();
			printf("[K1] 自动换色：%s\r\n", s_auto_run ? "开启" : "暂停");
		}

		/* K2：蜂鸣器响 150ms（用 vTaskDelay 代替 delay_ms） */
		if (g_key2_flag)
		{
			g_key2_flag = 0;
			printf("[K2] 蜂鸣器响 150ms\r\n");
			BEEP_ON();
			vTaskDelay(pdMS_TO_TICKS(150));
			BEEP_OFF();
		}

		vTaskDelay(pdMS_TO_TICKS(20));		/* 20ms 扫描一次按键标志 */
	}
}

/**
  * @brief  任务三：运行状态打印
  * @note   xPortGetFreeHeapSize 看剩余堆，uxTaskGetStackHighWaterMark 看栈还剩多少字
  */
static void Task_PRINT(void *pvParameters)
{
	static const char *color_name[] = { "全灭", "红", "绿", "蓝", "黄", "紫", "青", "白" };

	(void)pvParameters;

	for (;;)
	{
		printf("tick=%lu 颜色=%s 自动=%d 空闲堆=%uB 栈余[LED=%u KEY=%u PRINT=%u]\r\n",
		       (unsigned long)xTaskGetTickCount(),
		       color_name[LED_GetColor() & 0x07],
		       s_auto_run,
		       (unsigned)xPortGetFreeHeapSize(),
		       (unsigned)uxTaskGetStackHighWaterMark(s_task_led_handle),
		       (unsigned)uxTaskGetStackHighWaterMark(s_task_key_handle),
		       (unsigned)uxTaskGetStackHighWaterMark(s_task_print_handle));

		vTaskDelay(pdMS_TO_TICKS(2000));
	}
}


/**
  * @brief  栈溢出钩子函数
  * @note   configCHECK_FOR_STACK_OVERFLOW = 2 时必须由用户实现这个函数，
  *         任何任务栈越界都会跳到这里，方便调试时定位是哪个任务出的问题
  */
void vApplicationStackOverflowHook(TaskHandle_t xTask, signed char *pcTaskName)
{
	(void)xTask;

	taskDISABLE_INTERRUPTS();
	printf("\r\n!!! 任务栈溢出：%s\r\n", pcTaskName);

	for (;;);
}
/*********************************************END OF FILE**********************/
