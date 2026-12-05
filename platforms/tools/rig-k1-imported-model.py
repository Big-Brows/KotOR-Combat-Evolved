"""Blender worker for one imported body."""
import json
from pathlib import Path
import runpy
import sys


source, destination, body, digest = sys.argv[sys.argv.index("--") + 1:]
tools = Path(__file__).resolve().parent
wearables = runpy.run_path(str(tools / "prepare-k1-wearable-rigs.py"))
rig = wearables["load"]("imported_rig", tools / "prepare-k1-native-npc-rigs.py")
rig.OUT = Path(destination)
rig.OUT.mkdir(parents=True, exist_ok=True)
rig.main({
    "bodies": [body], "donors": wearables["STYLES"], "prefix": "k1m",
    "identity": "imported/" + digest + "/", "table": "k1modrigs",
    "source_dir": source, "skip_incompatible": True,
})
