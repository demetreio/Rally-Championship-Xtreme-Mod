"""Identify a rendered course by intersecting the sets of stages using each tile."""
from collections import defaultdict
from pathlib import Path
import struct
from texinfo.rcx import Archive
from vegetation import build, source, packs

regions = ['arctic','kenya','manx','scottish','usa','welsh']


def signature(data):
    w, h, fmt = struct.unpack_from('<3I', data, 8)
    if fmt not in (0x31545844, 0x33545844) or w<32 or h<32:
        return None
    pitch = w * (2 if fmt == 0x31545844 else 4)
    value = 2166136261 ^ w ^ (h << 16) ^ fmt
    for row in (h//16,h//8,3*h//16):
        start = 24 + row*pitch + pitch//2
        for b in data[start:start+32]:
            value = ((value ^ b)*16777619) & 0xffffffff
    return value


def main(output=build):
    masks = defaultdict(int)
    for rel, items in packs.items():
        if not rel.startswith('Levels/'):
            continue
        name = Path(rel).stem.lower().split('_')[0]
        stage = regions.index(name[:-1])*4 + int(name[-1])
        path = output / rel
        archive = Archive(path if path.is_file() else source/rel)
        for i, *rest in items:
            sig = signature(archive.read(i))
            if sig is not None:
                masks[sig] |= 1 << (stage-1)
    dest = output/'RCX-Grass'
    dest.mkdir(exist_ok=True)
    for n in range(24):
        if (1<<n) not in masks.values():
            raise ValueError(f'Stage {n+1} cannot be identified uniquely')
    with (dest/'stages.bin').open('wb') as out:
        out.write(struct.pack('<II', 0x31584352, len(masks)))
        for sig, mask in sorted(masks.items()):
            out.write(struct.pack('<II',sig,mask))
    print(len(masks), 'terrain and foliage texture signatures on 24 stages')


if __name__ == '__main__':
    main()
