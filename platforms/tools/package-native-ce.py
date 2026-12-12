"""Assemble a reviewed native CE engine and portable patch payload into a game ZIP."""
import argparse
import hashlib
import json
from pathlib import Path
import stat
import struct
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo

from importlib import import_module

setup = import_module("setup-native-ce")
TARGETS = {
    "linux-x86_64": ("linux", 62),
    "linux-arm64": ("linux", 183),
    "macos-x86_64": ("macos", 0x01000007),
    "macos-arm64": ("macos", 0x0100000C),
}


def verify_engine(path, platform, cpu):
    with path.open("rb") as stream:
        header = stream.read(64)
    if platform == "linux":
        valid = header[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<H", header, 18)[0] == cpu
    else:
        valid = header[:4] == b"\xcf\xfa\xed\xfe" and struct.unpack_from("<I", header, 4)[0] == cpu
    if not valid:
        raise ValueError("Engine format or architecture does not match the selected package.")


def assemble(review, data, output, target):
    verify_engine(review / "bin/k1", *TARGETS[target])
    name = f"KotOR-CE-v1.1.0-{target}"
    archive = output / f"{name}.zip"
    sources = setup.rows(data / "sources.tsv")
    patches = setup.rows(data / "patches.tsv")
    if not sources or not patches:
        raise ValueError("The native patch payload is empty.")
    files = {
        "KotOR-CE": review / "KotOR-CE",
        "bin/k1": review / "bin/k1",
        "setup-native-ce.py": review / "setup-native-ce.py",
        "data/sources.tsv": data / "sources.tsv",
        "data/patches.tsv": data / "patches.tsv",
        "runtime-dependencies.txt": review / "runtime-dependencies.txt",
    }
    notices = sorted((review / "licenses").glob("*.txt")) + sorted((review / "licenses").glob("*.md"))
    if not {"K12.txt", "OpenJK.txt", "k2bink.md", "miniaudio.txt"} <= {p.name for p in notices}:
        raise ValueError("Required engine license files are missing.")
    files.update({f"licenses/{notice.name}": notice for notice in notices})
    assets = []
    names = set()
    for asset, index, patch, digest in patches:
        if asset.split("/", 1)[0] not in {"override", "english-fonts", "modules", "jka-marks"} or asset in names:
            raise ValueError(f"Unexpected or duplicate asset: {asset}")
        setup.relative(data, asset)
        if not 0 <= int(index) < len(sources) or len(digest) != 64 or any(c not in "0123456789abcdef" for c in digest):
            raise ValueError(f"Invalid manifest row: {asset}")
        if not patch.endswith(".vcdiff") or f"data/{patch}" in files:
            raise ValueError(f"Unexpected or duplicate patch: {patch}")
        files[f"data/{patch}"] = setup.relative(data, patch)
        names.add(asset)
        assets.append({"file": asset, "sha256": digest})
    for path in files.values():
        if not path.is_file() or path.is_symlink():
            raise ValueError(f"Missing or symlinked package input: {path.name}")
    output.mkdir(parents=True, exist_ok=True)
    if archive.exists():
        raise FileExistsError(archive)
    pending = archive.with_suffix(".pending")
    with ZipFile(pending, "x", ZIP_DEFLATED) as package:
        package.writestr(f"{name}/asset-manifest.json", json.dumps(assets, indent=2) + "\n")
        for path, source in files.items():
            entry = ZipInfo(f"{name}/{path}")
            entry.create_system = 3
            entry.external_attr = (stat.S_IFREG | (0o755 if path in {"KotOR-CE", "bin/k1"} else 0o644)) << 16
            entry.compress_type = ZIP_STORED if path.endswith(".vcdiff") else ZIP_DEFLATED
            with source.open("rb") as src, package.open(entry, "w") as dst:
                while chunk := src.read(1024 * 1024):
                    dst.write(chunk)
    with ZipFile(pending) as package:
        if package.testzip() is not None:
            raise ValueError("Native package failed its ZIP integrity check.")
    pending.rename(archive)
    with archive.open("rb") as stream:
        return archive, hashlib.file_digest(stream, "sha256").hexdigest()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("review", "data", "output"):
        parser.add_argument("--" + option, required=True, type=Path)
    parser.add_argument("--target", choices=TARGETS, required=True)
    args = parser.parse_args()
    archive, checksum = assemble(args.review.resolve(), args.data.resolve(), args.output.resolve(), args.target)
    print(f"{checksum}  {archive.name}")
