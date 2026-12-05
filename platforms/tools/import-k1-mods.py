"""Stage named KotOR I loose-file mods for the developer profile."""
import argparse
import ast
from hashlib import sha256
from pathlib import Path
import re
import runpy
import os
from shutil import copyfile, which
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from gffdump import gff

GffPatch = runpy.run_path(str(Path(__file__).with_name("prepare-k1-sandbox-dune.py")))["GffPatch"]
RESOURCE = re.compile(r"[a-z0-9_!#.-]{1,16}\.[a-z0-9]{2,4}")
EXTENSIONS = {".2da", ".dds", ".dlg", ".gui", ".mdl", ".mdx", ".ncs", ".ssf",
              ".tga", ".tpc", ".txi", ".utc", ".utd", ".uti", ".utm", ".utp",
              ".uts", ".utt", ".wav"}


def localized(data, field, fallback):
    _, ref, inline = data.get(field, "strref -1 ''").split(" ", 2)
    return int(ref), ast.literal_eval(inline).strip() or fallback


def label(value):
    return " ".join(value.replace('"', "'").replace("|", " ").split())


def prepare_rigs(staging, profile):
    pairs = [mdl for mdl in staging.glob("*.mdl") if mdl.with_suffix(".mdx").is_file()]
    if not pairs:
        return
    blender = os.getenv("K1_MOD_BLENDER") or which("blender")
    steam = Path(os.getenv("ProgramFiles(x86)", "C:/Program Files (x86)"))
    steam_blender = steam / "Steam/steamapps/common/Blender/blender.exe"
    blender = blender or (str(steam_blender) if steam_blender.is_file() else None)
    if not blender:
        print("Blender was not found. Imported models will use available native animations.")
        return
    tool = Path(__file__).with_name("rig-k1-imported-model.py")
    generator = tool.with_name("prepare-k1-native-npc-rigs.py")
    table_rows = []
    for mdl in pairs:
        digest = sha256()
        for path in (mdl, mdl.with_suffix(".mdx"), tool, generator,
                     tool.with_name("prepare-k1-wearable-rigs.py")):
            digest.update(sha256(path.read_bytes()).digest())
        identity = digest.hexdigest()
        cached = profile / "mod-rig-cache" / identity
        assets = cached / "assets"
        table = assets / "k1modrigs.2da"
        if not (cached / "rig-report.json").exists():
            cached.mkdir(parents=True, exist_ok=True)
            with (cached / "build.log").open("w") as log:
                result = subprocess.run(
                    [blender, "--background", "--factory-startup", "--disable-autoexec",
                     "--python-exit-code", "1", "--python", str(tool), "--",
                     str(staging), str(cached), mdl.stem, identity],
                    cwd=ROOT, stdout=log, stderr=subprocess.STDOUT,
                )
            if result.returncode:
                print(f"Could not rig {mdl.stem}. See {cached / 'build.log'}.")
                continue
        for row in table.read_text().splitlines()[3:]:
            _, mapping = row.split(maxsplit=1)
            table_rows.append(mapping)
            for name in mapping.split()[1:]:
                for ext in (".mdl", ".mdx"):
                    copyfile(assets / (name + ext), staging / (name + ext))
    (staging / "k1modrigs.2da").write_text(
        "2DA V2.0\n\nnative single staff dual red blue purple\n"
        + "".join(f"{i} {row}\n" for i, row in enumerate(table_rows)), encoding="ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", type=Path)
    args = parser.parse_args()
    profile = args.profile.resolve()
    mods = profile / "mods"
    live = profile / "imported-override"
    if not mods.exists() and not live.exists():
        return
    resources = {}
    for mod in sorted(mods.iterdir(), key=lambda path: path.name.casefold()) if mods.exists() else ():
        if not mod.is_dir() or mod.is_symlink():
            continue
        override = next((p for p in mod.iterdir() if p.name.casefold() == "override" and p.is_dir()), mod)
        if any(p.name.casefold() == "tslpatchdata" for p in mod.iterdir()) and override == mod:
            print(f"Skipping {mod.name}: this package needs its patcher before loose-file import.")
            continue
        for path in sorted(override.iterdir(), key=lambda entry: entry.name.casefold()):
            name = path.name.lower()
            if (path.is_file() and not path.is_symlink() and RESOURCE.fullmatch(name)
                    and path.suffix.lower() in EXTENSIONS and not name.startswith(("k1", "sbd"))):
                resources[name] = (label(mod.name), path)

    with TemporaryDirectory(prefix="mod-import-", dir=profile) as transaction:
        staging = Path(transaction) / "override"
        staging.mkdir()
        items, npcs, menu = [], [], []
        variants = {}
        for name, (mod, path) in resources.items():
            copyfile(path, staging / name)
            ref = Path(name).stem
            if path.suffix.lower() == ".uti":
                data = gff(path.read_bytes())
                string_id, title = localized(data, "LocalizedName", ref)
                items.append(f"{ref}|{data['BaseItem']}|{string_id}|{label(title) if string_id < 0 else ''}|{ref}")
            elif path.suffix.lower() == ".utc":
                raw = path.read_bytes()
                data = gff(raw)
                _, title = localized(data, "FirstName", ref)
                title = label(title)
                alias = "k1m" + sha256((mod + "/" + ref).encode()).hexdigest()[:12]
                patch = GffPatch(raw)
                for field, kind, offset, _ in patch.entries():
                    if kind == 11 and (field.startswith("Script") or field == "Conversation"):
                        patch.data[patch.values + offset] = 0
                (staging / (alias + ".utc")).write_bytes(patch.data)
                n = len(npcs)
                number = variants.get((mod, title), 0)
                variants[(mod, title)] = number + 1
                droid = int(data.get("Race") == 5)
                npcs.append(f'{n} "{title}" mod {ref} {alias} {data["Appearance_Type"]} "{mod}" {number} **** **** {alias} 0 0 {droid}')
                menu.append(f'{n} "{mod}" "{title}" {number} {alias} {alias}')
        (staging / "k1moditems.txt").write_text("\n".join(items) + "\n", encoding="cp1252", errors="replace")
        (staging / "k1modnpcs.2da").write_text(
            "2DA V2.0\n\nlabel module source template appearance faction variant indicator model look typeorder named nativedroid\n"
            + "\n".join(npcs) + "\n", encoding="cp1252", errors="replace")
        (staging / "k1modmenu.2da").write_text(
            "2DA V2.0\n\nfaction label variant source look\n" + "\n".join(menu) + "\n",
            encoding="cp1252", errors="replace")
        prepare_rigs(staging, profile)
        backup = Path(transaction) / "previous"
        if live.exists():
            live.rename(backup)
        try:
            staging.rename(live)
        except OSError:
            if backup.exists():
                backup.rename(live)
            raise
    print(f"Imported {len(resources)} resources, {len(items)} item templates, {len(npcs)} NPC templates.")


if __name__ == "__main__":
    main()
