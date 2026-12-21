# FreeRTOS_LCD_Monitor —— 温湿度 / 时钟 / 个人信息 三合一监控屏（带触摸切屏）

在 `FreeRTOS_Key_Led_Beep` 的基础上，加上 **3.2 寸 ILI9341 液晶（FSMC 8080 并口）**、**片内 RTC**、**DHT11 温湿度**、**XPT2046 电阻触摸**，用 5 个 FreeRTOS 任务管理。

编译结果：**0 Error，0 Warning**，Code=20000 B，RO=3152 B，RW=216 B，ZI=21856 B（RAM 64KB，够用）。

---

## 1. 功能一览

| 操作 | 效果 |
|---|---|
| 上电 | 屏幕白底黑字显示第 1 页「环境监测」：温度、湿度、时间、日期 |
| **K1 按一下** | 切到下一屏，两屏循环 |
| **用手指/笔尖点一下屏幕** | 和按 K1 完全一样，切到下一屏（XPT2046 电阻触摸） |
| **把板子晃一下** | MPU6050 计一步，屏幕「步数」加 1（显示在温湿度下面） |
| K2 按一下 | 蜂鸣器响 150ms（保留） |
| RGB 灯 | 一直在自动七彩轮换（保留） |
| 串口 115200 | 回显 + 每 2s 打印系统状态；可发命令校时（见第 5 节） |

两页内容：

```
第 1 页  环境监测                 第 2 页  个人信息
┌──────────────────┐          ┌──────────────────┐
│    环境监测       │          │    个人信息       │
│ ─────────────    │          │ ─────────────    │
│ 温度   24.5 C     │          │ 姓名             │
│ 湿度   55 %       │          │     杨韵琪        │
│ 步数     12 步    │          │                  │
│                  │          │ ─────────────    │
│ 时间  09:41:07    │          │ 学号             │
│ 日期  2026-12-21  │          │  2021xxxxxxxx    │
│                  │          │                  │
│  K1/TAP NEXT PAGE │          │ K1/TAP NEXT PAGE │
└──────────────────┘          └──────────────────┘
```

---

## 2. 怎么跑起来

1. 打开 `Demo_Code\User\FreeRTOS_LCD_Monitor\FreeRTOS_LCD_Monitor.uvprojx`。
2. `F7` 重新编译，应显示 `0 Error(s), 0 Warning(s)`。
3. 下载到开发板（J-Link / ST-Link / DAP 均可，工程里已配好 STM32F103ZE 的 Flash 算法）。
4. 打开串口助手：**115200，8-N-1**。开机应打印：

```
 FreeRTOS V9.0.0   STM32F103ZE   72MHz
 温湿度 + RTC 时钟 + LCD(ILI9341) 显示
 K1 或 点屏幕 切屏   K2 蜂鸣   RGB 自动七彩
 LCD ID = 0x9341 (ILI9341，正常)
 RTC 使用 LSE 外部晶振
```

**如果 LCD ID 读出来不是 0x9341**（比如 0x0000 / 0xFFFF），说明并口没通：
打开 `lcd.c` 顶部把 `#define LCD_SWAP_CMD_DATA 0` 改成 `1` 再编译一次。
野火文档里的 CMD/DATA 地址写法与信号语义相反，我按「RS 高 = 数据」的物理语义取的地址：
`CMD = 0x60000000`、`DATA = 0x60020000`。这个宏就是给这两种写法准备的开关。

---

## 3. 接线（野火指南者 3.2 寸屏模组，液晶接口 JP8）

| 信号 | 引脚 | 说明 |
|---|---|---|
| LCD_CS | PD7 | FSMC_NE1 |
| LCD_RS(DC) | PD11 | FSMC_A16 |
| LCD_WR | PD5 | FSMC_NWE |
| LCD_RD | PD4 | FSMC_NOE |
| LCD_RST | PE1 | 复位 |
| LCD_BK | PD12 | 背光，**低电平点亮** |
| DB0~DB15 | PD14,PD15,PD0,PD1,PE7~PE15,PD8,PD9,PD10 | 16 位并口 |
| TP_CS | PD13 | 触摸片选 |
| TP_CLK | PE0 | 触摸 SPI 时钟（软件模拟） |
| TP_MOSI | PE2 | 触摸数据输出 |
| TP_MISO | PE3 | 触摸数据输入 |
| TP_IRQ | PE4 | 有触摸时为低电平 |

其他板载外设：K1=PA0、K2=PC13、RGB=PB5/PB0/PB1（共阳，低电平亮）、蜂鸣器=PA8、USART1=PA9/PA10、DHT11 数据=PE6。

---

## 4. 文件清单（本工程独有部分）

