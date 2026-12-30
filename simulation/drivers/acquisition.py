"""CM4 HAL ADC1 CH4 and USART6 fixture, using installed ChipVerse models."""
from pathlib import Path
import re
import subprocess
from renode import PROFILE, HERE, RENODE, ROOT

BUILD = ROOT/"firmware/build/industry/acquisition"
ELF = BUILD/"atlas_test.elf"


def run():
    nm = subprocess.check_output(["arm-none-eabi-nm",ELF],text=True)
    base = int(re.search(r"^([0-9a-f]+) B samples$",nm,re.M)[1],16)
    models = [PROFILE/"atlas/AtlasFieldSensor.cs",HERE.parent/"rs485/LineSwitch.cs",
              PROFILE/"phase4/adc/VoltageStimulus.cs"]
    commands = [*[f"include @{m.as_posix()}" for m in models],
                'mach create "CM4"',
                f"machine LoadPlatformDescription @{(HERE/'acquisition.repl').as_posix()}",
                f"sysbus LoadELF @{ELF.as_posix()}", "cpu VectorTableOffset 0x08100000",
                "sysbus WriteDoubleWord 0x58024804 0x2000"]
    for percent in (10,50,30,10):
        commands += [f"adc.knob SetPercentage {percent}",'emulation RunFor "0.15"',
                     *[f"sysbus ReadDoubleWord {base+i*4:#x}" for i in range(7)]]
    commands += ["sensor Replies","sysbus ReadDoubleWord 0x4001140c","quit"]
    script = BUILD/"adc.resc"
    script.write_text("\n".join(commands)+"\n",encoding="utf-8")
    p = subprocess.run([RENODE,"--disable-gui","--plain","--console","-e",
                        "include @"+script.as_posix()],input=b"quit\n",capture_output=True,
                       cwd=BUILD,timeout=90)
    log = (p.stdout+p.stderr).decode("utf-8","replace")
    (BUILD/"adc.log").write_text(log,encoding="utf-8")
    words = [int(s.strip(),16) for s in log.splitlines() if re.fullmatch("0x[0-9a-fA-F]+",s.strip())]
    print("CM4 samples",words)
    if p.returncode or len(words)!=30 or words[-2:]!=[1,10417]:
        raise SystemExit("Inspect firmware/build/industry/acquisition/adc.log")
    for i,(mv,wet) in enumerate([(330,0),(1650,1),(990,1),(330,0)]):
        rc,raw,value,alarm,climate,t,rh = words[i*7:i*7+7]
        if (rc or abs(mv-value)>1 or abs(raw*3300/65535-mv)>1 or
                (alarm,climate,t,rh)!=(wet,0,247,532)):
            raise SystemExit(f"Unexpected sample {i}")
    print("PASS CM4 ADC hysteresis and RS485")


if __name__ == "__main__":
    run()
