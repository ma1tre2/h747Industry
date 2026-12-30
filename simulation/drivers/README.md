# H747 双核外设配置与复测

[Industry.ioc](../../firmware/application/cubemx/Industry/Industry.ioc) · [引脚表](../../docs/pin-plan.md) · [BSP](../../firmware/shared/bsp) · [硬件适配](../../firmware/shared/hal) · [Modbus RTU](../../shared/protocol/modbus_rtu.h)

## 构建与复测

在仓库根目录使用 Python 3.9+、Arm GNU Toolchain 13.3.1、STM32CubeMX 6.17.0 和 STM32CubeH7 V1.13.0。主机测试需要 GCC。模型测试使用 Renode 1.17.1 和本机已安装的 ChipVerse 2.0.20 H747 模型。可分别设置 CUBEMX_DIR、STM32CUBE_H7、CC、RENODE_EXE 和 CHIPVERSE_DIR。工具链、模型、生成文件和固件产物不随仓库分发。

~~~powershell
python firmware/industry.py
python firmware/industry.py --generated firmware/build/industry/generated --bench
python firmware/check_industry.py
python simulation/drivers/test.py
python simulation/drivers/acquisition.py
python simulation/drivers/renode.py
~~~

第一条命令在临时目录生成代码，保存到 firmware/build/industry/generated 并编译双核。第二条使用同一份生成代码建立测试镜像。可附加 `--core CM4` 或 `--core CM7` 单独编译。第三条检查 107 个物理引脚、内核归属、生成配置、向量表和 IDMA 地址。单独运行单元测试可用 `python simulation/drivers/test.py water` 等命令，参数对应下表驱动目录。

[industry.py](../../firmware/industry.py) 只在构建目录调整启动入口。保留生成的 HSEM 启动同步和 SDMMC2 IRQ，补上 HAL 毫秒时基，延后 LTDC 初始化。SD 卡初始化失败时允许继续检查其他设备。仅在 CubeMX 点生成代码不会自动接入手写 BSP。原 [MAX485 回归平台](../rs485) 继续独立运行。

| 镜像目录，均位于 firmware/build/industry | 用途 |
| --- | --- |
| CM4、CM7 | 分别为 industry_cm4.elf 和 industry_cm7.elf。调试入口见 [CM4](../../firmware/application/CM4/app/industry.c) 和 [CM7](../../firmware/application/CM7/app/industry.c) |
| acquisition、bench | 各有一个 atlas_test.elf，分别由本目录两个 Renode 脚本加载。仅供隔离仿真，含测试数据、固定时钟和虚拟存储写入逻辑 |

两个调试镜像的 Flash 起点为 0x08100000 和 0x08000000。CM7 占用 Bootloader 起始区，不能与引导镜像同时部署。调试入口暂用裸机轮询及 HAL SysTick，未修改已有 FreeRTOS 心跳的任务、分区或 Qt 界面。CM4 可查看 climate_sample、water_sample、modbus_exception 及各状态变量。CM7 在 USART1 输出各项 OK 或 CHECK，通过 ethernet_link、sector_count、touch_type、touch_sample 及状态变量查看详情。W5500 初始化成功和以太网链路接通分别记录。

## 逐项验收

| 模块 | 接口和参数 | 验证内容 |
| --- | --- | --- |
| climate | BSP_Climate_Read，复用 MAX485，站 1、FC04、起址 0、2 个寄存器 | 模型返回 24.7 °C、53.2 %RH。主机验证负温编码、错误 CRC、站号、超范围和 5 字节异常帧。双核回归验证 100 ms 超时后恢复 |
| water | BSP_Water_Read，PC4、ADC1_INP4、16 位、387.5 周期、8 次均值 | 依次输入 330、1650、990、330 mV，状态为干、湿、湿、干。上一读数保留在调用方，失败时不覆盖 |
| w5500 | BSP_W5500_Init、Link、Connect、Send、Receive、Close，SPI1 Mode 0，软件片选 | 版本 4，虚拟 socket 0 客户端收 PING，发 PONG。主机另测断网、超时、指针回绕。调试入口只设实验参数并读取链路，不主动连接 |
| eeprom | BSP_EEPROM_Read、Write，I²C4，7 位地址 0x50～0x57 | 模型在偏移 1789 连续写读 35 字节，跨 16 字节页和 256 字节地址块。主机另测越界、ACK 忙及超时。调试入口只读末字节 |
| sdnand | BSP_SD_Init、Read、Write，SDMMC2 四线，512 字节逻辑块 | 临时 8 MiB 镜像，检查测试标记后写读第 7 块并逐字节比较。主机另测非对齐缓冲、缓存操作、超时和越界。调试入口只读第 0 块 |
| sdram | BSP_SDRAM_Init、Check，FMC Bank 2，32 MiB | 初始化命令、自动刷新、行列参数、数据位和地址抽样、首尾字恢复。模型检查非法命令、刷新和访问计数。未遍历全部存储单元 |
| lcd | BSP_LCD_Init、Fill、Bars、Backlight，LTDC RGB565 | SDRAM 检查通过后启用，帧缓冲从 0xD0000000 开始。主机检查 384000 个像素和越界裁剪拒绝，模型抽查白、红、黑三处读值 |
| touch | BSP_Touch_Init、Read，PB10/PB11 开漏，PB12 复位，PB5 选择地址后作为输入 | GT911 模型通过软件 I²C 读到 (731,419)，抬手后清除状态，两次应答。主机另测 GT911 第二地址、FT5x06 兼容路径和坐标越界。当前只返回第一触点 |

各驱动按单任务所有权使用，调用方串行调度同一设备的事务。EEPROM 多页写和 SD 多块写不提供掉电原子性。EEPROM 地址分区与引导记录保护由上层统一管理。SD 使用 AXI SRAM 中 32 字节对齐的独立缓冲，启动 IDMA 前后按方向处理缓存。主机仅核验缓存操作顺序，实机开启 D-Cache 后需另测。

## 仿真和实物的区别

- CM4 模板使用 ADC 通道 4 输入和 USART6 从站。CM7 模板连接 SPI1、I²C4、SDMMC2、FMC、LTDC 及 GPIO 模拟 I²C。脚本直接加载安装目录的模型，没有修改 ChipVerse 图形画布。CM4 和 CM7 模板分别运行，两个 Industry 目标同时上电的 HSEM 时序未验证。
- 模板使用固定时钟和电源就绪条件。目标时钟暂按 HSE 25 MHz、CM7 400 MHz、CM4 200 MHz、APB2 100 MHz。CubeMX 生成电源设置为直接 SMPS，与参考工程源码的 LDO 不同。上实板前须按原理图核对供电、晶振、总线电平和复用冲突。
- 模型不完整模拟 ADC 校准和采样时序、SPI 分频、I²C 上拉和时序、SD 总线宽度、LTDC 像素极性等。当前验证覆盖逻辑收发和帧缓冲，未证明实际显示波形、传输速率或硬件可靠性。
- SDRAM 时钟 100 MHz，暂按 64 ms 内刷新 4096 行，计数 1542。目标模式字 0x220 对应 CAS 2。测试构建另设 CAS 3、模式字 0x230，以匹配本机 ChipVerse 存储模型。LCD 按参考 800×480 屏的时序和约 33.33 MHz 像素时钟配置。供电、存储器和屏幕型号确认前只用于仿真。
- 水浸参考电压、阈值、温湿度寄存器及负温转换规则均需按实际器件标定。驱动参数集中在各模块的配置头。变更硬件连接或时钟时同步检查 .ioc、硬件适配、模型和对应断言。
