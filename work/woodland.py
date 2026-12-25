"""Pack the new woodland, roadside and road passes over the extended stages."""
from collections import Counter
import json
from pathlib import Path
import struct
import subprocess
import sys
import os

import grass_index
from stage_distance import digest, root, out as base
from grass_points import TRACKS
from texinfo.rcx import Archive
from woods import RECORD, TREES

out = root/'leaves_scratch'
scenery = out/'RCX-Grass'


def materials():
    scenery.mkdir(parents=True,exist_ok=True)
    compiler = Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    exe = out/'WoodMaterials.exe'
    subprocess.run([compiler,'/nologo','/optimize+','/r:System.Drawing.dll',
                    '/out:'+str(exe),root/'codec/WoodMaterials.cs'],check=True)
    subprocess.run([exe,root/'woodland/trees.png',scenery/'woods.bin'],check=True)
    blob = (scenery/'woods.bin').read_bytes()
    if len(blob)!=13631476 or blob[:4]!=b'WDX1':
        raise ValueError('Bad woodland material set')


def check_woods(folder):
    total = Counter()
    for i,stage in enumerate(TRACKS,1):
        raw = (folder/f'{i:02}.woods').read_bytes()
        n, = struct.unpack_from('<I',raw)
        if not 0<n<=150000 or len(raw)!=4+n*RECORD.size:
            raise ValueError(f'Bad scenery file for {stage}')
        counts = Counter()
        for x,y,z,w,h,yaw,color,k in RECORD.iter_unpack(raw[4:]):
            if not (abs(x)<10000 and abs(z)<10000 and abs(y)<10000 and
                    0<w<100 and 0<h<100 and abs(yaw)<100 and k<11 and color>>24==255):
                raise ValueError(f'Bad placement on {stage}')
            counts['trees' if k<6 else 'props'] += 1
        if counts['trees'] != TREES[i-1]*9 or not counts['props']:
            raise ValueError(f'Incomplete scenery on {stage}')
        total.update(counts)
    print(dict(total))


def verify(data):
    check_woods(data/'RCX-Grass')
    for rel,item in json.loads((out/'packs.json').read_text()).items():
        if digest(data/rel)!=item['after']:
            raise ValueError(f'Changed archive {rel}')
    for name in ['stages.bin','woods.bin']+[f'{n:02}.woods' for n in range(1,25)]:
        if digest(data/'RCX-Grass'/name) != digest(scenery/name):
            raise ValueError(f'Changed scenery data {name}')
    if digest(data.parent/'rcx8.dll')!=digest(out/'rcx8.dll'):
        raise ValueError('Renderer mismatch')
    print('Verified stages, woodland geometry, materials and renderer')


def build():
    materials()
    check_woods(scenery)
    manifest = json.loads((base/'packs.json').read_text())
    report = {}
    total = Counter()
    (out/'Levels').mkdir(exist_ok=True)
    for rel,item in manifest.items():
        src = base/rel
        if digest(src)!=item['after']:
            raise ValueError(f'Unexpected extended stage {rel}')
        arc = Archive(src)
        updates = {}
        counts = Counter()
        for layer in ('litter','roads'):
            for path in (out/layer/'patches'/src.stem).glob('*.tex'):
                i = int(path.stem)
                before = arc.read(i)
                raw = path.read_bytes()
                # The Welsh dirt-verge blend also touches the tyre lanes.
                # Keep the more detailed woodland variant on these three.
                if layer=='roads' and i in updates and (src.stem.lower(),i) in {
                        ('welsh1',67), ('welsh1_arcade',67), ('welsh4',93)}:
                    continue
                if i in updates or before[:8]!=b'\xde\xad\xa7\x0d\1\0\0\0' or raw[:8]!=before[:8]:
                    raise ValueError(f'Conflicting or unexpected replacement {path}')
                w,h,fmt,mips = struct.unpack_from('<4I',before,8)
                k = struct.unpack_from('<I',raw,20)[0]-mips
                if k not in (0,1,2) or fmt not in (0x31545844,0x33545844):
                    raise ValueError(f'Unexpected format or mip count {path}')
                added = sum((w<<j)*(h<<j)//(2 if fmt==0x31545844 else 1) for j in range(1,k+1))
                if (struct.unpack_from('<4I',raw,8)!=(w<<k,h<<k,fmt,mips+k)
                    or len(raw)!=len(before)+added):
                    raise ValueError(f'Bad texture change {path}')
                updates[i] = raw
                counts[layer] += 1
        if not counts['roads']:
            raise ValueError(f'Missing road surfaces in {rel}')
        dest = out/rel
        dest.write_bytes(arc.build(updates))
        test = Archive(dest)
        for e in arc.files:
            if e.index in updates:
                if test.read(e.index)!=updates[e.index]:
                    raise ValueError(f'Patch readback failed on {rel}/{e.name}')
            else:
                new = test.entries[e.index]
                if (new.name!=e.name or new.stored_size!=e.stored_size or
                    test._data[new.offset:new.offset+new.stored_size]!=arc._data[e.offset:e.offset+e.stored_size]):
                    raise ValueError(f'Unrelated asset changed on {rel}/{e.name}')
        report[rel] = dict(before=item['after'],after=digest(dest),**counts)
        total.update(counts)
    if len(report)!=37 or total!=Counter(roads=321,litter=104):
        raise ValueError(f'Missing stage content {total}')
    grass_index.main(out)
    (out/'packs.json').write_text(json.dumps(report,indent=2))
    print(len(report),'stage archives',dict(total))


if __name__=='__main__':
    if len(sys.argv)==2:
        verify(Path(sys.argv[1]))
    else:
        build()
