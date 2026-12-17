#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/*
 * FreeRTOS 配置文件（针对 STM32F103ZE / Cortex-M3 / 72MHz / Keil MDK-ARMCC）
 * 参照《FreeRTOS 内核实现与应用开发实战指南》裁剪
 */

/* SystemCoreClock 在 system_stm32f10x.c 中定义，正常启动后等于 72000000 */
extern uint32_t SystemCoreClock;

/* ---------------- 基本配置 ---------------- */
#define configUSE_PREEMPTION                    1   /* 抢占式调度 */
#define configUSE_IDLE_HOOK                     0   /* 不使用空闲钩子 */
#define configUSE_TICK_HOOK                     0   /* 不使用节拍钩子 */
#define configCPU_CLOCK_HZ                      ( SystemCoreClock )
#define configTICK_RATE_HZ                      ( ( TickType_t ) 1000 )  /* 1ms 一个节拍 */
#define configMAX_PRIORITIES                    ( 5 )                    /* 0~4，数字越大优先级越高 */
#define configMINIMAL_STACK_SIZE                ( ( unsigned short ) 128 ) /* 空闲任务栈：128 字 = 512 字节 */
#define configTOTAL_HEAP_SIZE                   ( ( size_t ) ( 20 * 1024 ) ) /* heap_4 总堆 20KB */
#define configMAX_TASK_NAME_LEN                 ( 16 )
#define configUSE_TRACE_FACILITY                1   /* 打开任务状态查询（打印用） */
#define configUSE_16_BIT_TICKS                  0   /* 32 位节拍计数 */
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_MUTEXES                       1
#define configQUEUE_REGISTRY_SIZE               8
#define configCHECK_FOR_STACK_OVERFLOW          2   /* 栈溢出检查（方法 2，查栈末尾标记） */
#define configUSE_RECURSIVE_MUTEXES             1
#define configUSE_MALLOC_FAILED_HOOK            0
#define configUSE_APPLICATION_TASK_TAG          0
#define configUSE_COUNTING_SEMAPHORES           1
#define configGENERATE_RUN_TIME_STATS           0   /* 不统计 CPU 占用率 */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0

/* ---------------- 协程 ---------------- */
#define configUSE_CO_ROUTINES                   0
#define configMAX_CO_ROUTINE_PRIORITIES         ( 2 )

/* ---------------- 软件定时器 ---------------- */
#define configUSE_TIMERS                        1
#define configTIMER_TASK_PRIORITY               ( 2 )
#define configTIMER_QUEUE_LENGTH                10
#define configTIMER_TASK_STACK_DEPTH            ( configMINIMAL_STACK_SIZE * 2 )

/* ---------------- 按需裁剪的 API ---------------- */
#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskCleanUpResources           1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_eTaskGetState                   1

/* ---------------- 中断优先级（Cortex-M3 关键配置） ----------------
 * STM32F103 的 NVIC 是 4 位优先级，组必须设为 NVIC_PriorityGroup_4（4 位全做抢占优先级）。
 * configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY = 5：
 *   优先级数值 0~4 的中断不受 FreeRTOS 临界区屏蔽，绝对不能调用 xxxFromISR() 系列函数；
 *   优先级数值 5~15 的中断可以调用 xxxFromISR() 函数。
 */
#ifdef __NVIC_PRIO_BITS
    #define configPRIO_BITS                     __NVIC_PRIO_BITS
#else
    #define configPRIO_BITS                     4
#endif

#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5

#define configKERNEL_INTERRUPT_PRIORITY         ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )

/* 断言失败：关中断后死循环，调试时能停在出错位置 */
#define configASSERT( x )   if( ( x ) == 0 ) { taskDISABLE_INTERRUPTS(); for( ;; ); }

/* 把 FreeRTOS 移植层的三个函数映射到启动文件里的中断向量名上 */
#define vPortSVCHandler                         SVC_Handler
#define xPortPendSVHandler                      PendSV_Handler
#define xPortSysTickHandler                     SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
