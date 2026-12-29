"""Save a portable ChipVerse board layout without the machine's firmware copy."""
import json
import sys
from pathlib import Path


def export(folder):
    data = json.loads((folder / "project.json").read_text(encoding="utf-8-sig"))
    if data.get("name") != "h747Industry" or data.get("profileId") != "h747-cm7":
        raise SystemExit("Expected the h747Industry CM7 project")
    data.pop("firmware", None)
    data["revision"] = 0
    dest = Path(__file__).resolve().parent / "h747Industry" / "project.json"
    if dest.resolve() == (folder / "project.json").resolve():
        raise SystemExit("Use a separate working copy of the simulation")
    dest.parent.mkdir(exist_ok=True)
    dest.write_bytes((json.dumps(data, ensure_ascii=False, indent=2) + "\n").encode("utf-8"))
    print(dest)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python simulation/export.py <ChipVerse project folder>")
    export(Path(sys.argv[1]))
