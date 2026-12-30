"""Run the CM7 BSP against local ChipVerse peripherals and a disposable SD image."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILD = ROOT / "firmware/build/industry/bench"
ELF = BUILD / "atlas_test.elf"
RENODE = Path(os.getenv("RENODE_EXE",ROOT/".tools/renode/renode_1.17.1-portable/renode.exe"))
PROFILE = Path(os.getenv("CHIPVERSE_DIR",r"F:\chipverse\app-2.0.20"))/"resources/profiles/h747"
MODELS = ["atlas/AtlasW5500.cs","atlas/AtlasStorage.cs","atlas/AtlasGT911.cs",
          "phase4/i2c-lines/ChipVerseI2cWire.cs","fmc/ChipVerseH7Fmc.cs"]


def run():
    nm = subprocess.check_output(["arm-none-eabi-nm",ELF],text=True)
    base = int(re.search(r"^([0-9a-f]+) B results$",nm,re.M)[1],16)
    commands = [*[f"include @{(PROFILE/m).as_posix()}" for m in MODELS],
                'mach create "industry"',
                f"machine LoadPlatformDescription @{(HERE/'bench.repl').as_posix()}",
                f"sysbus LoadELF @{ELF.as_posix()}", "cpu VectorTableOffset 0x08000000",
                # Fixed-power test fixture: PWR CSR1 ACTVOSRDY.
                "sysbus WriteDoubleWord 0x58024804 0x2000",
                "spi1.wiz EnableDiagnostics 0xc000020a",
                'emulation RunFor "1.0"', "touch MoveTo 731 419", "touch Press",
                'emulation RunFor "0.2"', "touch Release", 'emulation RunFor "0.2"',
                *[f"sysbus ReadDoubleWord {base+i*4:#x}" for i in range(20)],
                "spi1.wiz DiagnosticStatus", "sd Reads", "sd Writes", "sd Rejected",
                "fmc RejectedCommands", "fmc RejectedRefresh", "fmc TimingFaults",
                "bank Denied", "touch Acknowledgements",
                "sysbus ReadDoubleWord 0xd0000000", "sysbus ReadDoubleWord 0xd00003e8",
                "sysbus ReadDoubleWord 0xd00bb7fc", "quit"]
    script = BUILD/"bench.resc"
    script.write_text("\n".join(commands)+"\n",encoding="utf-8")
    with tempfile.TemporaryDirectory(dir=BUILD) as store:
        image = Path(store)/"atlas-sd.img"
        with image.open("xb") as f:
            f.truncate(8*1024*1024)
            f.seek(7*512)
            f.write(b"H747-SCRATCH")
        p = subprocess.run([RENODE,"--disable-gui","--plain","--console","-e",
                            "include @"+script.as_posix()],input=b"quit\n",capture_output=True,
                           cwd=BUILD,env=dict(os.environ,CHIPVERSE_ATLAS_STORE_DIR=store),timeout=150)
    log = (p.stdout+p.stderr).decode("utf-8","replace")
    (BUILD/"bench.log").write_text(log,encoding="utf-8")
    words = [int(s.strip(),16) for s in log.splitlines() if re.fullmatch("0x[0-9a-fA-F]+",s.strip())]
    print("stage / Ethernet / EEPROM / SD / SDRAM / touch / LCD / point",words[:20])
    print("device counters / RGB565 pairs",words[20:])
    expected = [7]+[0]*16+[731,419,0]+[4,2,1,0,0,0,0,0,2,0xffffffff,0xf800f800,0]
    if p.returncode or words!=expected:
        raise SystemExit("Inspect firmware/build/industry/bench/bench.log")
    print("PASS CM7 Atlas peripheral bench")


if __name__ == "__main__":
    run()
