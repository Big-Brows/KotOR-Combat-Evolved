"""Build the sandbox Dune Sea module from an owned KOTOR 1 install."""
import argparse
import ast
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.gffdump import gff, read_archive

# These stock template families include pre-upgraded copies with alternate
# textures or property tables that differ from the workbench bonuses.
PRE_UPGRADED_TEMPLATES = {
    "g_a_class4007", "g_a_class4008",  # Darth Bandon's Fiber Armor
    "g_a_class5008", "g_a_class5009",  # Eriadu Prototype Armor
    "g_a_class8006", "g_a_class8007",  # Calo Nord's Battle Armor
    "g_a_class9006", "g_a_class9007",  # Jurgan Kalta's Power Suit
    "g_a_class9011",  # Cassus Fett's Battle Armor
    "g_w_stunbaton05", "g_w_stunbaton06", "g_w_stunbaton07",
    "g_w_vbroswrd06", "g_w_vbroswrd07", "g_w_vbroswrd08",
    "g_w_vbroshort05", "g_w_vbroshort06", "g_w_vbroshort07",
    "g_w_vbrdblswd05", "g_w_vbrdblswd06", "g_w_vbrdblswd07",
    "g_w_blstrpstl006", "g_w_blstrpstl007", "g_w_blstrpstl008", "g_w_blstrpstl009",
    "g_w_hvyblstr06", "g_w_hvyblstr07", "g_w_hvyblstr08", "g_w_hvyblstr09",
    "g_w_blstrcrbn006", "g_w_blstrcrbn007", "g_w_blstrcrbn008", "g_w_blstrcrbn009",
    "g_w_blstrrfl006", "g_w_blstrrfl007", "g_w_blstrrfl008", "g_w_blstrrfl009",
}


class GffPatch:
    """Make small typed edits while preserving the original resource's field layout."""

    def __init__(self, data):
        self.data = bytearray(data)
        self.structs, _, self.fields, _, self.labels, _, self.values, _, self.indices, _, self.lists, _ = (
            struct.unpack_from("<12I", data, 8)
        )

    def entries(self, index=0):
        _, location, count = struct.unpack_from("<III", self.data, self.structs + index * 12)
        rows = (location,) if count == 1 else struct.unpack_from(
            f"<{count}I", self.data, self.indices + location
        ) if count else ()
        for row in rows:
            offset = self.fields + row * 12
            kind, label, value = struct.unpack_from("<III", self.data, offset)
            name = self.data[self.labels + label * 16:self.labels + label * 16 + 16]
            yield name.rstrip(b"\0").decode(), kind, value, offset + 8

    def field(self, name, index=0):
        return next(entry[1:] for entry in self.entries(index) if entry[0] == name)

    def scripts(self):
        for name, kind, value, _ in self.entries():
            if kind == 11 and (name.startswith(("On", "Mod_On")) or
                               name in ("Mod_StartMovie", "Conversation")):
                self.data[self.values + value] = 0

    def list_indices(self, name, keep):
        kind, value, _ = self.field(name)
        assert kind == 15
        offset = self.lists + value
        (count,) = struct.unpack_from("<I", self.data, offset)
        assert keep <= count
        struct.pack_into("<I", self.data, offset, keep)
        return struct.unpack_from(f"<{keep}I", self.data, offset + 4)

    def set_float(self, name, value, index=0):
        kind, _, offset = self.field(name, index)
        assert kind == 8
        struct.pack_into("<f", self.data, offset, value)

    def set_resref(self, name, value, index=0):
        kind, position, _ = self.field(name, index)
        offset = self.values + position
        encoded = value.encode("ascii")
        assert kind == 11 and len(encoded) <= self.data[offset]
        self.data[offset:offset + 1 + len(encoded)] = bytes([len(encoded)]) + encoded

    def set_string(self, name, value):
        kind, position, _ = self.field(name)
        offset = self.values + position
        encoded = value.encode("ascii")
        assert kind == 10 and len(encoded) <= struct.unpack_from("<I", self.data, offset)[0]
        struct.pack_into("<I", self.data, offset, len(encoded))
        self.data[offset + 4:offset + 4 + len(encoded)] = encoded


