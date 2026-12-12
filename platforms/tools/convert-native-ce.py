"""Convert the reviewed Windows CE asset patches into portable VCDIFF patches.

Run privately on Windows with xdelta3 and the owned source installations.
Only the checked patch streams and manifests are saved in the output.
"""
import argparse
import ctypes as c
import importlib
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from zipfile import ZipFile

pack = importlib.import_module("package-portable")
setup = importlib.import_module("setup-native-ce")


def restore(data, base):
    magic, count = struct.unpack_from("<4sI", data)
    if magic != b"KDP1" or count > 32:
        raise ValueError("Invalid Windows patch")
    origin = c.create_string_buffer(base)
    source = pack.Input(c.addressof(origin), len(base), 0)
    result = bytearray()
    cursor = 8
    for _ in range(count):
        size, = struct.unpack_from("<I", data, cursor)
        cursor += 4
        if not 0 < size <= len(data) - cursor:
            raise ValueError("Invalid Windows patch chunk")
        patch = c.create_string_buffer(data[cursor:cursor + size])
        cursor += size
        output = pack.Output()
        if not pack.api.ApplyDeltaB(0, source, pack.Input(c.addressof(patch), size, 0), c.byref(output)):
            raise c.WinError(c.get_last_error())
        try:
            if output.size > 16 * 1024**2:
                raise ValueError("Invalid Windows patch output size")
            result.extend(c.string_at(output.start, output.size))
        finally:
            pack.api.DeltaFree(output.start)
    if cursor != len(data):
        raise ValueError("Trailing Windows patch data")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("release", "output", "game-dir", "jka-dir"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    encoder = shutil.which("xdelta3")
    if not encoder:
        parser.error("xdelta3 is required to convert the trusted release patches.")
    output = args.output.resolve()
    if not output.is_relative_to(pack.REPO / "platforms/out"):
        parser.error("Use a fresh directory under ignored platforms/out.")
    subprocess.run(["git", "check-ignore", "--quiet", str(output)], cwd=pack.REPO, check=True)
    roots = {"K": args.game_dir.resolve(), "J": args.jka_dir.resolve()}
    output.mkdir()
    with ZipFile(args.release) as release, tempfile.TemporaryDirectory() as tmp:
        scratch = Path(tmp)
        prefix = release.namelist()[0].split("/")[0] + "/data/"
        sources = release.read(prefix + "sources.tsv")
        bases = [setup.source_bytes(roots, row.split("\t")) for row in sources.decode().splitlines()]
        for index, base in enumerate(bases):
            (scratch / str(index)).write_bytes(base)
        manifest = []
        for name, index, patch, expected in (
                row.split("\t") for row in release.read(prefix + "patches.tsv").decode().splitlines()):
            if name.startswith("saves/"):
                continue
            setup.relative(output, name)
            base = bases[int(index)]
            target = restore(release.read(prefix + patch), base)
            if setup.digest(target) != expected or pack.private(target):
                raise ValueError(f"Asset verification failed: {name}")
            target_file = scratch / "target"
            target_file.write_bytes(target)
            portable = f"{len(manifest):05d}.vcdiff"
            pending = output / portable
            source_file = scratch / index
            subprocess.run([encoder, "-e", "-A", "-s", str(source_file), str(target_file), str(pending)], check=True)
            decoded = scratch / "decoded"
            subprocess.run([encoder, "-d", "-s", str(source_file), str(pending), str(decoded)], check=True)
            if setup.digest(decoded.read_bytes()) != expected:
                raise ValueError(f"VCDIFF round trip failed: {name}")
            decoded.unlink()
            manifest.append("\t".join((name, index, portable, expected)))
        (output / "sources.tsv").write_bytes(sources)
        (output / "patches.tsv").write_text("\n".join(manifest) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
