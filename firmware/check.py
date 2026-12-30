"""Check memory boundaries, startup vectors and the optional CM7 simulator copy."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess

from build import ROOT, IMAGES, RAM_SIZE, targets, selected


def require(ok, message):
    if not ok:
        raise SystemExit("FAIL: " + message)


def check_vectors(image):
    elf = ROOT / (image.target + ".elf")
    binary = ROOT / (image.target + ".bin")
    output = subprocess.check_output(["arm-none-eabi-nm", "-n", elf], text=True, cwd=ROOT)
    symbols = {}
    for line in output.splitlines():
        fields = line.split()
        if len(fields) == 3:
            addr, kind, name = fields
            symbols[name] = (int(addr, 16), kind)
    data = binary.read_bytes()
    require(len(data) <= image.size, "Flash overflow")
    vectors = struct.unpack_from("<16I", data)
    require(symbols["g_pfnVectors"][0] == image.flash, "Flash origin")
    require(vectors[0] == symbols["_estack"][0] == image.ram + RAM_SIZE, "initial MSP")
    handlers = [(1, "Reset_Handler")]
    if image.core == "CM7":
        handlers.append((3, "HardFault_Handler"))
    if image.rtos:
        handlers.extend([(11, "SVC_Handler"), (14, "PendSV_Handler"), (15, "SysTick_Handler")])
    if image.core == "CM4" or image == IMAGES["probe7"]:
        handlers.append((15, "SysTick_Handler"))
    if image.core == "CM4":
        require("BSP_RS485_Init" in symbols, "CM4 RS485 missing")
    for index, name in handlers:
        addr, kind = symbols[name]
        require(image.flash <= addr < image.flash + len(data), name + " out of image")
        require(addr != symbols["Default_Handler"][0], name + " is a default handler")
        require(name == "Reset_Handler" or kind == "T", name + " must be a strong symbol")
        require(vectors[index] == (addr | 1), name + " Thumb entry")
    print(f"PASS: {image.name} Flash={image.flash:#010x} MSP={vectors[0]:#010x} bytes={len(data)}")


def check_import(project):
    elf = ROOT / (IMAGES["sim"].target + ".elf")
    cfg = json.loads((project / "project.json").read_text(encoding="utf-8-sig"))
    require(cfg["profileId"] == "h747-cm7", "profile mismatch")
    digest = hashlib.sha256(elf.read_bytes()).hexdigest()
    require(cfg.get("firmware", {}).get("digest") == digest, "reload the ELF in ChipVerse")
    imported = project / (digest + ".elf")
    require(imported.is_file() and imported.read_bytes() == elf.read_bytes(),
            "missing or changed ChipVerse copy")
    print("PASS: ChipVerse imported ELF matches build")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, help="ChipVerse project folder (sim only)")
    args = targets(parser)
    if args.project and args.target not in ("all", "sim"):
        parser.error("--project applies only to sim or all")
    end = 0x08000000
    for key in ("boot", "cm7", "cm4"):
        item = IMAGES[key]
        require(item.flash == end and item.size > 0, "layout gap or overlap: " + key)
        end += item.size
    require(end == 0x08200000, "invalid Flash end")
    for item in selected(args.target):
        check_vectors(item)
    if args.project:
        check_import(args.project)