| 文件 | 作用 |
|---|---|
| `main.c` | 5 个任务 + 两页界面绘制 + 串口命令 + 栈溢出钩子 |
| `lcd.c / lcd.h` | ILI9341 驱动：FSMC 初始化、初始化序列、清屏、填充、画点、画线、ASCII/GBK 混排文字、32 点阵大字 |
| `font_ascii.c / .h` | 8×16 ASCII 字模（95 个字符，0x20~0x7E） |
| `font_hz.c / .h` | 16×16 汉字字模（24 字，含「步」「数」）+ 按 GBK 内码查表 `HZ16_Find()` |
| `font_name32.c / .h` | 32×32 姓名点阵（微软雅黑生成，姓名专用），`HZ32_Find()` |
| `rtc.c / rtc.h` | 片内 RTC（LSE 优先，失败回落 LSI）+ 公历换算 + BKP 判断首次上电 |
| `dht11.c / dht11.h` | DHT11 驱动，FreeRTOS 版（TIM4 做微秒延时，读取放临界区） |
| `touch.c / touch.h` | XPT2046 电阻触摸，软件模拟 SPI，去抖后给出「点击一次」事件 |
| `mpu6050.c / .h` | MPU6050 六轴驱动：PB6/PB7 软件模拟 I2C，±4g，读三轴加速度（陀螺接口也留着） |
| `led.c / beep.c / key.c / usart.c` | 沿用原例程 |
| `FreeRTOSConfig.h` | 内核配置：1kHz 时基、5 个优先级、20KB 堆、栈溢出检查（方式 2） |

## 5. 任务划分

| 任务 | 优先级 | 栈（字） | 周期 | 干什么 |
|---|---|---|---|---|
| Task_ENV | 4 | 192 | 2s | 读 DHT11 温湿度 |
| Task_IMU | 3 | 192 | 20ms | 读 MPU6050 加速度，晃一下记一步 |
| Task_KEY | 3 | 192 | 20ms | 扫 K1/K2 标志 + 扫触摸，负责切屏 |
| Task_LED | 2 | 128 | 800ms | RGB 换色 |
| Task_LCD | 2 | 320 | 500ms | 刷新屏幕（页变了整页重绘） |
| Task_PRINT | 1 | 384 | 100ms | 串口回显、解析校时命令、每 2s 打状态 |

任务间共享的变量都用 `volatile uint8_t`（Cortex-M3 单字节读写是原子的），没有用信号量/队列，够用且不会踩坑。

---

## 6. 串口命令

| 发送 | 作用 |
|---|---|
| 任意字符 | 原样回显 |
| `SET 2026-12-21 10:30:00` | 校时（RTC 写入新时间） |
| 自动打印 `[STEP] 3` | 每记一步就往串口打一行，方便确认计步是否生效 |

时间方案：片内 RTC + 外部 32.768kHz 晶振，开发板上有纽扣电池就能掉电继续走。
第一次上电（BKP 里没有魔数）会写入默认时间 **2026-12-21 09:00:00**，之后用串口 `SET` 校准一次即可。

---

## 7. 怎么改姓名 / 学号

打开 `main.c` 最上面两行：

```c
#define STUDENT_NAME "杨韵琪"      /* 最多 3 个汉字（32 点阵字库里只有这三个字） */
#define STUDENT_ID   "000000000000"  /* 12 位学号，纯数字，随时可改 */
```

- **改学号**：直接改字符串就行，数字用的是 ASCII 字库，不用重新做字模。
- **改姓名**：字库 `font_name32.c` 里只有「杨 韵 琪」三个字。换名字要重新生成点阵——
  用 `%TEMP%\fontgen\gen32.ps1`（微软雅黑 23pt 渲染 → 取笔画包围盒 → 居中裁成 32×32 → 每行 4 字节），
  把 `$cnList` 改成新名字的三个字，运行后把生成的 `font_name32.c/h` 覆盖到工程里再编译。
  16×16 的普通汉字同理用 `gen_font.ps1` 的 `$cnList` 增删。
- 字库里找不到的字，屏幕上会画一个空心方框提示「缺字」，不会死机。

---

## 8. 触摸是怎么做的

XPT2046 是电阻触摸控制器，用 5 根线接在普通 GPIO 上，**没有用硬件 SPI**，全部软件模拟：

```
CS 拉低 → 发 8 位命令(0x90 测 X / 0xD0 测 Y) → 读 12 位 ADC → CS 拉高
```

判定流程（`Touch_Scan()`，20ms 调一次）：

1. 读 PE4（TP_IRQ），低电平 = 有手指按下；
2. 连续 3 次（约 60ms）都按下才认账，滤掉抖动；
3. 读一次 X/Y 原始值，落在 60~4040 之外判为干扰，丢弃；
4. 用 `s_hold` 锁存，保证「按一下只切一次屏」，松手才复位。

因为只用来「点一下切屏」，**不依赖坐标精度，所以没做四点校准**。若要拿坐标做画板，
用 `Touch_Calibrate(x_min, x_max, y_min, y_max)` 填四个角实测的原始值，再用
`Touch_SetOrientation(swap, inv_x, inv_y)` 调整方向即可。

调试小技巧：点屏幕时串口会打印一行，能直接看到触摸是否被识别、坐标偏不偏：

```
[TOUCH] raw(1832,2045) -> 屏幕(98,152)，切到第 1 页
```

---

## 9. MPU6050 计步是怎么做的

**接线（模块 4 根线，和屏幕、DHT11 都不冲突）**

