# 构建思路与设计决策

## 01 · 起点

目标是在 STM32H747 双核平台上实现工业现场监测、参数配置、远程维护和在线升级。先用 ChipVerse 建立可重复验证的最小系统。首个版本在 STM32H747I-DISCO 上用 FreeRTOS 驱动心跳和串口监控，作为后续重构的回归基准。

## 02 · 用户确定的工程边界

整个项目分为 **Bootloader、双核主应用、Qt 上位机** 三个工程。CM7、CM4 是同一主应用的两个链接目标。仿真配置、公共源码和工具归入同一仓库，沿用同一份更新记录。

固件分四层。每层有独立职责，硬件访问集中在硬件抽象层。Qt 复用协议层，板级和寄存器操作留在固件侧。

| 层 | 代码位置 | 职责和依赖 |
| --- | --- | --- |
| 应用层 | [Bootloader](../firmware/bootloader/app)、[CM7](../firmware/application/CM7/app)、[CM4](../firmware/application/CM4/app)、[Qt](../host/qt/app) | 启动策略、任务调度、监测状态、界面交互。应用组合协议和板级服务 |
| 协议层 | [shared/protocol](../shared/protocol) | 纯 C 编解码，在 MCU 与 Qt 间共用。无 RTOS、Qt、寄存器依赖 |
| BSP 层 | [firmware/shared/bsp](../firmware/shared/bsp) | 板卡语义，包括 LED 有效电平、串口参数和错误提示。调用硬件抽象层 |
| 硬件抽象层 | [firmware/shared/hal](../firmware/shared/hal) | CMSIS 寄存器访问、时钟使能、GPIO、USART1、VTOR 和休眠 |

当前数据流为 CM7 心跳任务 → FreeRTOS 队列 → 监控任务 → 协议编码 → BSP 串口 → USART1。Qt 从离线日志读取同一帧并解码。状态帧使用 ASCII，tick 和 beat 均为无符号 32 位十进制，状态为 RUN 或 STALLED。后续的 Modbus 帧另行定义。

## 03 · 当前实现的暂定分区

| 构建目标 | Flash 起点 | 可用容量 | 初始栈顶 | 用途 |
| --- | --- | --- | --- | --- |
| boot | 0x08000000 | 128 KiB | 0x20020000 | CM7 引导占位 |
| cm7 | 0x08020000 | 896 KiB | 0x20020000 | CM7 主应用 |
| cm4 | 0x08100000 | 1024 KiB | 0x10020000 | CM4 主应用，使用本核 D2 SRAM 别名窗口前 128 KiB |
| sim | 0x08000000 | 1024 KiB | 0x20020000 | 独立仿真，替代前两项 |

这些是为分开构建和检查镜像选定的暂定值，尚未确定 OTA 暂存区、回滚方案或最终生产分区。[构建参数](../firmware/build.py) 是布局来源，[链接脚本](../firmware/linker/sections.ld) 限定各镜像范围。CM7 与 Bootloader 分时使用 DTCM。CM4 当前只等待，避免与 CM7 争用板载资源。双核可以分别链接，尚未验证两个内核同时运行。

## 04 · 后续待决

1. 先核对 ChipVerse 的 CM4 加载与复位方式，再决定启动握手、HSEM、共享 RAM、缓存一致性和两核外设分工。
2. 明确传感器与显示器型号，确定采样、设备状态、界面刷新和 Modbus 寄存器映射。Qt 后续接入实时链路。
3. 确定 SD 卡记录格式、WiFi 通信和远程维护接口。定义升级包验证、断电恢复、回滚和看门狗策略后再实现 Flash 擦写与启动跳转。

后续每次追加用户决策、选择理由、验证方法和仍待确认的事项。