def module_bytes(resources):
    count = len(resources)
    keys = 160
    offsets = keys + count * 24
    position = offsets + count * 8
    header = struct.pack("<8s9I", b"MOD V1.0", 0, 0, count, keys, keys, offsets, 0, 0, 0xFFFFFFFF)
    table, directory, payload = bytearray(), bytearray(), bytearray()
    for index, (resref, kind, data) in enumerate(resources):
        table.extend(struct.pack("<16sIHH", resref.encode("ascii"), index, kind, 0))
        directory.extend(struct.pack("<II", position, len(data)))
        payload.extend(data)
        position += len(data)
    return header.ljust(keys, b"\0") + table + directory + payload


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def baked_upgrade(standard, variant):
    """Recognize same-model copies with permanent versions of slotted properties."""
    if any(standard.get(k) != variant.get(k) for k in ("ModelVariation", "TextureVar", "BodyVariation")):
        return False
    def properties(item, slotted):
        return {(p["PropertyName"], p["Subtype"]): p for p in item.get("PropertiesList", [])
                if (p.get("UpgradeType", 255) != 255) == slotted}
    sockets = properties(standard, True)
    base = properties(standard, False)
    cooked = properties(variant, False)
    return (bool(sockets) and not properties(variant, True) and base.keys() <= cooked.keys() and
            cooked.keys() <= (base.keys() | sockets.keys()) and
            all(cooked[key] == prop for key, prop in base.items() if key not in sockets) and
            any(key in cooked and cooked[key] != base.get(key) for key in sockets))


