# h747Industry 工控复现

第一步在 ChipVerse 的 STM32H747I-DISCO 上验证 CM7 启动、FreeRTOS 调度、PI12 和 USART1。工程配置为 `h747-cm7`，暂不启动 CM4。固件面向仿真，未配置实板供电和 PLL，不用于直接烧写设备。

## 从仓库根目录编译

本机使用 Python 3.9、Arm GNU Toolchain 13.3.1 和 STM32CubeH7 V1.13.0（内含 FreeRTOS V10.6.2）。构建脚本直接引用本机 SDK，不修改 SDK。默认路径为 %USERPROFILE%\STM32Cube\Repository\STM32Cube_FW_H7_V1.13.0，其他安装位置可通过环境变量 STM32CUBE_H7 指向 SDK 根目录。

~~~powershell
python firmware/build.py
python firmware/check.py
~~~

构建结果位于 firmware/build。ELF 用来加载和调试，BIN 是裸镜像，MAP 可查符号地址及内存占用。检查脚本核对初始栈、复位向量、HardFault、SVC、PendSV、SysTick。

## 在 ChipVerse 2.0.20 验证

1. 已有工程可直接打开 F:\chipverse\h747Industry。新电脑上先将 [仿真工程模板](simulation/h747Industry) 复制到仓库外的工作目录，用 ChipVerse 打开副本。模板只保存板卡和连线等设计信息。下载 [Renode 1.17.1 官方便携包](https://github.com/renode/renode/releases/tag/v1.17.1) 并解压，在 Renode 环境选择“仅设置工程 h747Industry”，指向 renode.exe。本机路径为 .tools\renode\renode_1.17.1-portable\renode.exe。
2. 点击“加载固件”，选择 firmware\build\h747_cm7.elf。ChipVerse 保存固件副本，改动后应重新编译并重新加载。可检查当前加载的版本是否匹配。

   ~~~powershell
   python firmware/check.py --project 'F:\chipverse\h747Industry'
   ~~~

3. 点击“运行”，查看串口和板载 LED1。下面是验收预期，时间按仿真时钟计算。

   ~~~text
   [BOOT] h747Industry CM7 FreeRTOS V10.6.2
   [CM7] tick=1000 beat=3 RUN
   [CM7] tick=2000 beat=5 RUN
   [CM7] tick=3000 beat=7 RUN
   ~~~

   心跳任务从启动时开始，每 500 ms 翻转一次 PI12，并覆盖队列中上一次的计数。监控任务每 1000 ms 读取队列，连续打印时正常增量为 2。看到 STALLED 表示这次没有新心跳，FAULT 表示固件进入异常处理。若只有 BOOT，可先检查调度器和 SysTick。串口监控依赖调度器，本步尚无独立硬件看门狗。

## 更新 GitHub 仓库

在仓库根目录操作。若改了板卡或接线，先在 ChipVerse 保存，再执行以下命令导出配置。只修改固件时跳过这一步。

~~~powershell
python simulation/export.py 'F:\chipverse\h747Industry'
~~~

编译和验证通过后，检查改动，确认不含 WiFi 密码、令牌或私钥，再提交和推送。提交说明按实际改动填写。

~~~powershell
git status --short
git add -- firmware simulation README.md .gitignore
git diff --cached
git commit -m "更新 CM7 心跳监控"
git push
~~~

## 代码入口

| 文件 | 用途 |
| --- | --- |
| [main.c](firmware/CM7/main.c) | 创建任务、传递心跳、监测停滞 |
| [board.c](firmware/CM7/board.c) | CM7 向量表、FPU、PI12、USART1 TX（PA9，115200 8N1） |
| [FreeRTOSConfig.h](firmware/CM7/FreeRTOSConfig.h) | 1 kHz 系统节拍、16 KiB 堆、中断和异常钩子 |
| [chipverse.ld](firmware/CM7/chipverse.ld) | 从 0x08000000 独立启动，Flash 限于 Bank 1，DTCM 放置数据及栈 |

仿真时钟参数取自 Renode 随附的 stm32h747.repl 与 stm32h7.repl。当前不占用 Bank 2，尚未划分 Bootloader 和 OTA 镜像区。后续先确认 ChipVerse 的双核加载方式，再确定 CM4 镜像、共享内存及同步机制，之后分步接入采集、显示、Modbus、SD、WiFi、升级与看门狗。
