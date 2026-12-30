"""Build and run each module in isolation with a test port."""
from pathlib import Path
import subprocess
import sys
import os

ROOT = Path(__file__).resolve().parents[2]
BSP = ROOT / "firmware/shared/bsp"
BUILD = ROOT / "firmware/build/tests"
HERE = Path(__file__).resolve().parent
BUILD.mkdir(exist_ok=True, parents=True)
includes = [BSP, ROOT/"firmware/shared/hal", ROOT/"shared/protocol"]
includes += [p for p in BSP.iterdir() if p.is_dir()]
tests = sys.argv[1:] or sorted(p.stem[5:] for p in HERE.glob("test_*.c"))
for name in tests:
    src = [HERE/f"test_{name}.c", BSP/name/f"bsp_{name}.c"]
    if name == "climate":
        src.append(ROOT/"shared/protocol/modbus_rtu.c")
    exe = BUILD/(name + (".exe" if os.name == "nt" else ""))
    subprocess.run([os.environ.get("CC", "gcc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                    *["-I"+str(p) for p in includes], *src, "-o", exe], check=True)
    subprocess.run([exe], check=True, timeout=10)
    print("PASS", name, flush=True)
