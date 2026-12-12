"""Measure exact animation matches in generated K1 PC MDLs without editing models."""

import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import struct


def inspect(path):
    blob = path.read_bytes()
    if len(blob) < 208 or struct.unpack_from('<I', blob)[0] != 0:
        raise ValueError('expected a binary K1 MDL')
    data = memoryview(blob)[12:]

    def part(offset, length):
        if offset + length > len(data):
            raise ValueError('MDL range extends beyond file')
        return data[offset:offset + length]

    def uint(offset):
        return struct.unpack('<I', part(offset, 4))[0]

    def array(offset, stride):
        start, count, capacity = struct.unpack('<III', part(offset, 12))
        if count > capacity:
            raise ValueError('invalid MDL array count')
        return part(start, count * stride) if count else data[0:0]

    def names_at(offset):
        names = []
        for (address,) in struct.iter_unpack('<I', array(offset, 4)):
            end = blob.find(b'\0', address + 12, min(address + 12 + 1024, len(blob)))
            if end < 0:
                raise ValueError('invalid MDL node name')
            names.append(blob[address + 12:end])
        return names

    names = names_at(184)
    clips = []
    root = uint(40)
    for (offset,) in struct.iter_unpack('<I', array(88, 4)):
        # Include clip name, length, transition, animation root and ordered events.
        digest = hashlib.sha256(part(offset + 8, 32))
        digest.update(part(offset + 80, 40))
        events = array(offset + 120, 36)
        digest.update(struct.pack('<I', len(events)))
        digest.update(events)
        size = 140 + len(events)
        visited = set()

        def walk(node):
            nonlocal size
            if node in visited:
                raise ValueError('repeated animation node')
            visited.add(node)
            flags, number, index = struct.unpack('<HHH', part(node, 6))
            name = names[index]
            digest.update(struct.pack('<HHI', flags, number, len(name)))
            digest.update(name)
            digest.update(part(node + 16, 28))
            children = array(node + 44, 4)
            keys = array(node + 56, 16)
            values = array(node + 68, 4)
            size += 80 + len(children) + len(keys) + len(values)
            for buffer in (children, keys, values):
                digest.update(struct.pack('<I', len(buffer)))
            digest.update(keys)
            digest.update(values)
            for (child,) in struct.iter_unpack('<I', children):
                walk(child)

        walk(uint(offset + 40))
        if not visited or offset >= root:
            raise ValueError('unexpected generated animation block layout')
        clips.append((digest.hexdigest(), size))
    return len(blob), clips


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folders', nargs='+', type=Path)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    paths = sorted({path for folder in args.folders for path in folder.glob('*.mdl')})
    if not paths:
        parser.error('no MDL files found')
    clips = Counter()
    sets = defaultdict(list)
    errors = []
    model_bytes = animation_bytes = 0
    for path in paths:
        try:
            size, model_clips = inspect(path)
        except (ValueError, IndexError, struct.error, RecursionError) as error:
            errors.append({'file': path.name, 'error': str(error)})
            continue
        model_bytes += size
        weight = sum(size for _, size in model_clips)
        animation_bytes += weight
        clips.update(model_clips)
        if model_clips:
            sets[tuple(sorted(model_clips))].append((path.name, weight))

    report = {
        'files_scanned': len(paths),
        'mdl_bytes': model_bytes,
        'animation_bytes': animation_bytes,
        'matching_clip_bytes': sum(size * (count - 1) for (_, size), count in clips.items()),
        'matching_complete_set_bytes': sum(group[0][1] * (len(group) - 1) for group in sets.values()),
        'largest_matching_sets': sorted((group for group in sets.values() if len(group) > 1),
                                        key=lambda group: group[0][1] * (len(group) - 1), reverse=True)[:10],
        'errors': errors,
    }
    args.report.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({key: value for key, value in report.items() if key not in ('largest_matching_sets', 'errors')} |
                     {'errors': len(errors)}))


if __name__ == '__main__':
    main()
