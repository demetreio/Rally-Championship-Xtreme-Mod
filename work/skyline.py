"""Rebuild panoramic scenery from the local vegetation stage archives."""
from pathlib import Path
from hashlib import sha256
import json
import os
import struct
import subprocess
import sys

from texinfo.rcx import Archive

root = Path(__file__).resolve().parent
source = root / 'veg_scratch/Levels'
build = root / 'distance_scratch/sky'
config = json.loads((root / 'texinfo/skyline.json').read_text())


def extract():
    assets = build / 'originals'
    assets.mkdir(parents=True, exist_ok=True)
    tasks, entries = {}, {}
    for path in sorted(source.glob('*.rcx')):
        if path.stem.lower() == 'carfloor':
            continue
        layout = config[path.stem.lower().removesuffix('_arcade')]
        sky = layout['rows']
        tiles = {name.lower(): (x, y) for y, row in enumerate(sky) for x, name in enumerate(row)}
        tiles.update({k.lower(): tuple(v) for k,v in layout.get('alternates', {}).items()})
        seed = int(sha256(json.dumps(sky).encode()).hexdigest()[:7], 16)
        arc = Archive(path)
        for e in arc.files:
            if e.name.lower() not in tiles:
                continue
            x, y = tiles.pop(e.name.lower())
            raw = arc.read(e)
            sig, ver, w, h, fmt, mips = struct.unpack_from('<6I', raw)
            if (sig, ver) != (0x0da7adde, 1) or w != h or (w, fmt, mips) not in (
                    (256, 22, 9), (512, 21, 10), (512, 0x31545844, 10), (512, 0x33545844, 10)):
                raise ValueError(f'Unexpected panorama tile {path.name} / {e.name}')
            params = [layout['style'], layout['horizon'], seed, len(sky[0]), len(sky), x, y]
            key = sha256(raw + json.dumps(params).encode()).hexdigest()
            if key not in tasks:
                (assets / (key + '.tex')).write_bytes(raw)
                tasks[key] = params
            entries.setdefault(path.stem, {})[e.index] = key
        if tiles:
            raise ValueError(f'Missing tiles in {path.name}: {list(tiles)}')
    if set(config) != {stem.lower().removesuffix('_arcade') for stem in entries}:
        raise ValueError('Missing stage archives')
    (build / 'jobs.tsv').write_text(''.join(
        '\t'.join(map(str, [k] + p)) + '\n' for k,p in tasks.items()))
    (build / 'entries.json').write_text(json.dumps(entries, indent=2))
    print(len(tasks), 'unique sky and terrain tiles in', len(entries), 'stages')


def verify():
    """Check all levels and stage only modified texture payloads for repacking."""
    entries = json.loads((build / 'entries.json').read_text())
    verified = {}
    count = 0
    for stem, files in entries.items():
        target = build / 'patches' / stem
        target.mkdir(parents=True, exist_ok=True)
        for entry,key in files.items():
            path = build / 'rendered' / (key + '.tex')
            if key not in verified:
                raw = (build / 'originals' / (key + '.tex')).read_bytes()
                data = path.read_bytes()
                fmt = struct.unpack_from('<I', raw, 16)[0]
                if struct.unpack_from('<6I', data) != (0x0da7adde, 1, 512, 512, fmt, 10):
                    raise ValueError(f'Bad output header for {path.name}')
                add = 512*512*4 if fmt == 22 else 0
                retained = 24 + sum(
                    n*n*(4 if fmt in (21,22) else 1)//(2 if fmt == 0x31545844 else 1)
                    for n in (512, 256, 128, 64))
                if len(data) != len(raw) + add or data[retained:] != raw[retained-add:]:
                    raise ValueError(f'Bad mip chain for {path.name}')
                if fmt in (21,22):
                    if data[27+add::4] != raw[27::4]:
                        raise ValueError(f'Changed alpha for {path.name}')
                    if add and any(data[27:24+add:4]):
                        raise ValueError(f'Unexpected X channel for {path.name}')
                verified[key] = data != raw
            if verified[key]:
                (target / (entry + '.tex')).write_bytes(path.read_bytes())
                count += 1
        if {p.stem for p in target.glob('*.tex')} != {k for k,v in files.items() if verified[v]}:
            raise ValueError(f'Stale patches at {target}')
    print(count, 'modified panorama entries in', len(entries), 'archives')


if __name__ == '__main__':
    if sys.argv[1:] == ['extract']:
        extract()
    elif sys.argv[1:] == ['verify']:
        verify()
    elif not sys.argv[1:]:
        extract()
        compiler = Path(os.environ['WINDIR']) / 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
        exe = build / 'Skyline.exe'
        subprocess.run([compiler, '/optimize+', '/nologo', f'/out:{exe}',
                        root/'codec/DxtCodec.cs', root/'codec/Skyline.cs'], check=True)
        subprocess.run([exe, build], check=True)
        verify()
    else:
        raise SystemExit('Run skyline.py with no arguments, extract, or verify')
