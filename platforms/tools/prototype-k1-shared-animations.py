"""Prototype one generated K1 armor model inheriting exact clips from another."""

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import subprocess
import sys
import zlib


def model(path, audit):
    blob = path.read_bytes()
    _, hashes = audit.inspect(path)
    table, count, capacity = struct.unpack_from('<III', blob, 100)
    offsets = struct.unpack_from(f'<{count}I', blob, 12 + table)
    root = struct.unpack_from('<I', blob, 52)[0]
    parent = blob[148:180].split(b'\0')[0].upper()
    scale = struct.unpack_from('<f', blob, 144)[0]
    names = [blob[20 + offset:52 + offset].split(b'\0')[0] for offset in offsets]
    if (parent != b'NULL' or scale != 1 or not offsets or len(set(names)) != count or
            sorted(set(offsets)) != list(offsets) or capacity != count or offsets[-1] >= root):
        raise ValueError(f'{path.name}: expected a generated standalone K1 model with unique clips')
    return blob, table, root, offsets, dict(zip(names, hashes, strict=True))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('donor', type=Path)
    parser.add_argument('receiver', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    out = args.output.resolve()
    if not out.is_relative_to(repo / 'platforms/out') or out.exists():
        parser.error('output must be a new directory below platforms/out')
    subprocess.run(['git', '-C', str(repo), 'check-ignore', '--quiet', str(out)], check=True)
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location('audit', Path(__file__).with_name('audit-k1-shared-animations.py'))
    audit = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(audit)

    donor, _, _, _, shared = model(args.donor, audit)
    original, table, root, offsets, local = model(args.receiver, audit)
    donor_name = donor[20:52].split(b'\0')[0]
    if donor_name.lower() != args.donor.stem.lower().encode('ascii') or len(donor_name) > 16:
        parser.error('donor model name must match its resource filename')
    if args.donor.stem.lower() == args.receiver.stem.lower() or not shared.keys() <= local.keys():
        parser.error('donor must be a different resource and must not introduce extra clips')
    inherited = {name for name, value in local.items() if shared.get(name) == value}
    if not inherited:
        parser.error('no identical clips to share')

    # Preserve all geometry and key/controller offsets. Cleared clip spans compress
    # to zeros. Relocating the remaining MDL data is a separate experiment.
    result = bytearray(original)
    kept = []
    for name, start, stop in zip(local, offsets, (*offsets[1:], root), strict=True):
        if name in inherited:
            result[12 + start:12 + stop] = bytes(stop - start)
        else:
            kept.append(start)
    struct.pack_into('<III', result, 100, table, len(kept), len(kept))
    struct.pack_into(f'<{len(offsets)}I', result, 12 + table, *kept, *([0] * (len(offsets) - len(kept))))
    result[148:180] = donor_name.ljust(32, b'\0')
    assert result[12 + root:] == original[12 + root:]

    out.mkdir()
    receiver = out / args.receiver.name
    receiver.write_bytes(result)
    _, retained = audit.inspect(receiver)
    assert retained == [clip for name, clip in local.items() if name not in inherited]
    effective = shared | {name: clip for name, clip in zip((name for name in local if name not in inherited), retained, strict=True)}
    assert effective == local
    report = {
        'donor': args.donor.name, 'receiver': receiver.name,
        'inherited': len(inherited), 'local': len(kept),
        'shared_animation_bytes': sum(local[name][1] for name in inherited),
        'original_zlib_bytes': len(zlib.compress(original)), 'prototype_zlib_bytes': len(zlib.compress(result)),
        'original_sha256': hashlib.sha256(original).hexdigest(), 'prototype_sha256': hashlib.sha256(result).hexdigest(),
    }
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
