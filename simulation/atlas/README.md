# 在 ChipVerse 画布运行双核外设

本机实际运行的工程名称为 **h747Industry-Atlas**。从 ChipVerse 主界面的最近工程打开它，点击运行，在串口窗格查看外设状态。原 h747Industry 使用 DISCO 板卡，用于原有心跳测试。

## 复现工程

1. 在 ChipVerse 2.0.20 的插件市场安装 **ChipVerse Atlas H747 1.6.0** 和 **Iris 触摸屏 · FPC40 1.0.0**。Atlas 安装会检查 STM32H747XIH6 芯片插件 1.6.0 的依赖和授权。
2. 将工程模板目录复制到本地工作目录，在 ChipVerse 主界面打开对应的 project.json。模板已启用 SPI1 W5500、USART6 温湿度和 ADC 水浸。板载 SDMMC2、I²C4 EEPROM 和 SDRAM 由 Atlas 板卡提供。J3 与 Iris RGB40 通过直通排线连接，传输显示和触摸信号。 [工程模板](../h747Industry-Atlas)
3. 在仓库根目录运行以下命令。已有同一份 CubeMX 配置的生成文件时，可追加 `--generated firmware/build/industry/generated`。

   ~~~powershell
   python firmware/industry.py --chipverse
   ~~~

4. 在画布点「分核固件」，先选 `firmware/build/industry/chipverse/CM7/atlas_cm7.elf`，再选 `firmware/build/industry/chipverse/CM4/atlas_cm4.elf`，然后运行。选择 Atlas 板卡本体，在右侧属性调整 RS485 和水浸输入。拖动 Iris 彩条区域可产生触摸事件。

## 运行结果

| 项目 | 画布上的观察结果 |
| --- | --- |
| W5500、EEPROM、SDMMC2 | 串口输出 W5500 OK、EEPROM OK、SD OK。当前图形演示初始化 W5500 并读取链路状态，读 EEPROM 和 SD 测试块 |
| SDRAM、LTDC | SDRAM 自检和 LCD 初始化输出 OK。Iris 显示 800×480 RGB565 色条 |
| MAX485、温湿度 | RS485 从 24°C、53%RH 切到 31°C、62%RH，串口字段 `temp_x10`、`rh_x10` 从 240、530 变为 310、620，`climate_rc=0` |
| 水浸 | 干燥 10% 对应 330 mV、`wet=0`，浸水 60% 对应 1980 mV、`wet=1`，`adc_rc=0` |
| 触摸 | 滑动时读到 `[TOUCH] down x=558 y=345` 和 `[TOUCH] up` |

ChipVerse 启动两个内核并提供模型时钟，固件使用专用启动代码。CM4 通过 SRAM4 最后一条缓存行向 CM7 提供采集值，CM7 在数值变化时通过 USART1 输出。本构建用于 Atlas 画布。正式目标时钟、启动同步、实板布线和电气特性仍按目标配置验证。外设故障注入、TCP 收发、跨页写入和 SD IDMA 读写以独立测试为依据。 [独立测试](../drivers)
