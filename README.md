# h747Industry · STM32H747 工业控制系统

[构建思路](docs/design.md) · [更新记录](CHANGELOG.md) · [仿真工程模板](simulation/h747Industry) · [后台同步](docs/sync.md)

双核主应用已有 [Industry.ioc](firmware/application/cubemx/Industry/Industry.ioc) 和 [九项外设驱动](firmware/shared/bsp)。使用 Atlas H747 工程可在 ChipVerse 画布查看双核外设。独立 Renode 平台也可用于分项验证。 [ChipVerse 画布](simulation/atlas) · [独立测试](simulation/drivers)

| 工程 | 入口 | 当前能力 |
| --- | --- | --- |
| Bootloader | [CM7 选槽](firmware/bootloader/app/selector.c) · [CM4 Stub](firmware/bootloader/app/stub.c) | EEPROM 启动日志、双镜像校验、试启动与回退 |
| 双核主应用 | [槽入口](firmware/application/slots/main.c) · [CM7 外设](firmware/application/CM7/app/industry.c) · [CM4 外设](firmware/application/CM4/app/industry.c) | 四个 App 镜像，OpenAMP 启动握手。原心跳、外设和 MAX485 回归保留 |
| Qt 上位机 | [Qt Creator 工程](host/qt/h747Industry.pro) · [界面](host/qt/app/main.cpp) | 导入或粘贴串口文本，统计 RUN、STALLED 和格式错误 |

## 构建第 3 步双核启动链

运行 `python firmware/slots.py` 生成六个硬件目标及 `firmware/build/slots/flash.json`。运行 `python firmware/slots.py --sim --generated firmware/build/industry/generated` 生成仿真版及两份分核 ELF。[地址、擦除边界与切槽](docs/boot.md) · [ChipVerse 与自动测试](simulation/boot)

## 构建双核外设版本

在仓库根目录执行。使用 STM32CubeMX 6.17.0、STM32CubeH7 V1.13.0 和 Arm GNU Toolchain。通过 CUBEMX_DIR 指定 CubeMX 安装目录。

~~~powershell
python firmware/industry.py
python firmware/industry.py --generated firmware/build/industry/generated --bench
python firmware/check_industry.py
~~~

第一条从 .ioc 生成并构建两个目标镜像。第二条复用生成结果构建两个仿真专用镜像。请按[仿真说明](simulation/drivers)运行测试。外设版本由 CM7 从 Bank 1 起点启动，与 Bootloader 占用同一地址。当前为独立调试版本，尚未并入 FreeRTOS 任务或引导分区。

## 构建原心跳、引导、MAX485 回归与 Qt

使用 Python 3.9+、Arm GNU Toolchain 13.3.1、STM32CubeH7 V1.13.0（FreeRTOS V10.6.2）。构建脚本从用户目录下的 STM32Cube/Repository/STM32Cube_FW_H7_V1.13.0 读取 SDK。其他路径设置 STM32CUBE_H7。

~~~powershell
python firmware/build.py all
python firmware/check.py all
python host/qt/build.py
~~~

固件参数可单独选择 sim、boot、cm7、cm4，默认 sim。ELF、BIN 和 MAP 输出到 firmware/build。Qt 脚本使用 Windows Qt 5.15.2 MinGW 64 位套件，默认从 E:/qt 读取，允许用 QT_BIN 和 MINGW_BIN 指向对应 bin 目录。它构建后离屏执行协议自测。交互运行可在 Qt Creator 打开 .pro 文件，选择配套 MinGW 套件并运行。

另有三个 MAX485 诊断目标，分别为 rs485、probe4、probe7。执行 all 时一起构建。[测试说明](simulation/rs485)列出了各镜像的时钟和使用方式。

## 在 ChipVerse 2.0.20 验证 DISCO 心跳

1. 打开现有 h747Industry，或将 [板卡模板](simulation/h747Industry) 复制到仓库外打开。仅在当前工程设置 [Renode 1.17.1](https://github.com/renode/renode/releases/tag/v1.17.1)。
2. 加载 **firmware/build/h747_cm7.elf** 并运行。它从 0x08000000 独立启动。带 app 字样的 CM7 产物从 0x08020000 链接，尚需引导程序配合。两种布局不可叠加。
3. 观察 PI12 电平交替和 LD1 闪烁。心跳任务每 500 ms 覆盖长度为 1 的队列，监控任务每 1000 ms 报告一次，均按仿真时钟计。可以把下面的内容粘贴到 Qt 上位机检查解析。

~~~text
[BOOT] h747Industry CM7 FreeRTOS V10.6.2
[CM7] tick=1000 beat=3 RUN
[CM7] tick=2000 beat=5 RUN
[CM7] tick=3000 beat=7 RUN
~~~

STALLED 表示本次没有新心跳，FAULT 表示进入异常处理。当前监控依赖调度器，独立硬件看门狗尚未接入。仿真镜像沿用模型提供的时钟与供电设置，不能直接作为实板固件。

ChipVerse 保存固件副本。更改固件后重新加载，再运行以下第一条命令。仅在修改板卡和布线后运行第二条命令以导出模板。

~~~powershell
python firmware/check.py --project 'F:\chipverse\h747Industry'
python simulation/export.py 'F:\chipverse\h747Industry'
~~~
