"""Build and run the portable boot journal tests with host GCC."""
from pathlib import Path
import subprocess

here=Path(__file__).resolve().parent
fw=here.parents[1]/"firmware"
out=fw/"build"
out.mkdir(exist_ok=True)
exe=out/"test-journal.exe"
subprocess.run(["gcc","-std=c11","-Wall","-Wextra","-Werror","-Ishared/boot","-Ishared/bsp",
                "-Ishared/bsp/eeprom","-Ishared/hal","shared/boot/boot.c","shared/boot/crc.c",
                "shared/bsp/eeprom/bsp_eeprom.c","../simulation/boot/journal.c",
                "-o","build/test-journal.exe"],cwd=fw,check=True)
subprocess.run([exe],check=True)
