# DHT11 温湿度采集工程（野火指南者 STM32F103ZE）

在野火多功能调试助手中实时显示 DHT11 的温度、湿度数据。

## 1. 工程位置

```
Demo_Code/
├─ User/
│  └─ DHT11_Temp_Hum/          <-- 本工程
│     ├─ DHT11_Temp_Hum.uvprojx    Keil 工程（双击打开）
│     ├─ main.c                    主函数：初始化 + 每 2s 采样并打印
│     ├─ dht11.c / dht11.h         DHT11 单总线驱动（PE6，TIM4 微秒延时）
│     ├─ usart.c / usart.h         USART1 初始化 + printf 重定向
│     └─ systick.c / systick.h     1ms 系统时基与毫秒延时
├─ Libraries/                  标准外设库（已含 stm32f10x_tim.c）
└─ Output/                     编译产物（DHT11_Temp_Hum.hex）
```

## 2. 硬件连接

| 项目 | 说明 |
| --- | --- |
| 传感器接口 | 板上丝印 `DHT11/DS18B20`（原理图 U16） |
| 引脚 1 VCC | 3.3V |
| 引脚 2 DATA | **PE6**（板上已有 4.7K 上拉电阻） |
| 引脚 3 NC | 空 |
| 引脚 4 GND | GND |
| 串口 | 板载 USB 转串口 CH340G：PA9 = USART1_TX，PA10 = USART1_RX |

DHT11 模块（三针/四针小板）直接把 DATA 接到 PE6，VCC 接 3.3V，GND 接 GND 即可。

## 3. 编译与下载

1. 打开 `DHT11_Temp_Hum.uvprojx`（Keil MDK）。
2. 确认 Target 选项里已勾选 **Use MicroLIB**（printf 重定向必需，本工程已勾选）。
3. `Rebuild`（F7）编译，0 error 后 `Download`（F8）下载。
4. 下载完成后按复位键，程序开始运行。

## 4. 野火多功能调试助手设置

1. 用 USB 线连接板上 **USB 转串口** 接口（不是 USB-Device 那个口）。
2. 打开野火多功能调试助手 → 选择「串口助手」。
3. 串口号：设备管理器里 CH340 对应的 COMx；波特率 **115200**；数据位 8；停止位 1；无校验。
4. 点「打开串口」。

上电后应看到：

```
================================================
        DHT11 Temp & Humidity Monitor
        Board : Fire Guide STM32F103ZE
        DHT11 : DATA -> PE6
        UART1 : PA9(TX) / PA10(RX)  115200-8-N-1
================================================
DHT11 init done, start sampling ...

[  1250 ms] Temp: 26.0 C   Humi: 45.0 %RH
[  3270 ms] Temp: 26.0 C   Humi: 45.0 %RH
```

- 标签用英文，避免串口助手编码（GBK/UTF-8）不一致时出现乱码；若想看中文，把 `main.c` 里对应字符串改成中文，并把调试助手编码设为 GBK 即可。
- 勾选调试助手的「定时发送/时间戳」不是必需，本程序每行自带 `[xxxx ms]` 时间戳。

## 5. 代码要点

**单总线时序**（严格按奥松 DHT11 说明书表 7 实现）

| 阶段 | 主机动作 | 代码 |
| --- | --- | --- |
| 起始信号 | 拉低 18~30ms（取 20ms） | `SysTick_DelayMs(20)` |
| 释放总线 | 拉高 20~40us（取 30us）后切输入 | `DHT11_DelayUs(30)` + `PinInput()` |
| 等待应答 | 80us 低 + 80us 高 | `DHT11_WaitLevel()` 三级判断 |
| 读 40 位 | 每位 50us 低电平开头；高电平 26~28us = 0，70us = 1 | `DHT11_ReadBit()`，40us 处采样 |
| 校验 | 前 4 字节之和的低 8 位 = 校验字节 | 不一致则丢弃本次数据 |
| 采集周期 | 两次通信间隔 > 1s，取 **2s** | `SysTick_DelayMs(2000)` |

**微秒延时用 TIM4**：72MHz / 72 = 1MHz，一个计数就是 1us。
工程里的 CMSIS 是旧版，没有 `DWT` 结构体定义，所以不能用 DWT 周期计数器，统一用 TIM4 的 CNT 做 us 计时。

**数据解析**：`buf[0]` 湿度整数、`buf[1]` 湿度小数、`buf[2]` 温度整数（bit7 为符号位）、`buf[3]` 温度小数、`buf[4]` 校验。

## 6. 常见问题

| 现象 | 排查 |
| --- | --- |
| 一直打印 `No response` | DHT11 是否插好；VCC 是否 3.3V；DATA 是否在 PE6；上拉电阻是否 4.7K（板上自带） |
| 偶发 `Checksum error` | 正常现象，单总线受干扰，下一次采样会自动恢复；连续出现则检查线长（3.3V 供电建议 < 100cm） |
| 串口无任何输出 | 是否用了「USB 转串口」口；波特率是否 115200；是否勾选 Use MicroLIB 后重新编译 |
| 乱码 | 调试助手编码与程序输出编码不一致，本工程输出为纯 ASCII 标签，正常不会乱码 |
| 温度显示 ±0.5℃ 跳变 | DHT11 精度为 ±2℃，属正常 |
