"""Verify the current vegetation build or a deployed mod's Data directory."""
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys

from grass_points import POINT, TRACKS, LIMIT
from grass_index import signature
from vegetation import build, packs, source, Archive


def verify(data):
    changes = json.loads((build/'packs.json').read_text())
    grass = data / 'RCX-Grass'
    index = (grass/'stages.bin').read_bytes()
    magic, count = struct.unpack_from('<II', index)
    items = list(struct.iter_unpack('<II', index[8:]))
    if magic != 0x31584352 or len(items) != count or items != sorted(items):
        raise ValueError('Bad stage texture index')
    lookup = dict(items)
    total = 0
    for number, name in enumerate(TRACKS, 1):
        raw = (grass/f'{number:02d}.bin').read_bytes()
        n, = struct.unpack_from('<I', raw)
        if n>LIMIT or (n==0) != name.startswith('arctic') or len(raw)!=4+n*POINT.size:
            raise ValueError(f'Bad point count on {name}')
        for x,y,z,c in POINT.iter_unpack(memoryview(raw)[4:]):
            if not (abs(x)<10000 and abs(y)<10000 and abs(z)<10000 and c>>24==255):
                raise ValueError(f'Bad root on {name}')
        total+=n
    modified=set()
    expected={rel for rel in packs if rel.startswith('Levels/')}
    if changes.keys()!=expected:
        raise ValueError('Missing stage archives')
    for rel, info in changes.items():
        old=Archive(source/rel)
        new=Archive(data/rel)
        if (sha256(new._data).hexdigest()!=info['after'] or
                sha256(old._data).hexdigest()!=info['before'] or
                old.entries!=new.entries):
            raise ValueError(f'Unexpected stage version in {rel}')
        stage=TRACKS.index(Path(rel).stem.lower().split('_')[0])
        mask=(1<<24)-1
        edits=0
        for i,_,key,*_ in packs[rel]:
            texture=new.read(i)
            tile=signature(texture)
            if tile is not None:
                mask &= lookup[tile]
            if old.read(i)!=texture:
                modified.add(key)
                edits+=1
        if mask!=1<<stage or edits!=info['changed']:
            raise ValueError(f'Stage identification or texture mismatch on {rel}')
    print(f'{len(changes)} archives, {len(modified)} distinct changed textures, {total:,} roots')


if __name__=='__main__':
    verify(Path(sys.argv[1]) if len(sys.argv)>1 else build)
