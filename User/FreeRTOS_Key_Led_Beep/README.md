# FreeRTOS_Key_Led_Beep —— 模板上的第一个 FreeRTOS 工程

在原有 `Key_Led_Beep`（彩灯 + 按键 + 蜂鸣器）和 `UART_Cmd`（串口）的基础上，加入 **FreeRTOS V9.0.0** 内核，把原来的 `while(1)` 大循环拆成 3 个任务。

编译结果：**0 Error，0 Warning**，Code=11876 B，ZI=21808 B（RAM 64KB，够用）。

---

## 1. 目录结构（本次新增的部分）

```
Demo_Code
├─ Libraries
│   └─ FreeRTOS\Source                  ← 新增：FreeRTOS V9.0.0 内核
│       ├─ tasks.c / queue.c / list.c / timers.c / event_groups.c
│       ├─ include\                     ← FreeRTOS.h、task.h、queue.h、semphr.h ...
│       └─ portable\
│           ├─ RVDS\ARM_CM3\            ← Cortex-M3 移植层：port.c、portmacro.h
│           └─ MemMang\heap_4.c         ← 内存管理方案 4（可合并碎片）
└─ User
    └─ FreeRTOS_Key_Led_Beep            ← 新增：本工程
        ├─ FreeRTOS_Key_Led_Beep.uvprojx
        ├─ main.c                       ← 3 个任务
        ├─ FreeRTOSConfig.h             ← 内核裁剪配置（最重要的文件）
        ├─ led.c / led.h
        ├─ beep.c / beep.h
        ├─ key.c / key.h
        ├─ usart.c / usart.h
        └─ README.md
```

原有的 4 个裸机例程（Key_Led_Beep、UART_Cmd、USART_Echo、DHT11_Temp_Hum）**没有改动**。

---

## 2. 怎么跑起来

1. 双击打开 `Demo_Code\User\FreeRTOS_Key_Led_Beep\FreeRTOS_Key_Led_Beep.uvprojx`。
2. 按 `F7`（Project → Rebuild all target files），编译窗口应显示 `0 Error(s), 0 Warning(s)`。
3. 下载：
   - 仿真器：`Flash → Download`（F8）；
   - 串口 ISP：用 FlyMcu 下载 `Demo_Code\Output\FreeRTOS_Key_Led_Beep.hex`（BOOT0 接 3V3，下载完接回 GND 再复位）。
4. 串口助手选 **115200-8-N-1**，按复位键，应该看到：

```
==================================================
 FreeRTOS V9.0.0   STM32F103ZE   72MHz
 任务：LED(自动七彩) / KEY(按键) / PRINT(状态)
 K1 -> 暂停或恢复自动换色   K2 -> 蜂鸣器响 150ms
==================================================
tick=2000 颜色=紫 自动=1 空闲堆=17432B 栈余[LED=117 KEY=117 PRINT=200]
tick=4000 颜色=黄 自动=1 空闲堆=17432B 栈余[LED=117 KEY=117 PRINT=200]
```

5. 现象：
   - 彩灯每 800ms 自动换一种颜色（红→绿→蓝→黄→紫→青→白循环）；
   - 按 **K1**：暂停/恢复自动换色，并立刻换一个颜色，串口打印 `[K1] ...`；
   - 按 **K2**：蜂鸣器响 150ms，串口打印 `[K2] ...`。

---

## 3. 三个任务

| 任务 | 优先级 | 栈 | 干什么 | 靠什么让出 CPU |
|---|---|---|---|---|
| `Task_KEY` | 3（最高） | 128 字 = 512 B | 每 20ms 查一次外部中断置的按键标志，K1 切自动/手动，K2 蜂鸣 150ms | `vTaskDelay(20)` |
| `Task_LED` | 2 | 128 字 = 512 B | 自动七彩循环 | `vTaskDelay(800)` |
| `Task_PRINT` | 1 | 256 字 = 1 KB | 每 2s 打印节拍、颜色、空闲堆、各任务剩余栈 | `vTaskDelay(2000)` |
| 空闲任务 Idle | 0 | 128 字 | 内核自动创建 | — |

中断里只置标志（`g_key1_flag` / `g_key2_flag`），真正的动作放到任务里做——这是「中断 + 任务」配合的标准写法。

---

## 4. 从裸机例程改成 FreeRTOS，一共改了 8 处

