"""Scatter woodland litter in selected stage textures after stage_distance.py."""
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from texinfo.rcx import Archive

root = Path(__file__).resolve().parent
src = root / 'distance_scratch/Levels'
build = root / 'leaves_scratch/litter'

# Review sheet IDs, estimated metres per tile near the route, and litter cover.
# The forest floor can use a denser layer than grass blended onto a road verge.
# Exclude hedge sides and tops, tyre tracks, mixed gravel bands and cliff margins.
terrain = {
    'scottish1': [('213 265', 5.5, .12)],
    'scottish2': [('492', 6.3, 1.0), ('578', 6, .75), ('505', 7.5, .67),
                  ('502', 5.5, .25), ('736', 6.2, .14)],
    'scottish3': [('508', 6, .91), ('162', 6, .60), ('857', 6, .36)],
    'scottish4': [('493', 6, 1), ('494', 6, .36), ('661 663 664 667', 6, .11)],
    'welsh1': [('362', 5.5, 1), ('578', 9, .70), ('509', 9, .50), ('502', 5.5, .32)],
    'welsh2': [('503 507', 9, .86), ('158', 7, .69), ('619', 9.5, .54),
               ('394 395 207', 5, .24), ('737', 8, .26)],
    'welsh3': [('506', 5.5, .90), ('219', 5.5, .18), ('351', 5.5, .10)],
    'welsh4': [('493', 7, .84), ('65 66 67 68', 7.5, .36),
               ('199 201 204 206', 7, .19)],
    'manx1': [('269 494', 5, .76), ('577', 8.5, .15), ('213', 5, .12)],
    'manx2': [('515', 7, .69), ('493 494', 9, .68), ('661 663 664 667', 7, .36),
              ('695 696 698 699', 7, .27), ('199 201 204 206', 7, .18)],
    'manx4': [('493 515', 8, .74), ('944 946 947', 8, .49), ('943', 8.5, .26),
              ('738 739 660 665', 8, .18)],
}


def extract():
    folder = build / 'originals'
    folder.mkdir(parents=True, exist_ok=True)
    review = (root/'texinfo/review.tsv').read_text(encoding='utf8').splitlines()
    keys = [row.split('\t')[1] for row in review]
    if sha256(''.join(keys).encode()).hexdigest() != '1c35bd972b54cbb6474ba91bc271e4a48a8ca896bdecfde5240beb3fe8cc373f':
        raise ValueError('Unexpected review sheet')
    lookup = json.loads((root/'texture_work/entries.json').read_text())
    jobs = {}
    stages = {}
    for path in sorted(src.glob('*.rcx')):
        region = path.stem.lower().removesuffix('_arcade')
        if region not in terrain:
            continue
        wanted = {keys[int(i)]: (int(i), span, amount) for ids,span,amount in terrain[region]
                  for i in ids.split()}
        stage = Archive(path)
        for i,name,key,*_ in lookup['Levels/'+path.name]:
            if key not in wanted:
                continue
            number, span, amount = wanted.pop(key)
            raw = stage.read(i)
            header = struct.unpack_from('<6I', raw)
            if (stage.entries[i].name != name or header[:2] != (0x0da7adde, 1) or
                    header[2:] not in ((256,256,0x31545844,9),(512,512,0x31545844,10))):
                raise ValueError(f'Unexpected floor texture in {path.name} at {i}')
            token = f'{region}_{number}'
            digest = sha256(raw).hexdigest()
            task = (span, amount, int(digest[:7],16), digest)
            if jobs.setdefault(token, task) != task:
                raise ValueError(f'Arcade material differs for {token}')
            (folder/f'{token}.tex').write_bytes(raw)
            stages.setdefault(path.stem, {})[i] = token
        if wanted:
            raise ValueError(f'Missing materials in {path.name}: {list(wanted.values())}')
    if set(terrain) - stages.keys():
        raise ValueError('Missing woodland stage')
    (build/'floor.tsv').write_text(''.join(
        '\t'.join(map(str, (k,)+v))+'\n' for k,v in jobs.items()))
    (build/'floor.json').write_text(json.dumps(stages, indent=2))
    print(len(jobs), 'stage materials in', len(stages), 'archives')


def verify():
    jobs = json.loads((build/'floor.json').read_text())
    count = 0
    for stem,items in jobs.items():
        dest = build/'patches'/stem
        dest.mkdir(parents=True, exist_ok=True)
        for index,token in items.items():
            old = (build/'originals'/f'{token}.tex').read_bytes()
            data = (build/'rendered'/f'{token}.tex').read_bytes()
            if (len(data)!=174800 or data[-184:]!=old[-184:] or
                struct.unpack_from('<6I',data)!=(0x0da7adde,1,512,512,0x31545844,10) or
                data==old):
                raise ValueError(f'Invalid output {token}')
            target = dest/f'{index}.tex'
            target.write_bytes(data)
            if target.read_bytes()!=data:
                raise IOError(target)
            count += 1
        if {p.stem for p in dest.glob('*.tex')} != set(items):
            raise ValueError(f'Stale patches at {dest}')
    print(count, 'texture replacements in', len(jobs), 'archives')


if __name__ == '__main__':
    if sys.argv[1:] == ['extract']:
        extract()
    elif sys.argv[1:] == ['verify']:
        verify()
    elif not sys.argv[1:]:
        extract()
        compiler = Path(os.environ['WINDIR']) / 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
        exe = build/'LeafLitter.exe'
        subprocess.run([compiler, '/optimize+', '/nologo', f'/out:{exe}',
                        root/'codec/DxtCodec.cs', root/'codec/LeafLitter.cs'], check=True)
        subprocess.run([exe, build], check=True)
        verify()
    else:
        raise SystemExit('Run leaf_litter.py alone or with extract or verify')
