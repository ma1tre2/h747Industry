"""Check CubeMX pin ownership, peripheral settings and linked H747 vectors."""
from pathlib import Path
import re
import struct
import subprocess

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build/industry"
IOC = ROOT / "application/cubemx/Industry/Industry.ioc"


def check(ok, what):
    if not ok:
        raise SystemExit("FAIL " + what)


def generated(folder):
    cfg = dict(line.split("=", 1) for line in IOC.read_text().splitlines() if "=" in line)
    pins = [cfg["Mcu.Pin"+str(i)] for i in range(int(cfg["Mcu.PinsNb"]))]
    physical = [p for p in pins if not p.startswith("VP_")]
    check(len(physical) == len({p.split()[0] for p in physical}) == 107, "pin count/duplicates")
    cores = {}
    for core in ("CM4","CM7"):
        base = folder/core
        text = "\n".join(p.read_text(encoding="utf-8") for p in (base/"Src").glob("*.c"))
        header = (base/"Inc/main.h").read_text(encoding="utf-8")
        cores[core] = text,header
    checked = 0
    for name in physical:
        pin = name.split()[0]
        key = name.replace(" ",r"\ ") + "."
        signal = cfg[key+"Signal"]
        if signal.startswith(("DEBUG_", "RCC_")):
            continue
        cpu = "CM4" if pin in ("PG14","PG9","PG6","PA15","PC4") else "CM7"
        check(cfg[key+"PinAttribute"]=="CortexM"+cpu[-1], pin+" owner")
        text,header = cores[cpu]
        if signal.startswith("GPIO_"):
            label = cfg[key+"GPIO_Label"]
            check(f"#define {label}_Pin GPIO_PIN_{pin[2:]}\n" in header and
                  f"#define {label}_GPIO_Port GPIO{pin[1]}\n" in header and
                  label+"_Pin" in text, pin+" label "+label)
        else:
            alias = cfg.get("SH."+signal+".0",signal).split(",")[0]
            check(re.search(r"\b"+pin+r"(?: \([^)]+\))?\s+--+>\s+"+alias+r"\b",text), pin+" "+alias)
        checked += 1
    check(checked==103,"peripheral and UART pin count")
    required = {
        "CM4": ["ADC_CHANNEL_4","ADC_SAMPLETIME_387CYCLES_5","ADC_RESOLUTION_16B",
                "ADC_SINGLE_ENDED","ADC_SOFTWARE_START","GPIO_AF7_USART6","BaudRate = 9600",
                "UART_PARITY_NONE","UART_STOPBITS_1","UART_WORDLENGTH_8B"],
        "CM7": ["GPIO_MODE_OUTPUT_OD","GPIO_AF5_SPI1","SPI_DATASIZE_8BIT","SPI_POLARITY_LOW",
                "SPI_PHASE_1EDGE","SPI_FIRSTBIT_MSB","SPI_BAUDRATEPRESCALER_4",
                "WIZ_CS_Pin, GPIO_PIN_SET","I2C_ADDRESSINGMODE_7BIT","0x90C23131",
                "SDMMC_BUS_WIDE_4B","HAL_SD_IRQHandler(&hsd2)","GPIO_AF11_SDIO2",
                "GPIO_AF9_SDIO2","FMC_SDRAM_BANK2","FMC_SDRAM_MEM_BUS_WIDTH_32",
                "FMC_SDRAM_CAS_LATENCY_2","FMC_SDRAM_COLUMN_BITS_NUM_9","FMC_SDRAM_ROW_BITS_NUM_12",
                "LTDC_PIXEL_FORMAT_RGB565","WindowX1 = 800","WindowY1 = 480","0xD0000000",
                "PLLM = 5;","PLLN = 160;","PLLQ = 16;","PLL3R = 9;","RCC_APB2_DIV2",
                "BaudRate = 115200"]
    }
    for cpu,items in required.items():
        for item in items:
            check(item in cores[cpu][0],cpu+" "+item)
    print("PASS 107 physical pins, core assignment, generated labels and peripheral settings")


def linked(folder, cpu, name):
    flash,ram = (0x08000000,0x20000000) if cpu=="CM7" else (0x08100000,0x30000000)
    nm = subprocess.check_output(["arm-none-eabi-nm",folder/(name+".elf")],text=True)
    syms = {s:int(a,16) for a,s in re.findall(r"^([0-9a-f]+) \w (\w+)$",nm,re.M)}
    data = (folder/(name+".bin")).read_bytes()
    check(syms["g_pfnVectors"]==flash and len(data)<=1048576, name+" flash")
    check(struct.unpack_from("<I",data)[0]==ram+0x20000,name+" stack")
    tests = {1:"Reset_Handler",3:"HardFault_Handler",15:"SysTick_Handler"}
    if cpu=="CM7":
        tests[16+124]="SDMMC2_IRQHandler"
        addr = syms["bounce"]
        check(0x24000000<=addr<=0x24080000-512 and not addr%32,name+" AXI IDMA buffer")
    for index,s in tests.items():
        check(struct.unpack_from("<I",data,index*4)[0]==syms[s]|1 and
              syms[s]!=syms["Default_Handler"],name+" "+s)
    print("PASS",name,cpu,"vectors and memory")


if __name__=="__main__":
    generated(BUILD/"generated")
    for cpu,fixture in (("CM4","acquisition"),("CM7","bench")):
        linked(BUILD/cpu,cpu,"industry_"+cpu.lower())
        linked(BUILD/fixture,cpu,"atlas_test")
