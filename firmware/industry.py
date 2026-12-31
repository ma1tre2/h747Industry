"""Generate, compile and validate the two peripheral bring-up images."""
from pathlib import Path
import argparse
import os
import re
import shutil
import subprocess
import tempfile
from build import ROOT, SDK, DEVICE, CMSIS
from check_industry import generated as check_generated, linked as check_linked

BUILD = ROOT / "build/industry"
IOC = ROOT / "application/cubemx/Industry/Industry.ioc"
HAL = SDK / "Drivers/STM32H7xx_HAL_Driver"
TEMPLATES = DEVICE / "Source/Templates"
BSP = ROOT / "shared/bsp"
PROTOCOL = ROOT.parent / "shared/protocol"


def generate(mx):
    mx = mx.resolve()
    with tempfile.TemporaryDirectory(prefix="industry_") as t:
        folder = Path(t) / "Industry"
        folder.mkdir()
        shutil.copy(IOC, folder / IOC.name)
        script = folder.parent / "generate.txt"
        script.write_text(f"config load {folder / IOC.name}\ngenerate code {folder}\nexit\n",
                          encoding="utf-8")
        log = BUILD / "cubemx.log"
        with log.open("wb") as out:
            subprocess.run([mx/"jre/bin/java.exe", "-jar", mx/"STM32CubeMX.exe", "-q", script],
                           cwd=mx, stdout=out, stderr=subprocess.STDOUT, timeout=240, check=True)
        if not (folder/"CM7/Src/ltdc.c").exists() or not (folder/"CM4/Src/adc.c").exists():
            raise SystemExit(f"CubeMX did not generate both cores. See {log}")
        for cpu in ("CM4", "CM7"):
            for sub in ("Src","Inc"):
                # Keep only the files produced this time. No SDK is vendored.
                shutil.copytree(folder/cpu/sub, BUILD/"generated"/cpu/sub, dirs_exist_ok=True)
        shutil.copy(IOC, BUILD/"generated"/IOC.name)
    return BUILD/"generated"


def replace_once(s, old, new):
    if s.count(old) != 1:
        raise ValueError(f"Review generated code around {old}")
    return s.replace(old,new)


