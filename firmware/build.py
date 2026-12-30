"""Build project images and optional MAX485 diagnostics."""
import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent
SDK = Path(os.environ.get("STM32CUBE_H7", Path.home() / "STM32Cube/Repository/STM32Cube_FW_H7_V1.13.0")).resolve()
CMSIS = SDK / "Drivers/CMSIS"
DEVICE = CMSIS / "Device/ST/STM32H7xx"
RTOS = SDK / "Middlewares/Third_Party/FreeRTOS/Source"
PORT = RTOS / "portable/GCC/ARM_CM7/r0p1"


@dataclass(frozen=True)
class Image:
    name: str
    core: str
    source: str
    flash: int
    size: int
    ram: int
    rtos: bool = False

    @property
    def target(self):
        return "build/" + self.name


# sim is a mutually exclusive layout for the existing ChipVerse CM7 profile.
IMAGES = {
    "sim": Image("h747_cm7", "CM7", "application/CM7", 0x08000000, 1024*1024, 0x20000000, True),
    "boot": Image("h747_boot", "CM7", "bootloader", 0x08000000, 128*1024, 0x20000000),
    "cm7": Image("h747_app_cm7", "CM7", "application/CM7", 0x08020000, 896*1024, 0x20000000, True),
    "cm4": Image("h747_app_cm4", "CM4", "application/CM4", 0x08100000, 1024*1024, 0x10000000),
    "rs485": Image("h747_rs485_test", "CM4", "application/CM4", 0x08100000, 1024*1024, 0x10000000),
    "probe4": Image("max485_cm4", "CM4", "application/CM4", 0x08100000, 1024*1024, 0x30000000),
    "probe7": Image("max485_cm7", "CM7", "application/CM7", 0x08000000, 1024*1024, 0x20000000),
}
RAM_SIZE = 128 * 1024


def run(tool, *args):
    exe = "arm-none-eabi-" + tool
    if not shutil.which(exe):
        raise SystemExit(f"Missing {exe} in PATH")
    subprocess.run([exe, *args], cwd=ROOT, check=True)


def build(image):
    target = image.target
    startup = DEVICE / "Source/Templates/gcc/startup_stm32h747xx.s"
    sources = [startup, image.source + "/app/main.c", "shared/bsp/board.c",
               "shared/hal/platform.c"]
    includes = [image.source, "shared/bsp", "shared/hal", CMSIS / "Include", DEVICE / "Include"]
    if image.core == "CM4":
        includes.extend(["shared/bsp/rs485", "shared/bsp/climate", "../shared/protocol"])
        sources.extend(["shared/bsp/climate/bsp_climate.c", "../shared/protocol/modbus_rtu.c"])
        sources.extend(["shared/bsp/rs485/bsp_rs485.c", "shared/hal/rs485_port.c"])
        if image in (IMAGES["rs485"], IMAGES["probe4"]):
            sources[1] = "../simulation/rs485/probe.c"
    if image == IMAGES["probe7"]:
        sources[1] = "../simulation/rs485/observer.c"
    if image.rtos:
        includes.extend(["../shared/protocol", RTOS / "include", PORT])
        sources.extend(["../shared/protocol/heartbeat.c", RTOS / "tasks.c", RTOS / "queue.c",
                        RTOS / "list.c", PORT / "port.c", RTOS / "portable/MemMang/heap_4.c"])
    for src in sources:
        if not (ROOT / src).is_file():
            raise SystemExit(f"Missing {src}. Check STM32CUBE_H7 or source files.")
    (ROOT / "build").mkdir(exist_ok=True)
    if image.core == "CM4":
        # Cube's common H747 vector table has an explicit M7 assembler directive.
        asm = startup.read_text(encoding="utf-8")
        if ".cpu cortex-m7" not in asm:
            raise SystemExit("Review CM4 startup for the selected SDK")
        generated = Path("build/startup_cm4.s")
        (ROOT / generated).write_text(asm.replace(".cpu cortex-m7", ".cpu cortex-m4"), encoding="utf-8")
        sources[0] = generated
    flags = ("-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16") if image.core == "CM4" else (
        "-mcpu=cortex-m7", "-mfpu=fpv5-d16")
    if image == IMAGES["probe4"]:
        flags += ("-DCHIPVERSE_DUAL_TEST",)
    layout = dict(flash_base=image.flash, flash_size=image.size, ram_base=image.ram, ram_size=RAM_SIZE)
    run("gcc", *flags, "-mthumb", "-mfloat-abi=hard", "-DSTM32H747xx", "-DCORE_" + image.core,
        "-std=gnu11", "-Og", "-g3", "-Wall", "-Wextra", "-ffunction-sections", "-fdata-sections",
        *["-I" + str(p) for p in includes], *sources,
        *[f"-Wl,--defsym={key}={value}" for key, value in layout.items()],
        "-T", "linker/sections.ld", "-nostartfiles", "--specs=nano.specs", "--specs=nosys.specs",
        "-Wl,--gc-sections,-Map=" + target + ".map", "-o", target + ".elf")
    run("objcopy", "-O", "binary", target + ".elf", target + ".bin")
    run("size", target + ".elf")


def targets(parser):
    parser.add_argument("target", nargs="?", choices=[*IMAGES, "all"], default="sim")
    return parser.parse_args()


def selected(name):
    return IMAGES.values() if name == "all" else [IMAGES[name]]


if __name__ == "__main__":
    args = targets(argparse.ArgumentParser(description=__doc__))
    for item in selected(args.target):
        build(item)
