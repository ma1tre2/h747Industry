# 双核启动链复现

构建前先看[地址表与 EEPROM 格式](../../docs/boot.md)。从仓库根目录执行。若已有与当前 Industry.ioc 一致的生成目录，第一条命令可追加 `--generated firmware/build/industry/generated`。

~~~powershell
python firmware/slots.py --sim
python simulation/boot/test.py
python simulation/boot/run.py
python simulation/boot/run.py --bundles
~~~

主机测试用 GCC。双核测试用 Renode 1.17.1，路径沿用 `RENODE_EXE` 和 `CHIPVERSE_DIR`，读取本机 ChipVerse H747 的 AtlasStorage、AtlasFieldSensor，使用项目内的双核平台和 I²C4 EEPROM 模型。测试结果与串口输出仅留在被忽略的 `firmware/build`。

## ChipVerse 图形工作台

1. 按 [Atlas 工程说明](../atlas) 准备板卡插件。首次执行 `python simulation/boot/canvas.py`，用独立 ID 生成 **h747Industry-Boot**。脚本采用独占创建模式，已有副本时无需再执行。
2. 打开 `firmware/build/h747Industry-Boot/project.json`。选择分核固件，依次加载 `firmware/build/slots-sim/CM7_Atlas.elf` 和 `CM4_Atlas.elf`。每个文件含三个独立装载段，入口为相应固定引导入口。两份仅供仿真。
3. 点击运行，再点复位。在 ChipVerse 2.0.20 中两次都观察到 USART1 输出 `BOOT A CM7+CM4 RPMsg OK`。界面复位不作为 EEPROM 跨复位持久化证据。此工程只检查启动，屏幕色条与传感器演示仍在原 Atlas 工程。

## 自动验证结果

六份 BIN 和两份分核 ELF 分别完成下列九次启动。每轮核对两个 VTOR、交接应答、选槽、序号和 RPMsg 状态，最后核对串口。最后一次停留在引导区，只检查命令、错误码与 VTOR。

| 启动 | 场景 | 观察 |
| --- | --- | --- |
| 1 | 空白 EEPROM | 确认 A，申请 B |
| 2 | 试启动 B | 两核进入 B，成功握手并确认 |
| 3 | 再次复位 | 稳定运行 B，申请 A |
| 4–6 | 每次让 CM4 进入 A 后静默 | CM7 报告超时，三次均未确认 |
| 7 | 配额用尽 | 回到 B，再次申请 A |
| 8 | 损坏 CM4 A 的 CRC | 直接回到 B |
| 9 | 再损坏 CM7 B 的复位入口 | 保持 0x08000000 和 0x08100000 |

主机测试复用真实 EEPROM BSP 的分页逻辑，在申请、扣次、确认、回退的每次 56 字节更新中逐字节切断写入，共 224 个断点。还覆盖新旧序号、版本不配对、申请后替换镜像、单副本和双副本损坏、I/O 错误及序号环绕。

仿真沿用镜像检查、跳转、I²C4、EEPROM 和 OpenAMP 代码，使用模型时钟和简化的应用健康入口。测试控制字只在仿真版有效。为观察超时状态，等待缩短为 100 ms，整机复位由测试脚本发出。硬件版等待 10 秒。未实测供电、时钟切换、选项字节、Flash 擦写、真实断电或看门狗复位。