def compile_core(src, core, bench=False, chipverse=False, slots=None):
    m7 = core == "CM7"
    out = slots.out/core if slots else BUILD/("chipverse" if chipverse else "")/(("bench" if m7 else "acquisition") if bench else core)
    out.mkdir(parents=True, exist_ok=True)
    generated = src/core/"Src"
    main = (generated/"main.c").read_text(encoding="utf-8")
    # Only modify build copies. SD must not block other diagnostics on an absent card.
    if m7:
        main = replace_once(main, "  MX_LTDC_Init();", "  /* Defer scanout until SDRAM is tested. */")
        sd = (generated/"sdmmc.c").read_text(encoding="utf-8")
        sd = replace_once(sd, "if (HAL_SD_Init(&hsd2) != HAL_OK)\n  {\n    Error_Handler();",
                          "if (HAL_SD_Init(&hsd2) != HAL_OK)\n  {\n    return;")
        (out/"sdmmc.c").write_text(sd,encoding="utf-8")
    else:
        main = replace_once(main, "  HAL_Init();", "  SystemCoreClockUpdate();\n  HAL_Init();")
    if chipverse:
        main = replace_once(main, "#define DUAL_CORE_BOOT_SYNC_SEQUENCE",
                            "/* ChipVerse starts both cores and supplies the clocks. */")
        if m7:
            main = replace_once(main, "  SystemClock_Config();",
                                "  extern void atlas_uart_init(void);\n  atlas_uart_init();")
            main = replace_once(main, "  MX_USART1_UART_Init();", "")
        else:
            main = replace_once(main, "  SystemCoreClockUpdate();", "")
        main = replace_once(main, "  HAL_Init();",
                            f"  SystemCoreClock = {400000000 if m7 else 64000000}U;\n  HAL_Init();")
    main = replace_once(main, "/* USER CODE BEGIN 2 */",
                        "/* USER CODE BEGIN 2 */\n  extern void industry_run(void);\n  industry_run();")
    if "void SysTick_Handler(" not in (generated/"stm32h7xx_it.c").read_text():
        main += "\nvoid SysTick_Handler(void) { HAL_IncTick(); }\n"
    main += "\nvoid _init(void) {}\n"  # -nostartfiles and newlib __libc_init_array
    (out/"main.c").write_text(main,encoding="utf-8")

    modules = ["w5500","eeprom","sdnand","sdram","lcd","touch"] if m7 else ["rs485","climate","water"]
    peripherals = ["fmc","i2c","ltdc","spi"] if m7 else ["adc"]
    sources = [out/"main.c", ROOT/f"application/{core}/app/industry.c",
               ROOT/f"shared/hal/industry_{core.lower()}.c"]
    sources += [generated/(n+".c") for n in ["gpio","usart","stm32h7xx_it","stm32h7xx_hal_msp",*peripherals]]
    if bench:
        sources[:2] = [ROOT.parent/"simulation/drivers"/("bench.c" if m7 else "acquisition.c")]
    if chipverse:
        sources += [ROOT.parent/"simulation/atlas"/(n+".c") for n in ("startup","report")]
    if bench and m7:
        fmc = (generated/"fmc.c").read_text(encoding="utf-8")
        fmc = replace_once(fmc,"FMC_SDRAM_CAS_LATENCY_2","FMC_SDRAM_CAS_LATENCY_3")
        (out/"fmc.c").write_text(fmc,encoding="utf-8")
        sources[sources.index(generated/"fmc.c")] = out/"fmc.c"
    sources += [BSP/n/f"bsp_{n}.c" for n in modules]
    if m7:
        sources += [out/"sdmmc.c", ROOT/"shared/hal/touch_gpio.c"]
    else:
        sources += [PROTOCOL/"modbus_rtu.c"]
    drivers = "cortex dma dma_ex flash flash_ex gpio hsem pwr pwr_ex rcc rcc_ex uart uart_ex".split()
    drivers += ("i2c i2c_ex ltdc ltdc_ex mdma sd sd_ex sdram spi spi_ex" if m7 else "adc adc_ex").split()
    sources += [HAL/"Src/stm32h7xx_hal.c", *[HAL/f"Src/stm32h7xx_hal_{n}.c" for n in drivers]]
    if m7:
        sources += [HAL/f"Src/stm32h7xx_ll_{n}.c" for n in ("fmc","sdmmc")]
    sources.append(TEMPLATES/"system_stm32h7xx_dualcore_boot_cm4_cm7.c")
    asm = (TEMPLATES/"gcc/startup_stm32h747xx.s").read_text(encoding="utf-8")
    if chipverse:
        asm = replace_once(asm, "bl  ExitRun0Mode", "nop")
        asm = replace_once(asm, "bl  SystemInit", "bl  atlas_system_init")
    if not m7:
        asm = replace_once(asm, ".cpu cortex-m7", ".cpu cortex-m4")
    (out/"startup.s").write_text(asm,encoding="utf-8")
    sources.append(out/"startup.s")

    layout = (ROOT/"linker/sections.ld").read_text()
    if m7:
        layout = replace_once(layout, "MEMORY {", "MEMORY {\n  AXI (rw) : ORIGIN = 0x24000000, LENGTH = 512K")
        layout = replace_once(layout, "SECTIONS {", "SECTIONS {\n  .sd_dma (NOLOAD) : { *(.sd_dma) } > AXI")
    (out/"link.ld").write_text(layout,encoding="utf-8")
    inc = [src/core/"Inc",BSP,ROOT/"shared/hal",PROTOCOL,HAL/"Inc",HAL/"Inc/Legacy",
           CMSIS/"Include",DEVICE/"Include",*[BSP/n for n in modules]]
    start = 0x08000000 if m7 else 0x08100000
    ram = 0x20000000 if m7 else 0x30000000
    name = "atlas_test" if bench else ("atlas_" if chipverse else "industry_")+core.lower()
    # Retain public driver entry points even when the read-only demo does not call them.
    keep = ["BSP_EEPROM_Write","BSP_SD_Write","BSP_W5500_Connect","BSP_W5500_Send",
            "BSP_W5500_Receive"] if m7 else []
    if slots:
        return slots.build(core, out, sources, inc, asm, main, keep)
    args = ["-mcpu=cortex-"+core[1:].lower(),"-mthumb","-mfloat-abi=hard",
            "-mfpu="+("fpv5-d16" if m7 else "fpv4-sp-d16"),"-DUSE_HAL_DRIVER","-DSTM32H747xx",
            "-DCORE_"+core,"-DUSE_PWR_DIRECT_SMPS_SUPPLY","-DUSER_VECT_TAB_ADDRESS",
            "-std=gnu11","-Og","-g","-Wall","-Wextra","-ffunction-sections","-fdata-sections",
            *["-I"+str(i) for i in inc], *map(str,sources),
            f"-Wl,--defsym=flash_base={start},--defsym=flash_size=1048576",
            f"-Wl,--defsym=ram_base={ram},--defsym=ram_size=131072",
            *["-Wl,-u,"+s for s in keep],"-Tlink.ld","-nostartfiles","--specs=nano.specs",
            "--specs=nosys.specs","-Wl,--gc-sections,-Map="+name+".map","-o",name+".elf"]
    if bench:
        args += ["-DATLAS_BENCH", "-Wl,--wrap=HAL_RCCEx_PeriphCLKConfig",
                 "-Wl,--wrap=HAL_RCCEx_GetPeriphCLKFreq"]
    if chipverse:
        args.append("-I"+str(ROOT.parent/"simulation/atlas"))
        args += ["-DCHIPVERSE_ATLAS", "-Wl,--wrap=HAL_RCCEx_PeriphCLKConfig",
                 "-Wl,--wrap=HAL_RCCEx_GetPeriphCLKFreq", "-Wl,--wrap=HAL_RCC_GetPCLK2Freq"]
    (out/"args.txt").write_text("\n".join('"'+s.replace("\\","/")+'"' for s in args),encoding="utf-8")
    subprocess.run(["arm-none-eabi-gcc","@args.txt"],cwd=out,check=True)
    elf = out/(name+".elf")
    subprocess.run(["arm-none-eabi-objcopy","-O","binary",elf,out/(name+".bin")],check=True)
    subprocess.run(["arm-none-eabi-size",elf],check=True)
    symbols = subprocess.check_output(["arm-none-eabi-nm",elf],text=True)
    checks = ["SysTick_Handler","main" if bench else "industry_run"] + (["SDMMC2_IRQHandler","BSP_SDRAM_Check",
              "BSP_LCD_Bars","BSP_Touch_Read",*keep] if m7 else ["BSP_Climate_Read","BSP_Water_Read"])
    for symbol in checks:
        if not re.search(r" T "+symbol+r"$",symbols,re.M):
            raise SystemExit("Missing handler or driver: "+symbol)
    if m7 and not re.search(r"^240[0-7][0-9a-f]{4} [bB] bounce$",symbols,re.M):
        raise SystemExit("Check SD DMA RAM placement")
    if chipverse:
        check_linked(out, core, name)
    print("PASS",core,"HAL and BSP",flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--generated",type=Path, help="existing unmodified Industry CubeMX output")
    cli.add_argument("--mx",type=Path,default=Path(os.getenv("CUBEMX_DIR","E:/STM32cubeMX")))
    cli.add_argument("--core",choices=["CM4","CM7"])
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--bench",action="store_true",help="build isolated peripheral tests for Renode only")
    mode.add_argument("--chipverse",action="store_true",help="build the Atlas H747 canvas firmware")
    a = cli.parse_args()
    BUILD.mkdir(exist_ok=True, parents=True)
    source = a.generated.resolve() if a.generated else generate(a.mx)
    if (source/IOC.name).read_text(encoding="utf-8") != IOC.read_text(encoding="utf-8"):
        raise SystemExit("Generated folder must match the tracked Industry.ioc")
    check_generated(source)
    for cpu in ([a.core] if a.core else ["CM4","CM7"]):
        compile_core(source,cpu,a.bench,a.chipverse)