| MPU6050 | 板子 | 说明 |
|---|---|---|
| VCC | 3.3V | 不要接 5V |
| GND | GND | |
| SCL | PB6 | 软件模拟 I2C |
| SDA | PB7 | 软件模拟 I2C |
| AD0 | 悬空或 GND | 地址 0x68（接 3.3V 就变 0x69，代码里改 `MPU_ADDR`） |
| INT | 不用接 | 本工程用查询，不用中断 |

**判定思路（不用浮点、不用 sqrt，纯整数）**

1. 初始化：唤醒 → 采样率 125Hz → DLPF 44Hz → 加速度 **±4g**（8192 LSB/g）。
2. 每 20ms 读一次三轴加速度 `ax,ay,az`。
3. 各轴先 `/4` 再平方求和 `q = x²+y²+z²`：静止时 1g 落在竖直轴上，q ≈ 4.19e6。
4. 状态机：
   - 平时 `armed=0`，只要 `q > 7650000`（≈1.35g）就认为「晃起来了」→ `armed=1`，并且**距离上一步超过 280ms** 才 `s_steps++`；
   - `armed=1` 之后必须等 `q < 4700000`（≈1.06g，晃完回落）才复位，**保证一次晃动只加一步**。
5. 步数放在 `volatile uint16_t s_steps`，`Task_LCD` 每 500ms 把它打到屏幕上；每记一步串口打印 `[STEP] N`。

**要调灵敏度就改这三个宏（`main.c` 里 `MPU6050 计步参数` 那一段）**

| 宏 | 现值 | 调大的效果 |
|---|---|---|
| `STEP_Q_HI` | 7650000（≈1.35g） | 更难触发，要晃得更用力 |
| `STEP_Q_LO` | 4700000（≈1.06g） | 更难复位，晃完要多等一下才能计下一步 |
| `STEP_MIN_MS` | 280 | 两次计步的最小间隔变大，防连击更强 |

> 阈值是按「±4g 量程、8192 LSB/g」算的：1.35g → 2765 → 2765²×3 轴上界，实际用单轴 1.35g 已经足够越过 7650000。
> 如果你换了 ±2g 量程，这个数要跟着改。

**没接模块会怎样**：`MPU6050_Init()` 读不到 `WHO_AM_I` 就返回 1，`s_mpu_ok=0`，屏幕「步数」显示 `--`，其他功能完全不受影响，串口会打印一行提示。

---

## 10. 踩过的坑（都已在代码里解决）

| 坑 | 现象 | 解决 |
|---|---|---|
| 原 LCD 驱动源码丢失 | `Output\bsp_ili9341_lcd.d` 指向的 `.c` 全盘搜不到（只有 2018 年的 .o） | 整个 ILI9341 驱动重写 |
| CMD/DATA 地址文档自相矛盾 | 野火文档「代码清单 7」把 CMD 标成 0x60020000，与物理语义相反 | 按「RS 高=数据」取地址，并留 `LCD_SWAP_CMD_DATA` 开关 + 开机读 ID 自检 |
| 中文字库依赖外部字库芯片 | 野火驱动用字库芯片取模，本板没有 | 用 PowerShell + System.Drawing 把系统字体栅格化成 C 数组 |
| SimSun 12pt 数字被裁边 | 8px 格子里放不下 8.78px 宽的数字 | 渲染时横向 `ScaleTransform(0.88,1.0)` 压一下 |
| 16×16 汉字放大 3 倍发糊 | 姓名字号不够大气 | 姓名改用原生 32×32 点阵（雅黑 23pt） |
| DHT11 在 RTOS 下卡死 | 原例程用 `SysTick_DelayMs`，与 FreeRTOS 时基冲突 | 20ms 起始信号改 `vTaskDelay`，40 位读取包 `taskENTER_CRITICAL()` |
| `configCHECK_FOR_STACK_OVERFLOW=2` 链接报错 | `L6218E: Undefined symbol vApplicationStackOverflowHook` | 在 main.c 里实现该钩子（打印任务名后死循环） |
| include 路径漏 `..\..\User` | `#5 cannot open source input file "stm32f10x_conf.h"` | IncludePath 里补上 |
| UV4 提示 requires elevation | 无法命令行编译 | UV4.exe 勾了「以管理员身份运行」，用 `Start-Process -Verb RunAs` 启动 |
| 源文件是 GBK | 直接用 UTF-8 编辑器改会乱码 | 用 `[Text.Encoding]::GetEncoding(936)` 读写 |

---

## 11. 想再加一个任务？

1. 在 `main.c` 顶部加 `#define XXX_TASK_PRIO 2` / `#define XXX_TASK_STACK 128`；
2. 写 `static void Task_XXX(void *pvParameters)`，里面**必须有 `vTaskDelay`**，不能写死循环；
3. 在 `main()` 里 `xTaskCreate(Task_XXX, "XXX", XXX_TASK_STACK, NULL, XXX_TASK_PRIO, NULL);`；
4. 优先级别超过 4（Task_ENV 是 4），栈不够就调大 `configTOTAL_HEAP_SIZE`。