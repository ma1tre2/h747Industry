"""Check startup vectors and optionally verify ChipVerse's imported firmware."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess

from build import ROOT, TARGET


def require(ok, message):
    if not ok:
        raise SystemExit("FAIL: " + message)


def check_vectors(elf, binary):
    output = subprocess.check_output(
        ["arm-none-eabi-nm", "-n", elf], text=True, cwd=ROOT
    )
    symbols = {}
    for line in output.splitlines():
        fields = line.split()
        if len(fields) == 3:
            addr, kind, name = fields
            symbols[name] = (int(addr, 16), kind)
    vectors = struct.unpack_from("<16I", binary.read_bytes())
    require(symbols["g_pfnVectors"][0] == 0x08000000, "Flash origin")
    require(vectors[0] == symbols["_estack"][0] == 0x20020000, "initial MSP")
    for index, name in [(1, "Reset_Handler"), (3, "HardFault_Handler"),
                        (11, "SVC_Handler"), (14, "PendSV_Handler"), (15, "SysTick_Handler")]:
        addr, kind = symbols[name]
        require(addr != symbols["Default_Handler"][0], name + " is a default handler")
        require(name == "Reset_Handler" or kind == "T", name + " must be a strong symbol")
        require(vectors[index] == (addr | 1), name + " Thumb entry")
    print("PASS: CM7 MSP, reset, HardFault, SVC, PendSV, SysTick")


def check_import(project, elf):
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
    parser.add_argument("--project", type=Path, help="ChipVerse project folder")
    args = parser.parse_args()
    image = ROOT / (TARGET + ".elf")
    check_vectors(image, ROOT / (TARGET + ".bin"))
    if args.project:
        check_import(args.project, image)