def item_catalog(game, resources):
    """Index owned templates, retaining module-local items under sandbox aliases."""
    key = (game / "chitin.key").read_bytes()
    _, count, files, keys = struct.unpack_from("<4I", key, 8)
    candidates = []
    seen = set()

    def add(ref, data, alias=None):
        item = gff(data)
        base = item.get("BaseItem", -1)
        if base < 0:
            return
        loc = item.get("LocalizedName", "strref -1 ''").split(" ", 2)
        name = ast.literal_eval(loc[2]).replace("|", " ").replace("\r", " ").replace("\n", " ")
        candidates.append((alias or ref, ref, base, loc[1], name, item, data if alias else None))
        seen.add((ref, hashlib.sha256(data).digest()))

    for i in range(count):
        raw, kind, identity = struct.unpack_from("<16sHI", key, keys + i * 22)
        if kind != 2025:
            continue
        ref = raw.rstrip(b"\0").decode().lower()
        _, offset, size, _ = struct.unpack_from("<IIHH", key, files + (identity >> 20) * 12)
        path = key[offset:offset + size].rstrip(b"\0").decode().replace("\\", "/")
        with (game / path).open("rb") as archive:
            archive.seek(16)
            (table,) = struct.unpack("<I", archive.read(4))
            archive.seek(table + (identity & 0xFFFFF) * 16)
            _, position, length, _ = struct.unpack("<4I", archive.read(16))
            archive.seek(position)
            add(ref, archive.read(length))

    local = 0
    for path in sorted((game / "modules").glob("*.rim")):
        for filename, data in read_archive(path).items():
            if not filename.endswith(".uti"):
                continue
            ref = filename[:-4]
            if (ref, hashlib.sha256(data).digest()) in seen:
                continue
            alias = f"sbditem{local:04d}"
            add(ref, data, alias)
            local += 1
    groups = {}
    for entry in candidates:
        _, _, base, strref, name, _, _ = entry
        if strref != "-1" or name:
            groups.setdefault((base, strref, name), []).append(entry)
    removed = []
    rows = []
    for entry in candidates:
        key, ref, base, strref, name, item, data = entry
        siblings = groups.get((base, strref, name), [])
        # One module-local saber shares its resref with standard templates.
        baked_module_saber = (data is not None and ref == "g_w_lghtsbr002" and
                              item.get("ModelVariation") == 1 and
                              [(p["PropertyName"], p.get("UpgradeType", 255))
                               for p in item.get("PropertiesList", [])] == [(38, 255), (32, 255)])
        if ref in PRE_UPGRADED_TEMPLATES or baked_module_saber or any(
            standard is not entry and baked_upgrade(standard[5], item)
            for standard in siblings
        ):
            removed.append(ref)
            continue
        rows.append(f"{key}|{base}|{strref}|{name}|{ref}\n")
        if data is not None:
            resources.append((key, 2025, data))
    resources.append(("sbdcatalog", 10, "".join(rows).encode("cp1252", errors="replace")))
    return len(rows), sorted(set(removed))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path, help="Ignored path ending in k1sbdune.mod")
    args = parser.parse_args()
    output = args.output.resolve()
    if output.name != "k1sbdune.mod" or not output.is_relative_to(ROOT / "platforms/out"):
        parser.error("Output must be k1sbdune.mod under platforms/out")
    subprocess.run(["git", "-C", str(ROOT), "check-ignore", "--quiet", str(output)], check=True)
    dune = args.game / "modules/tat_m18aa.rim"
    forge = args.game / "modules/sta_m45ac_s.rim"
    hideout = args.game / "modules/tar_m02af_s.rim"
    original = read_archive(dune)
    donors = read_archive(forge)
    donors.update({"reptab002.utp": read_archive(hideout)["reptab002.utp"]})
    area = GffPatch(original["m18aa.are"])
    area.scripts()
    instances = GffPatch(original["m18aa.git"])
    anchor = next(entry for entry in gff(original["m18aa.git"])["WaypointList"]
                  if entry["Tag"] == "tat17aa_tat18aa")
    module = GffPatch(original["module.ifo"])
    module.scripts()
    for field, axis in (("X", "XPosition"), ("Y", "YPosition"), ("Z", "ZPosition"),
                        ("Dir_X", "XOrientation"), ("Dir_Y", "YOrientation")):
        module.set_float("Mod_Entry_" + field, anchor[axis])
    for field, kind, _, _ in instances.entries():
        if kind == 15 and field != "Placeable List":
            instances.list_indices(field, 0)
    placements = instances.list_indices("Placeable List", 3)
    resources = [("module", 2014, module.data), ("m18aa", 2012, area.data),
                 ("m18aa", 2023, instances.data)]
    for index, name, donor, lateral, forward in (
        (placements[0], "sbdconsole", "k45_gen_computer.utp", 2.6, 0.0),
        (placements[1], "sbdchest", "sta45c_medium002.utp", 4.1, 0.0),
        (placements[2], "sbdbench", "reptab002.utp", -2.5, 4.0),
    ):
        template = GffPatch(donors[donor])
        template.scripts()
        if name == "sbdbench":
            template.set_string("Tag", name)
            template.set_resref("TemplateResRef", name)
        if any(field == "ItemList" for field, *_ in template.entries()):
            template.list_indices("ItemList", 0)
        instances.set_resref("TemplateResRef", name, index)
        x = anchor["XPosition"] - anchor["YOrientation"] * lateral + anchor["XOrientation"] * forward
        y = anchor["YPosition"] + anchor["XOrientation"] * lateral + anchor["YOrientation"] * forward
        bearing = 2.35 + (math.pi / 2 if name == "sbdconsole" else 0)
        for axis, value in (("X", x), ("Y", y), ("Z", anchor["ZPosition"]), ("Bearing", bearing)):
            instances.set_float(axis, value, index)
        resources.append((name, 2044, template.data))

    items, variants = item_catalog(args.game, resources)
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = output.with_suffix(".pending")
    temporary.write_bytes(module_bytes(resources))
    temporary.replace(output)
    built = read_archive(output)
    lists = gff(built["m18aa.git"])
    assert all(not value or key == "Placeable List" for key, value in lists.items()
               if isinstance(value, list))
    assert [entry["TemplateResRef"] for entry in lists["Placeable List"]] == ["sbdconsole", "sbdchest", "sbdbench"]
    print(json.dumps({"module": output.name, "bytes": output.stat().st_size,
                      "sha256": digest(output), "inputs": {path.name: digest(path) for path in (dune, forge, hideout)},
                      "entry": anchor["Tag"], "position": [anchor[a + "Position"] for a in "XYZ"],
                      "item_templates": items, "removed_upgraded_templates": variants}, indent=2))


if __name__ == "__main__":
    main()
