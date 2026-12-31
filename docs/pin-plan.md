# STM32H747 引脚与驱动方案

设计对象为 STM32H747XIH6（TFBGA240）。九项外设均已纳入[双核配置](../firmware/application/cubemx/Industry/Industry.ioc)。[驱动验收](../simulation/drivers)区分主机、模型与待测实板项目。

## 一、目标板引脚

| 内核与模块 | 引脚分配 | CubeMX 与驱动策略 |
| --- | --- | --- |
| CM4 · MAX485 | PG14 TX → DI，PG9 RX ← RO，PG6 → DE，PA15 → /RE | USART6 异步 AF7，方向用两路普通 GPIO，初始接收 |
| CM4 · 温湿度 | MAX485 A/B 接模块 A/B | 不另占 MCU 引脚。Modbus RTU 参数暂按站号 1、功能码 04、起址 0、两个输入寄存器 |
| CM4 · 水浸 | PC4 → ADC1_INP4 | 单端 16 位，软件触发单次转换，387.5 周期，先轮询原始码再按实测参考电压换算 |
| CM7 · W5500 | PA5/PA6/PA7 分别为 SCK/MISO/MOSI，PA4 CS，PB7 RST | SPI1 AF5，全双工主机，Mode 0、8 位、MSB 先发。建议 CS 上电即高，RST 按复位时序释放。先轮询，不占 INT |
| CM7 · BL24C16F | PD12 SCL，PD13 SDA | I²C4 AF4 开漏，外接上拉。7 位基址 0x50，按 16 字节页及 256 字节地址块拆分。与引导程序共用，测试避开启动记录 |
| CM7 · SDNAND | PD6 CK，PA0 CMD，PB14/PB15/PB3/PB4 为 D0～D3 | SDMMC2 四线，CK 用 AF11，其余 AF9。先读卡信息，后用专用测试区验证读写；IDMA 与 D-Cache 一致性单独验收 |
| CM7 · SDRAM | FMC Bank 2，详见下表 | AF12，32 位数据，12 行地址位、9 列地址位、4 个内部 Bank。帧缓冲候选起点 0xD0000000 |
| CM7 · RGB LCD | LTDC 引脚见下表，PB0 背光，PH5 复位，PI11 供电使能 | AF14，RGB565，暂按 800×480、约 33.33 MHz。先验收 SDRAM，再输出色条，最终按面板核对 |
| CM7 · 电容触摸 | PB10 SCL，PB11 SDA，PB12 RST，PB5 INT | GPIO 模拟 I²C。时钟和数据均开漏并外接上拉，GT911 复位阶段用 INT 选址，再切回输入 |

保留 PA9/PA10 给 USART1 调试（115200 8N1），PA13/PA14 给 SWD。关闭占用 PA15、PB3、PB4 的完整 JTAG 与 SWO。PH0/PH1 分配给 25 MHz HSE。USB CDC 和看门狗不随本批外设自动启用。

| 总线 | 信号 | 引脚按信号顺序排列 |
| --- | --- | --- |
| FMC | D0～D7 | PD14、PD15、PD0、PD1、PE7、PE8、PE9、PE10 |
| FMC | D8～D15 | PE11、PE12、PE13、PE14、PE15、PD8、PD9、PD10 |
| FMC | D16～D23 | PH8～PH15 |
| FMC | D24～D31 | PI0、PI1、PI2、PI3、PI6、PI7、PI9、PI10 |
| FMC | A0～A11 | PF0～PF5、PF12～PF15、PG0、PG1 |
| FMC | BA0、BA1、NBL0～NBL3 | PG4、PG5、PE0、PE1、PI4、PI5 |
| FMC | SDCLK、SDCKE1、SDNE1、SDNRAS、SDNCAS、SDNWE | PG8、PH7、PH6、PF11、PG15、PC0 |
| LTDC | R3～R7、G2～G7、B3～B7 | 红 PJ2～PJ6，绿 PJ9～PJ11 和 PK0～PK2，蓝 PJ15 和 PK3～PK6 |
| LTDC | HSYNC、VSYNC、CLK、DE | PI12、PI13、PI14、PK7 |

## 二、目标板与仿真边界

