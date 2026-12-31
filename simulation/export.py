"""Save a portable ChipVerse board layout without local firmware or media."""
import json
import sys
from pathlib import Path


def export(folder):
    data = json.loads((folder / "project.json").read_text(encoding="utf-8-sig"))
    projects = {"h747-cm7": "h747Industry", "cv-labs.h747xi-board.board": "h747Industry-Atlas"}
    name = projects.get(data.get("profileId"))
    if not name or data.get("name") != name:
        raise SystemExit("Expected h747Industry or h747Industry-Atlas")
    fields = ("designVersion", "schemaVersion", "id", "name", "profileId",
              "components", "wires", "cables", "pluginLock")
    data = {key: data[key] for key in fields if key in data}
    data["revision"] = 0
    dest = Path(__file__).resolve().parent / name / "project.json"
    if dest.resolve() == (folder / "project.json").resolve():
        raise SystemExit("Use a separate working copy of the simulation")
    dest.parent.mkdir(exist_ok=True)
    dest.write_bytes((json.dumps(data, ensure_ascii=False, indent=2) + "\n").encode("utf-8"))
    print(dest)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python simulation/export.py <ChipVerse project folder>")
    export(Path(sys.argv[1]))