| # | 位置 | 原来 | 现在 | 为什么 |
|---|---|---|---|---|
| 1 | `main.c` 开头 | `NVIC_PriorityGroup_2` | **`NVIC_PriorityGroup_4`** | FreeRTOS 要求 4 位优先级全部作抢占优先级，否则中断屏蔽判断会出错 |
| 2 | SysTick | `delay.c` 里 `SysTick->CTRL = 0x00` 抢占 SysTick 做查询式延时 | **SysTick 归 FreeRTOS 所有**，本工程不再使用 `delay.c` | 内核节拍靠 SysTick 中断产生，被抢走后任务永远无法切换 |
| 3 | 上下文切换 | 无 | `port.c` 里的 `PendSV_Handler` / `SVC_Handler` / `SysTick_Handler` | 启动文件里这三个是 `[WEAK]`，链接时自动被 port.c 的强定义覆盖 |
| 4 | 延时 | `delay_ms(150)` | **`vTaskDelay(pdMS_TO_TICKS(150))`** | 死等会把 CPU 占死，`vTaskDelay` 会切换到别的任务 |
| 5 | 主循环 | `while(1){ if(flag)... }` | **`xTaskCreate()` × 3 + `vTaskStartScheduler()`** | 多任务 |
| 6 | 按键/串口中断优先级 | 抢占优先级 1 | **抢占优先级 6** | 优先级数值 0~4 的中断不受 FreeRTOS 临界区屏蔽，**不能**调用 `xxxFromISR()`；本工程设成 6，以后想加 `xQueueSendFromISR()` 也不用改 |
| 7 | 堆 | 无 | `heap_4.c` + `configTOTAL_HEAP_SIZE = 20KB` | 任务栈和 TCB 都从这块堆里 `pvPortMalloc` 出来 |
| 8 | 栈溢出/钩子 | 无 | 实现了 `vApplicationStackOverflowHook()` | `configCHECK_FOR_STACK_OVERFLOW = 2` 时内核要求用户提供 |

另外 `stm32f10x_it.c` 里那三个中断函数**没有**被加进本工程（原模板本来就没编译它），所以不会和 port.c 重复定义——这也是它能直接编译通过的原因。

---

## 5. FreeRTOSConfig.h 里最该看懂的几项

```c
#define configCPU_CLOCK_HZ      ( SystemCoreClock )   /* 72MHz */
#define configTICK_RATE_HZ      ( 1000 )              /* 1ms 一个节拍，pdMS_TO_TICKS 才准 */
#define configMAX_PRIORITIES    ( 5 )                 /* 可用优先级 0~4 */
#define configMINIMAL_STACK_SIZE ( 128 )              /* 空闲任务栈，单位是“字” */
#define configTOTAL_HEAP_SIZE   ( 20 * 1024 )         /* heap_4 总堆，任务栈都从这里分 */
#define configCHECK_FOR_STACK_OVERFLOW 2              /* 栈溢出检查，必须配钩子函数 */

#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5  /* 中断优先级数值 ≥5 才能用 FromISR 函数 */
#define configKERNEL_INTERRUPT_PRIORITY  ( 15 << 4 )    /* 内核用最低优先级 */
```

**改了 `configMAX_PRIORITIES`、`configTOTAL_HEAP_SIZE` 之后要重新编译整个工程**（Rebuild），否则容易报奇怪的内存问题。

---

## 6. 想加第 4 个任务？照这个模板抄

```c
static TaskHandle_t s_task_my_handle = NULL;

static void Task_MY(void *pvParameters)
{
    (void)pvParameters;
    for (;;)
    {
        /* 你的活儿 */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/* 在 main 里、vTaskStartScheduler() 之前 */
xTaskCreate(Task_MY, "MY", 128, NULL, 2, &s_task_my_handle);
```

想用信号量/队列/软件定时器，就在 `main.c` 里加 `#include "semphr.h"`，`xSemaphoreCreateBinary()`；软件定时器用 `xTimerCreate()`（`timers.c` 已经在工程里了）。

---

## 7. 常见坑（踩到先看这张表）

| 现象 | 原因 | 处理 |
|---|---|---|
| 灯不闪、程序像卡死 | 用了 `delay_ms()`，把 SysTick 抢走或死等 | 全部换成 `vTaskDelay()`；不要再用原来的 `delay.c` |
| 一启动就进 `HardFault` / 停在 `configASSERT` | 优先级分组不是 `NVIC_PriorityGroup_4`，或中断优先级 < 5 却调了 `FromISR` 函数 | 见第 4 节第 1、6 条 |
| `xTaskCreate` 后任务没运行 | 堆不够，创建失败 | 看 `xPortGetFreeHeapSize()`，加大 `configTOTAL_HEAP_SIZE`；或加大栈 |
| 打印乱码 | 波特率不是 115200，或没勾 `Use MicroLIB` | Options → Target → 勾选 `Use MicroLIB`（本工程已勾） |
| 编译报 `cannot open source input file "FreeRTOSConfig.h"` | 头文件路径少了工程目录 | Options → C/C++ → Include Paths 里加上 `..\..\User\FreeRTOS_Key_Led_Beep` |
| 编译报 `FreeRTOSConfig.h` 里的宏未定义 | 用了别的版本内核 | 本工程的配置对应 **V9.0.0**，换内核版本要重新对照 |

---

## 8. 本工程的 Include Paths（换电脑/换路径时对照）

```
..\..\Libraries\CMSIS
..\..\Libraries\FWlib\inc
..\..\User
..\..\Libraries\FreeRTOS\Source\include
..\..\Libraries\FreeRTOS\Source\portable\RVDS\ARM_CM3
..\..\User\FreeRTOS_Key_Led_Beep
```

工程里新增的 `FREERTOS` 分组包含：`tasks.c`、`queue.c`、`list.c`、`timers.c`、`event_groups.c`、`port.c`、`heap_4.c`。