- 以上九项共占 101 个独立 MCU 引脚，另计 4 个调试引脚和 PH0、PH1 两个晶振引脚。已检查 107 个物理引脚无重复，并核对 CubeMX 生成结果、内核归属、SDMMC2 中断向量与 IDMA 缓冲区布局。未验证实物布线。
- 当前 sim 继续用 PI12 驱动 LD1。目标板启用 LTDC 后将 PI12 交给 HSYNC，禁用该配置中的 LED 初始化和写操作，保留串口心跳。不能同时驱动。
- DISCO 全功能模板的 PG14、PG9、PG6 被 QSPI 使用，PC4 和 PA7 与板载以太网有关，PA5、PC0 和多根触摸脚与 USB HS ULPI 有关，PH5 是板载 SDRAM 的 SDNWE。目标板改用 PC0 作 SDNWE、PH5 作屏复位。DISCO 原装屏走 DSI。不能照目标板表直接在实物 DISCO 上接线。
- ChipVerse 外设画布使用 Atlas H747，启用板载 W5500、USART6 温湿度和 ADC 水浸，Iris 屏以 J3 排线连接。原 h747-cm7 仍用于 DISCO 心跳。独立采集和 CM7 模板用于分项回归。 [Atlas 复现说明](../simulation/atlas) · [独立测试](../simulation/drivers)

## 三、驱动组织

| 文件 | 责任 |
| --- | --- |
| xxx.h | 对外 API、参数类型、返回值与错误码，不暴露具体 GPIO 或 HAL 句柄 |
| xxx.c | 初始化、收发、超时、异常恢复与状态管理，调用硬件抽象接口 |
| xxx_conf.h | 可选。集中配置引脚映射、缓冲区大小、默认超时、功能开关。避免与 CubeMX 生成的引脚定义重复 |

应用层调度采集，协议层处理 Modbus RTU 帧、CRC 和寄存器解释，BSP 处理收发器方向，硬件抽象层封装 UART、GPIO 和时基。CubeMX 生成文件与手写驱动分开维护。

## 四、已实施模块 · CM4 MAX485

[CubeMX 工程](../firmware/application/cubemx/Max485/Max485.ioc) · [BSP](../firmware/shared/bsp/rs485) · [测试接线与结果](../simulation/rs485)

1. **配置**。仅对 CM4 启用 USART6 异步收发，PG14/PG9 使用 AF7、推挽、无上下拉、低速。PG6/PA15 分别标为 RS485_DE、RS485_nRE，推挽输出，预置低电平。使用 SWD。真实 MAX485 采用 5 V 供电，实接前确认模块 RO 输出与 MCU 输入的电平兼容性。
2. **与参考工程的区别**。参考初始化为 115200，温湿度后端再切到 9600。本次直接使用 9600、8N1、无流控，按实际模块手册修订。DMA1 Stream2 RX、Stream3 TX 仅为规划，首轮用有超时的轮询。
3. **接口**。bsp_rs485.h、bsp_rs485.c、bsp_rs485_conf.h 提供初始化、限时发送、限时接收并返回实际长度。超时、参数错误、忙、未初始化、串口故障分别返回。方向切换为内部实现。测试默认接收超时 100 ms，发送超时 300 ms，调用方收发缓冲区各 256 字节。
4. **方向**。空闲 DE=0、/RE=0。发送前先置 /RE=1，再置 DE=1。最后一字节等 TC，不只等 TXE。按当前仿真模型先拉低 /RE，再拉低 DE，处理可能的本地回读。任何失败路径都恢复接收，所有等待均有期限。
5. **验收**。使用测试帧 `01 04 00 00 00 02 71 CB` 检查链路。正常响应为 9 字节，检查地址、功能码、字节数和 CRC。屏蔽第二次请求后超时，重新接入后恢复通信。现已使用温湿度驱动复测，停止位电气时序仍需实板验证。

参考资料：[STM32H747 数据手册](https://www.st.com/resource/en/datasheet/stm32h747xi.pdf) · [DISCO 原理图](https://www.st.com/resource/en/schematic_pack/mb1248-h747i-d04-schematic.pdf) · [MAX485](https://www.analog.com/en/products/MAX485.html) · [W5500](https://docs.wiznet.io/Product/Chip/Ethernet/W5500)
