"""Create a local copy of the Atlas template, keeping existing canvases intact."""
from pathlib import Path
import json
import uuid

sim=Path(__file__).resolve().parents[1]
dest=sim.parent/"firmware/build/h747Industry-Boot"
design=json.loads((sim/"h747Industry-Atlas/project.json").read_text(encoding="utf-8"))
design.update(id=str(uuid.uuid4()),name=dest.name)
dest.mkdir(parents=True,exist_ok=True)
with (dest/"project.json").open("x",encoding="utf-8") as out:
    json.dump(design,out,ensure_ascii=False,indent=2)
print(dest)
