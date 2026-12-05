"""Prepare isolated walking areas from a local KOTOR 1 installation."""

import argparse
import ast
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import runpy
import struct
import subprocess


MAPS = {
    "tat": "Tatooine", "end": "Endar Spire", "tar": "Taris", "dan": "Dantooine",
    "ebo": "Ebon Hawk", "kas": "Kashyyyk", "man": "Manaan", "korr": "Korriban",
    "lev": "Leviathan", "liv": "Yavin Station", "unk": "Unknown World",
    "sta": "Star Forge",
}


def title(table, loc):
    _, reference, inline = loc.split(" ", 2)
    reference = int(reference)
    if reference < 0:
        return ast.literal_eval(inline)
    start = struct.unpack_from("<I", table, 16)[0]
    offset, length = struct.unpack_from("<II", table, 20 + reference * 40 + 28)
    return table[start + offset:start + offset + length].decode("cp1252")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path, help="Existing ignored Dune Sea modules directory")
    args = parser.parse_args()
    shared = runpy.run_path(str(Path(__file__).with_name("prepare-k1-sandbox-dune.py")))
    read_archive, gff, patch, pack = (
        shared[name] for name in ("read_archive", "gff", "GffPatch", "module_bytes"))
    output = args.output.resolve()
    subprocess.run(["git", "-C", str(shared["ROOT"]), "check-ignore", "--quiet",
                    str(output / "sandbox.txt")], check=True)
    dune = read_archive(output / "k1sbdune.mod")
    common = []
    for resource, data in dune.items():
        name, kind = resource.rsplit(".", 1)
        if kind in ("uti", "utp", "10"):
            common.append((name, {"uti": 2025, "utp": 2044, "10": 10}[kind], data))

    table = (args.game / "dialog.tlk").read_bytes()
    modules = sorted((args.game / "modules").glob("*.rim"))
    destinations = []
    records = []
    for prefix, map_name in MAPS.items():
        for original in modules:
            source = original.stem.lower()
            if not source.startswith(prefix) or source.endswith("_s") or source == "ebo_m46ab":
                continue
            resources = read_archive(original)
            if "module.ifo" not in resources:
                continue
            metadata = gff(resources["module.ifo"])
            area_name = metadata["Mod_Entry_Area"].lower()
            area = gff(resources[area_name + ".are"])
            if "MiniGame" in area:
                continue
            label = title(table, area["Name"]).removeprefix(map_name + " - ")
            map_label = map_name
            destination = "k1sbdune" if source == "tat_m18aa" else "k1sb_" + source
            if len(destination) > 16:
                raise ValueError(f"Module resource name too long: {destination}")
            if destination != "k1sbdune":
                module = patch(resources["module.ifo"])
                landscape = patch(resources[area_name + ".are"])
                instances = patch(resources[area_name + ".git"])
                module.scripts()
                landscape.scripts()
                for field, kind, _, _ in instances.entries():
                    if kind == 15:
                        instances.list_indices(field, 0)
                payload = pack([
                    ("module", 2014, module.data), (area_name, 2012, landscape.data),
                    (area_name, 2023, instances.data), *common,
                ])
                target = output / (destination + ".mod")
                temporary = target.with_suffix(".pending")
                temporary.write_bytes(payload)
                temporary.replace(target)
                verified = gff(read_archive(target)[area_name + ".git"])
                assert all(not value for value in verified.values() if isinstance(value, list))
                if source == "tar_m02ae":
                    arena = next(w for w in gff(resources[area_name + ".git"])["WaypointList"]
                                 if w["Tag"] == "tar02_wppcarena")
                    for axis in "XYZ":
                        module.set_float("Mod_Entry_" + axis, arena[axis + "Position"])
                    for axis in "XY":
                        module.set_float("Mod_Entry_Dir_" + axis, arena[axis + "Orientation"])
                    arena_payload = pack([
                        ("module", 2014, module.data), (area_name, 2012, landscape.data),
                        (area_name, 2023, instances.data), *common,
                    ])
                    arena_name = "k1sb_tarisarena"
                    arena_target = output / (arena_name + ".mod")
                    arena_pending = arena_target.with_suffix(".pending")
                    arena_pending.write_bytes(arena_payload)
                    arena_pending.replace(arena_target)
                    destinations.append(("Taris", "Taris Arena", arena_name, "lbl_map" + area_name, source))
                    records.append({
                        "map": "Taris", "source": original.name, "source_sha256": shared["digest"](original),
                        "module": arena_name, "bytes": len(arena_payload),
                        "sha256": sha256(arena_payload).hexdigest(),
                        "entry": [arena[axis + "Position"] for axis in "XYZ"],
                    })
            else:
                payload = (output / "k1sbdune.mod").read_bytes()
                metadata = gff(dune["module.ifo"])
            records.append({
                "map": map_label, "source": original.name, "source_sha256": shared["digest"](original),
                "module": destination, "bytes": len(payload), "sha256": sha256(payload).hexdigest(),
                "entry": [metadata["Mod_Entry_" + axis] for axis in "XYZ"],
            })
            destinations.append((map_label, label, destination, "lbl_map" + area_name, source))

    counts = Counter((row[0], row[1]) for row in destinations)
    rows = []
    for map_name, label, module, preview, source in destinations:
        if counts[(map_name, label)] > 1:
            label += " (" + source + ")"
        rows.append("|".join((map_name, label, module, preview)))
    rows.sort(key=str.casefold)
    temporary = output / "sandbox.pending"
    temporary.write_bytes(("\n".join(rows) + "\n").encode("cp1252"))
    temporary.replace(output / "sandbox.txt")
    audit = output.parent / "sandbox-build.json"
    audit.write_text(json.dumps(records, indent=2) + "\n", encoding="utf-8")
    print(f"{len(rows)} destinations in {len(set(row[0] for row in destinations))} maps")


if __name__ == "__main__":
    main()
