"""Reset both CPUs together, keeping Flash, D3 and the Atlas EEPROM across resets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
OUT=ROOT/"firmware/build/slots-sim"
RENODE=Path(os.getenv("RENODE_EXE",ROOT/".tools/renode/renode_1.17.1-portable/renode.exe"))
ATLAS=Path(os.getenv("CHIPVERSE_DIR",r"F:\chipverse\app-2.0.20"))/"resources/profiles/h747/atlas"


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--bundles",action="store_true",help="load the two combined Atlas ELF files")
    args=cli.parse_args()
    manifest=json.loads((OUT/"flash.json").read_text())
    if not manifest["simulation"] or len(manifest["images"])!=6:
        raise SystemExit("Build all six --sim images first")
    commands=[f"include @{(ATLAS/model).as_posix()}" for model in ("AtlasFieldSensor.cs","AtlasStorage.cs")]
    commands+=[f"include @{(HERE.parent/'rs485/LineSwitch.cs').as_posix()}",
               'mach create "slots"',f"machine LoadPlatformDescription @{(HERE/'dual.repl').as_posix()}"]
    for item in manifest["images"]:
        path=OUT/item["file"]
        if hashlib.sha256(path.read_bytes()).hexdigest()!=item["sha256"]:
            raise SystemExit(f"stale BIN {path}")
        if not args.bundles:
            commands.append(f"sysbus LoadBinary @{path.as_posix()} {item['address']}")
    if args.bundles:
        commands.extend(f"sysbus LoadELF @{(OUT/(core+'_Atlas.elf')).as_posix()}" for core in ("CM7","CM4"))
    uart=OUT/"boot-uart.txt"
    uart.write_bytes(b"")
    commands.append(f"usart1 CreateFileBackend @{uart.as_posix()}")
    cases=[]
    def boot(label,mode,slot,sequence,trial):
        if cases:
            commands.append("machine Reset")
        commands.extend(["cpu VectorTableOffset 0x08100000","cpu7 VectorTableOffset 0x08000000",
                         f"sysbus WriteDoubleWord 0x3800f100 {mode}",
                         "sysbus WriteDoubleWord 0x3800f104 0",'emulation RunFor "0.35"'])
        commands.extend(f"sysbus ReadDoubleWord {0x3800f000+4*i:#x}" for i in range(10))
        commands.extend(["sysbus ReadDoubleWord 0x3800f104","cpu7 VectorTableOffset","cpu VectorTableOffset"])
        offset=0xa0000 if slot else 0x20000
        healthy=mode!=3
        cases.append((label,[2,0x7475,slot,manifest["images"][1]["release"],sequence,trial,1,
                             2 if healthy else 0xe3,2 if healthy else 1,int(healthy),int(mode in (1,2)),
                             0x08000000+offset,0x08100000+offset]))

    boot("factory A, request B",2,0,1,0)
    boot("trial B, confirm",0,1,3,1)
    boot("stable B, request A",1,1,4,0)
    for attempt in range(3):
        boot(f"trial A, CM4 silent #{attempt+1}",3,0,6+attempt,1)
    boot("revert B, request A",1,1,9,0)
    commands.append("sysbus WriteDoubleWord 0x0812041c 0")
    boot("reject damaged CM4 A",0,1,11,0)
    commands.extend(["sysbus WriteDoubleWord 0x080a0004 0","machine Reset",
                     "cpu VectorTableOffset 0x08100000","cpu7 VectorTableOffset 0x08000000",
                     'emulation RunFor "0.35"',"sysbus ReadDoubleWord 0x3800f000",
                     "sysbus ReadDoubleWord 0x3800f01c","cpu7 VectorTableOffset","cpu VectorTableOffset"])
    cases.append(("both pairs invalid, hold",[0,0xe1,0x08000000,0x08100000]))
    commands.append("quit")
    script=OUT/"run.resc"
    script.write_text("\n".join(commands)+"\n",encoding="utf-8")
    result=subprocess.run([RENODE,"--disable-gui","--plain","--console","-e","include @"+script.as_posix()],
                          input=b"quit\n",capture_output=True,timeout=120,cwd=OUT)
    log=(result.stdout+result.stderr).decode("utf-8","replace")
    (OUT/"run.log").write_text(log,encoding="utf-8")
    values=[int(line,16) for line in log.splitlines() if re.fullmatch(r"0x[\da-fA-F]+",line.strip())]
    for label,expected in cases:
        actual,values=values[:len(expected)],values[len(expected):]
        if actual!=expected:
            raise SystemExit(f"FAIL {label}: {actual} expected {expected}. See {OUT}/run.log")
        print(f"PASS {label} VTOR={actual[-2]:#010x}/{actual[-1]:#010x}")
    if values or result.returncode:
        raise SystemExit("unexpected monitor output")
    messages=uart.read_text(encoding="ascii").splitlines()
    if messages!=["BOOT A CM7+CM4 RPMsg OK"]+["BOOT B CM7+CM4 RPMsg OK"]*2+[
            "BOOT timeout"]*3+["BOOT B CM7+CM4 RPMsg OK"]*2:
        raise SystemExit(f"unexpected UART output {messages}")
    print("PASS USART1 boot reports")


if __name__=="__main__":
    main()
