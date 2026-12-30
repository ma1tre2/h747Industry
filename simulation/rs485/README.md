# CM4 MAX485 验证

## 配置与接线

[Max485.ioc](../../firmware/application/cubemx/Max485/Max485.ioc) 对应 STM32H747XIH6。用 STM32CubeMX 6.17.0 和 STM32CubeH7 V1.13.0 在临时目录打开副本生成代码。检查 CM4 的 usart.c、gpio.c、main.h 和 CM7 的时钟初始化。仓库构建使用独立的 [CMSIS 适配](../../firmware/shared/hal/rs485_port.c)，不编译临时生成的 HAL 文件。修改串口、引脚或时钟后同步核对 [配置头](../../firmware/shared/bsp/rs485/bsp_rs485_conf.h)。

| CM4 | MAX485 | 工作方式 |
| --- | --- | --- |
| PG14 | DI | USART6_TX，AF7 |
| PG9 | RO | USART6_RX，AF7 |
| PG6 | DE | 高电平发送 |
| PA15 | /RE | 低电平接收，调试保留 SWD |

上电 DE 和 /RE 均为低。发送先关闭接收，再使能驱动。等待 TC 后先打开接收，再撤销 DE，避免错过模型在 DE 下降沿返回的数据。错误或超时会恢复接收。每次调用使用一个总超时，接收不满时保留实际长度。BSP 只保护单次调用，多个任务共享总线时需在上层串行处理完整事务。

## 复现

在仓库根目录执行。需要 Arm GNU 工具链、Python、STM32CubeH7、Renode 1.17.1 和已安装的 ChipVerse 2.0.20。可用 RENODE_EXE 指定 renode.exe，CHIPVERSE_DIR 指定包含 resources 的安装目录。本机模型只在运行时读取。

~~~powershell
python firmware/build.py all
python firmware/check.py all
python simulation/rs485/run.py
python simulation/rs485/run.py --dual
~~~

| 测试 | 构建目标 | 说明 |
| --- | --- | --- |
| 单核 | rs485 | [max485.repl](max485.repl)，CM4 时基 64 MHz，USART6 时钟 32 MHz，BRR 为 3333，与 CubeMX 所选 HSI 和 APB2 二分频对应 |
| 双核 | probe4、probe7 | [dual.repl](dual.repl)，测试时基 CM4 为 200 MHz、CM7 为 400 MHz，USART6 时钟 200 MHz，BRR 为 20833。两核分别从 0x08100000、0x08000000 加载，CM7 通过 USART1 输出结果 |

正式 cm4 目标只调用初始化，不发送测试帧。测试镜像与正式镜像占相同 Flash 区域，请分开运行。诊断中的时钟、复位入口和 SRAM 映射由模型给定。双核测试使用独立 NVIC 和 SRAM4 地址 0x38000000，未经过 Bootloader。

## 通过标准

1. CM4 连续三次发送同一帧 `01 04 00 00 00 02 71 CB`。测试模型把 USART6 与 AtlasFieldSensor 相连，PG6 经 [LineSwitch](LineSwitch.cs) 接方向输入 0，PA15 接输入 1。第二次只屏蔽模型收到的 DE 信号，模拟断线，第三次自动恢复。
2. 两次正常应答均为 9 字节，检查站号、功能码、字节数和 CRC。末次读到模型原始值 247、532。共计三次发送使能，从站收到 16 字节，回复两次。第二次接收超时设为 100 ms，计时含发送，断言允许合计 100～130 ms。实测 100 ms。
3. 脚本读取 GPIO、复用、USART6 与时钟使能寄存器，确认结束时 DE 和 /RE 均为低。双核还检查 CM7 的串口输出。下方 1 表示响应有效，23 表示接收超时，均为测试程序编码。

~~~text
[CM4] station 1 (3 requests): 1 23 1 middle_ms=100 (1=valid, 23=RX timeout)
~~~

主机故障注入使用 MinGW GCC。编译一次后直接运行可执行文件即可复测。

~~~powershell
gcc -std=c11 -Wall -Wextra -Werror -Ifirmware/shared/bsp/rs485 -Ifirmware/shared/hal simulation/rs485/test_driver.c firmware/shared/bsp/rs485/bsp_rs485.c -o firmware/build/rs485_host.exe
.\firmware\build\rs485_host.exe
~~~

## 验证边界

ChipVerse 画布仍保留原 CM7 心跳。该版本在导入双核测试固件时报告 ELF 内存布局不受支持，画布未接入 USART6 从站。这里的收发结论来自独立 Renode 模型。模型按字符传送数据，主机测试通过人为延迟 TC 验证方向切换逻辑。实际停止位、电气兼容性、收发器切换延时和总线终端需实板测量。现由[温湿度驱动](../../firmware/shared/bsp/climate)调用[共享 FC04 协议](../../shared/protocol/modbus_rtu.c)。[Industry 调试目标](../drivers)另行使用 CubeMX 生成的 HAL 和 100 MHz APB2。
