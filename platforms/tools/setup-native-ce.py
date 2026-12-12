"""Prepare a native CE profile from checked VCDIFF patches and owned game data."""
import argparse
import csv
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import sys


def digest(data):
    return hashlib.sha256(data).hexdigest()


def relative(root, name):
    parts = name.split("/")
    if any(not re.fullmatch(r"[a-zA-Z0-9_.-]+", p) or p in (".", "..") for p in parts):
        raise ValueError(f"Invalid manifest path: {name}")
    path = root.joinpath(*parts)
    if path.resolve() != path:
        raise ValueError(f"Symlink in manifest path: {name}")
    return path


def rows(path):
    with path.open(encoding="utf-8", newline="") as stream:
        return list(csv.reader(stream, delimiter="\t"))


def source_bytes(roots, row):
    kind, name, offset, size, expected = row
    offset, size = int(offset), int(size)
    if offset < 0 or not 0 <= size <= 64 * 1024**2:
        raise ValueError(f"Invalid source range: {name}")
    with relative(roots[kind], name).open("rb") as stream:
        stream.seek(offset)
        data = stream.read(size)
    if len(data) != size or digest(data) != expected:
        raise ValueError(f"Owned game data does not match the required edition: {name}")
    return data


MODEL_MAGIC = b"KLMV\n"


def decode_model(descriptor, data, roots, decoder, output):
    magic, index, patch, expected = descriptor.splitlines()
    if magic != "KLMV" or not index.isascii() or not index.isdecimal() or not re.fullmatch(r"[0-9]{5}\.vcdiff", patch):
        raise ValueError("Invalid portable model descriptor.")
    if not re.fullmatch(r"[a-f0-9]{64}", expected):
        raise ValueError("Invalid portable model checksum.")
    sources = rows(data / "sources.tsv")
    if int(index) >= len(sources):
        raise ValueError("Invalid portable model source index.")
    env = {key: value for key, value in os.environ.items() if key != "XDELTA"}
    with tempfile.TemporaryDirectory(prefix="ce-model-") as temporary:
        scratch = Path(temporary)
        base = scratch / "base"
        target = scratch / "model"
        base.write_bytes(source_bytes(roots, sources[int(index)]))
        subprocess.run([decoder, "-d", "-s", str(base), str(relative(data, patch)), str(target)],
                       check=True, env=env)
        content = target.read_bytes()
        if digest(content) != expected:
            raise ValueError("Portable model checksum failed.")
        output.write(content)


def prepare(data, profile, roots, decoder, lazy_models=False):
    if any(profile == root or root in profile.parents for root in roots.values()):
        raise ValueError("The CE profile must be outside both original game installations.")
    allowed = {"override", "english-fonts", "modules", "jka-marks"}
    env = {key: value for key, value in os.environ.items() if key != "XDELTA"}
    profile.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".ce-setup-", dir=profile) as temporary:
        scratch = Path(temporary)
        sources = []
        for index, row in enumerate(rows(data / "sources.tsv")):
            path = scratch / f"base-{index}"
            path.write_bytes(source_bytes(roots, row))
            sources.append(path)
        targets = set()
        for name, index, patch, expected in rows(data / "patches.tsv"):
            if name.split("/", 1)[0] not in allowed or name in targets:
                raise ValueError(f"Unexpected or duplicate target: {name}")
            targets.add(name)
            destination = relative(profile, name)
            index = int(index)
            if not 0 <= index < len(sources):
                raise ValueError(f"Invalid source index for {name}")
            if lazy_models and name.startswith("override/") and destination.suffix.lower() in {".mdl", ".mdx"}:
                if not re.fullmatch(r"[0-9]{5}\.vcdiff", patch) or not re.fullmatch(r"[a-f0-9]{64}", expected):
                    raise ValueError(f"Invalid model patch: {name}")
                if not relative(data, patch).is_file():
                    raise ValueError(f"Missing model patch: {name}")
                descriptor = MODEL_MAGIC + f"{index}\n{patch}\n{expected}\n".encode("ascii")
                if destination.is_file():
                    existing = destination.read_bytes()
                    if existing == descriptor:
                        continue
                    if not existing.startswith(MODEL_MAGIC) and digest(existing) != expected:
                        raise ValueError(f"Refusing to replace an unrecognized model: {name}")
                pending = scratch / "descriptor"
                pending.write_bytes(descriptor)
                destination.parent.mkdir(parents=True, exist_ok=True)
                pending.replace(destination)
                continue
            if destination.is_file() and digest(destination.read_bytes()) == expected:
                continue
            pending = scratch / "restored"
            subprocess.run([decoder, "-d", "-s", str(sources[index]),
                            str(relative(data, patch)), str(pending)], check=True, env=env)
            if digest(pending.read_bytes()) != expected:
                raise ValueError(f"Patch output checksum failed: {name}")
            destination.parent.mkdir(parents=True, exist_ok=True)
            pending.replace(destination)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--decode-model":
        try:
            data = Path(os.environ["K1_NATIVE_PATCH_DIR"]).resolve()
            roots = {"K": Path(os.environ["K2_ASSET_DIR"]).resolve(),
                     "J": Path(os.environ["K1_NATIVE_JKA_DIR"]).resolve()}
            decoder = shutil.which("xdelta3")
            if not decoder:
                raise ValueError("xdelta3 is required to load compact models.")
            decode_model(sys.argv[2], data, roots, decoder, sys.stdout.buffer)
            return
        except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
            sys.exit(f"KotOR CE model decode: {error}")
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("data", "profile", "game-dir", "jka-dir"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--lazy-models", action="store_true")
    args = parser.parse_args()
    decoder = shutil.which("xdelta3")
    if not decoder:
        parser.error("xdelta3 is required to prepare CE assets.")
    try:
        prepare(args.data.resolve(), args.profile.resolve(),
                {"K": args.game_dir.resolve(), "J": args.jka_dir.resolve()}, decoder, args.lazy_models)
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"KotOR CE setup: {error}\n")


if __name__ == "__main__":
    main()
