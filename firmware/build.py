"""Build the ChipVerse CM7 target with the locally installed STM32CubeH7 SDK."""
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
TARGET = "build/h747_cm7"


def run(tool, *args):
    exe = "arm-none-eabi-" + tool
    if not shutil.which(exe):
        raise SystemExit(f"Missing {exe} in PATH")
    subprocess.run([exe, *args], cwd=ROOT, check=True)


def build():
    sources = [
        DEVICE / "Source/Templates/gcc/startup_stm32h747xx.s",
        "CM7/main.c", "CM7/board.c",
        RTOS / "tasks.c", RTOS / "queue.c", RTOS / "list.c",
        PORT / "port.c", RTOS / "portable/MemMang/heap_4.c",
    ]
    for src in sources:
        if not (ROOT / src).is_file():
            raise SystemExit(f"Missing {src}. Check STM32CUBE_H7 or source files.")
    includes = ["CM7", CMSIS / "Include", DEVICE / "Include", RTOS / "include", PORT]
    (ROOT / "build").mkdir(exist_ok=True)
    run("gcc", "-mcpu=cortex-m7", "-mthumb", "-mfpu=fpv5-d16", "-mfloat-abi=hard",
        "-DSTM32H747xx", "-DCORE_CM7", "-std=gnu11", "-Og", "-g3",
        "-Wall", "-Wextra", "-ffunction-sections", "-fdata-sections",
        *["-I" + str(p) for p in includes], *sources,
        "-T", "CM7/chipverse.ld", "-nostartfiles", "--specs=nano.specs",
        "--specs=nosys.specs", "-Wl,--gc-sections,-Map=" + TARGET + ".map",
        "-o", TARGET + ".elf")
    run("objcopy", "-O", "binary", TARGET + ".elf", TARGET + ".bin")
    run("size", TARGET + ".elf")


if __name__ == "__main__":
    build()
