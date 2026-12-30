"""Build and test with the Qt 5.15.2 MinGW kit. Set QT_BIN and MINGW_BIN to override."""
from pathlib import Path
import os
import subprocess

ROOT = Path(__file__).resolve().parent
qt = Path(os.environ.get("QT_BIN", r"E:\qt\5.15.2\mingw81_64\bin"))
mingw = Path(os.environ.get("MINGW_BIN", r"E:\qt\Tools\mingw810_64\bin"))


def main():
    out = ROOT / "build"
    out.mkdir(exist_ok=True)
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join([str(qt), str(mingw), env["PATH"]])

    def run(*args):
        subprocess.run(args, cwd=out, env=env, check=True)

    run(qt / "qmake.exe", "../h747Industry.pro", "CONFIG+=release", "CONFIG-=debug_and_release")
    run(mingw / "mingw32-make.exe", "-j2")
    run(out / "h747Industry.exe", "-platform", "offscreen", "--self-test")
    print("PASS: Qt and shared protocol self-test")


if __name__ == "__main__":
    main()
