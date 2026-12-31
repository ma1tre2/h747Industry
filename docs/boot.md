# 第 3 步 · STM32H747 双核启动与 A/B

[分区常量](../firmware/shared/boot/layout.h) · [构建和地址检查](../firmware/slots.py) · [仿真和故障测试](../simulation/boot)

## 构建

依赖 Arm GNU Toolchain、STM32CubeMX、STM32CubeH7 1.13.0 及其中的 OpenAMP / libmetal。沿用 `STM32CUBE_H7` 和 `CUBEMX_DIR`。在仓库根目录执行以下命令。第一次可不传 `--generated`，自动从 Industry.ioc 生成外设代码。

~~~powershell
python firmware/slots.py --release 1
python firmware/slots.py --generated firmware/build/industry/generated --release 1 --sim
~~~

硬件目标在 `firmware/build/slots`，仿真目标在 `firmware/build/slots-sim`。每个目录各有六份 ELF、BIN 和一份 flash.json，链接脚本和 MAP 位于各核的 fixed、app 子目录。构建失败时不保留旧清单。旧 build.py 和 industry.py 的直启镜像仅供独立回归，不能和本布局混烧。

## Flash 与烧录

适用于 STM32H747xI 2 MiB、双 Bank 正常映射、两核均使能、无 Bank 交换。两核复位地址须分别指向 0x08000000、0x08100000。实板应先读取并核对选项字节。构建和测试脚本不会修改选项字节或擦写实板。扇区规格见 [ST 数据手册的 Flash memory 章节](https://www.st.com/resource/en/datasheet/stm32h747xg.pdf#page=22)。

下表均含末地址。BIN 的写入起点、链接向量表和运行时 VTOR 相同。ELF 由自身的 PT_LOAD 指定装载地址。

| 目标 | 地址范围 | 大小 | Bank / 扇区 |
| --- | --- | ---: | --- |
| CM7_Bootloader | 0x08000000–0x0801FFFF | 128 KiB | 1 / S0 |
| CM7_App_A | 0x08020000–0x0807FFFF | 384 KiB | 1 / S1–S3 |
| 保留 | 0x08080000–0x0809FFFF | 128 KiB | 1 / S4 |
| CM7_App_B | 0x080A0000–0x080FFFFF | 384 KiB | 1 / S5–S7 |
| CM4_Stub | 0x08100000–0x0811FFFF | 128 KiB | 2 / S0 |
| CM4_App_A | 0x08120000–0x0817FFFF | 384 KiB | 2 / S1–S3 |
| 保留 | 0x08180000–0x0819FFFF | 128 KiB | 2 / S4 |
| CM4_App_B | 0x081A0000–0x081FFFFF | 384 KiB | 2 / S5–S7 |

首次部署至少需要两个固定入口与同版本的两个 A 镜像。写入期间保持两核复位，逐段核对清单中的地址、扇区和文件摘要，完成后整机复位。后续升级只允许处理非运行槽的两个 App。每个 Bank 的扇区号从 0 重新计算，禁止整片擦除或覆盖 S0、S4。当前提供地址检查与切槽 API，下载、实际 Flash 擦写和写保护属于后续 OTA 工作。

App 向量表后偏移 0x400 放 32 字节镜像头。按小端 uint32_t 依次为魔数、核号、槽、链接基址、有效字节数、发布号、格式版本、CRC32。校验覆盖整个有效镜像，计算时将 CRC 字段置零。发布时须为新版本分配唯一非零发布号，同一对使用相同值。CRC 检测损坏，不提供签名认证或防降级。更换已确认版本须走试启动流程，直接覆盖原槽会导致发布号不符。

## RAM

| 使用者 | 地址范围 | 约束 |
| --- | --- | --- |
| CM7 Bootloader、CM7 App A/B | 0x20000000–0x2001FFFF | 各镜像分时用 DTCM，MSP 0x20020000 |
| CM4 Stub、CM4 App A/B | 0x30000000–0x3001FFFF | 各镜像分时用 SRAM1，MSP 0x30020000 |
| CM7 App | 0x24000000–0x2407FFFF | AXI SRAM，SD DMA 缓冲从首地址开始 |
| 扩展预留 | 0x30020000–0x3003FFFF、0x30040000–0x30047FFF | SRAM2、SRAM3，未分配 |
| OpenAMP vdev 资源描述 | 0x38000000–0x38000FFF | CM7 初始化 |
| Vring 0 / 1 | 0x38001000–0x38001FFF、0x38002000–0x38002FFF | 每环 16 项，32 字节对齐 |
| RPMsg 池 | 0x38003000–0x3800EFFF | 48 KiB |
| 启动交接 | 0x3800F000–0x3800F0FF | 256 B，六个链接脚本均 NOLOAD |
| 通用共享 | 0x3800F100–0x3800FFFF | 3840 B，仿真专用控制字占前 8 B |

私有 RAM 中 .data、.bss 之后至少留 4 KiB 栈空间，OpenAMP 的 newlib 分配限制在各自 8 KiB 静态内存内。外部 SDRAM 继续用于 LCD，启动不依赖外部 RAM。D3 不进入 C 运行库的清零或复制段。CM7 只清理 OpenAMP 的 60 KiB，交接区由专用握手更新。D-cache 保持关闭，今后启用前须把共享区设为非缓存或补齐一致性管理。原 Atlas 外设演示的尾部共享记录不参与本构建。

## 复位、试启动与回退

1. CM4 Stub 清除旧命令并循环报告 READY。CM7 清除旧应答和握手状态，独立完成供电、系统时钟和 I²C4 初始化。App 沿用系统时钟，不重复执行双核直启的 HSEM 序列。
2. CM7 读取启动日志，校验目标双镜像的核号、槽、发布号、地址、长度、MSP、Thumb 复位入口和 CRC。待试槽无效或次数耗尽时清除请求，回到已确认槽。无法信任已确认槽或启动记录时停留在引导入口，不盲跳另一槽。
3. CM7 在放行前持久化扣次。它发布 CHECK 和选槽信息，CM4 独立校验自己的镜像后应答 ACCEPT。CM7 关闭 I²C4 后发布 GO。两核关闭中断、清理 SysTick 和 NVIC，设置 VTOR、MSP 后跳转各自 Reset_Handler。App 再核对自身镜像及交接信息。
4. 两核外设初始化后，CM7 检查 EEPROM 读操作，CM4 检查 RS485 初始化和 ADC 采样。可选外设缺席不会单独阻止确认。CM7 为 OpenAMP Master，CM4 为 Remote，端点为 100 / 101，轮询 RPMsg。CM4 核对发送端、槽、发布号、日志序号与试启动标记并回送，CM7 校验回复后才确认。此阶段使用启动握手，未接入 FreeRTOS 业务任务。
5. 由 CM7 升级服务在写完非活动双镜像后调用 [app_request_trial](../firmware/application/slots/health.h)，例如 A 正常运行时调用 `app_request_trial(SLOT_B, BOOT_TRIES)`。成功后由调用方安排整机复位。最多三次，默认三次。硬件版 CM7 试启动健康检查失败会请求系统复位，通信等待上限 10 秒。若在进入健康检查前死锁，需外部复位或后续看门狗触发。只支持整机复位，未实现单核热重启。

## EEPROM

共用 [BL24C16F BSP](../firmware/shared/bsp/eeprom) 和 [启动格式](../firmware/shared/boot/boot.h)。两个副本位于 0x000–0x03F 和 0x040–0x07F，0x080–0x7FF 留给后续配置。CM7 为唯一写者。每份记录按小端 32 位字段排列。

| 偏移 | 字段 |
| --- | --- |
| 0x00–0x0B | 魔数、格式版本、序号 |
| 0x0C–0x17 | 已确认槽、待试槽、剩余次数，槽值 0 / 1 / 2 表示 A / B / 无 |
| 0x18–0x2B | 已确认发布号、待试发布号、三个保留字 |
| 0x2C–0x2F | 前 44 字节的 CRC32 |
| 0x30–0x3F | 独立提交页，首字为提交标志，余下忽略 |

更新时先使另一份提交标志失效，按 16 字节写入三页数据，再写提交字并回读。两份都有效时按连续序号选新，支持 32 位环绕。正常稳定启动不写日志。首次 128 字节全 FF 或全 00 时只允许从验证通过的 A 初始化。全 00 兼容 Atlas 初值，因此整段被清零也视为出厂状态。若首次建档中途断电且无有效副本，或双记录均损坏而非空白，则停止等待维护。已有有效副本时，写入中断仍可用上一次完整记录。
