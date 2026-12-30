"""Run the CM4 RS485 image with ChipVerse's installed AtlasFieldSensor."""
import argparse
from pathlib import Path
import os
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "firmware/build"
ELF = BUILD / "h747_rs485_test.elf"
RENODE = Path(os.environ.get("RENODE_EXE", ROOT / ".tools/renode/renode_1.17.1-portable/renode.exe"))
CHIPVERSE = Path(os.environ.get("CHIPVERSE_DIR", r"F:\chipverse\app-2.0.20"))
SENSOR = CHIPVERSE / "resources/profiles/h747/atlas/AtlasFieldSensor.cs"
PLATFORM = Path(__file__).with_name("max485.repl").resolve()
SWITCH = PLATFORM.with_name("LineSwitch.cs")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--dual", action="store_true", help="also boot the CM7 observer")
    dual = cli.parse_args().dual
    elf = BUILD / "max485_cm4.elf" if dual else ELF
    cm7 = BUILD / "max485_cm7.elf"
    platform = PLATFORM.with_name("dual.repl") if dual else PLATFORM
    uart = BUILD / "observer.txt"
    for p in (RENODE, elf, SENSOR, PLATFORM, SWITCH, platform, *([cm7] if dual else [])):
        if not p.is_file():
            raise SystemExit("Missing " + str(p))
    if dual:
        address = 0x38000000
        uart.write_bytes(b"")
    else:
        nm = subprocess.check_output(["arm-none-eabi-nm", elf], text=True)
        address = int(re.search(r"^([0-9a-f]+) B probe_result$", nm, re.M)[1], 16)
    reads = [address + 4 * i for i in range(8)] + [
        0x58021814, 0x58020014, 0x58021800, 0x58020000, 0x58021824,
        0x4001140c, 0x40011400, 0x580244e0, 0x580244f0]
    commands = [
        f'include @{SENSOR.as_posix()}', f'include @{SWITCH.as_posix()}', 'mach create "max485"',
        f'machine LoadPlatformDescription @{platform.as_posix()}',
        f'sysbus LoadELF @{elf.as_posix()}', 'cpu VectorTableOffset 0x08100000',
        *([f'sysbus LoadELF @{cm7.as_posix()}', 'cpu7 VectorTableOffset 0x08000000',
           f'usart1 CreateFileBackend @{uart.as_posix()}'] if dual else []),
        'link OpenOnBurst 2', 'emulation RunFor "0.5"',
        *[f"sysbus ReadDoubleWord {a:#x}" for a in reads],
        'sensor Received', 'sensor Replies', 'link Bursts', 'quit']
    script = BUILD / "rs485.resc"
    script.write_text("\n".join(commands) + "\n", encoding="utf-8")
    result = subprocess.run([RENODE, "--disable-gui", "--plain", "--console",
                             "-e", "include @" + script.as_posix()],
                            input=b"quit\n", capture_output=True, timeout=60, cwd=BUILD)
    log = (result.stdout + result.stderr).decode("utf-8", "replace")
    (BUILD / "rs485.log").write_text(log, encoding="utf-8")
    words = [int(s.strip(), 16) for s in log.splitlines()
             if re.fullmatch(r"0x[0-9a-fA-F]+", s.strip())]
    if result.returncode or len(words) != 20:
        raise SystemExit(f"Renode returned {result.returncode}, got {len(words)} words. "
                         "See firmware/build/rs485.log")
    if dual:
        output = uart.read_text(encoding="ascii")
        if f"[CM4] station 1 (3 requests): 1 23 1 middle_ms={words[4]} " not in output:
            raise SystemExit(f"Missing CM7 report: {output!r}")
        print(output.strip())
    if (words[:4] != [0x48500002, 1, 23, 1] or not 100 <= words[4] <= 130 or
            words[5:7] != [247, 532] or words[8:] != [
                0, 0, 0x20081000, 0x40080000 if dual else 0x40000000, 0x07000070,
                20833 if dual else 3333, 0xD, 0x141 if dual else 0x41,
                0x30 if dual else 0x20, 16, 2, 3]):
        raise SystemExit(f"Unexpected report, registers or sensor counters: {words}")
    print(f"PASS: CM4 USART6 9600 8N1, valid / timeout ({words[4]} ms) / valid, "
          "3 bursts, 16 bytes reached slave, 2 CRC-checked replies, DE=0 /RE=0")


if __name__ == "__main__":
    main()
