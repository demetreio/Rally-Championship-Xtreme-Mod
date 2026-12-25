"""Freeze a release recipe from the local development builds and verified installation.

Only indices, build parameters and SHA-256 digests go into the recipe. No base
game files, textures, game executables or player data are packaged.
"""
from pathlib import Path
from hashlib import sha256
import sys
import gzip
import json
import struct
from collections import defaultdict

here = Path(__file__).resolve().parent
work = here.parent
sys.path.insert(0,str(work))
from texinfo.rcx import Archive
from grass_index import regions, signature


def hashes(path):
    return sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads((work/path).read_text())


def jobs(path):
    return {line.split('\t')[0]:line.replace('\t','|') for line in (work/path).read_text().splitlines()}


def freeze(original,mod):
    assets = read('texture_work/entries.json')
    terrain = read('texinfo/materials_plus.json')
    veg = read('veg_scratch/jobs.json')
    sky = read('distance_scratch/sky/entries.json')
    params = jobs('distance_scratch/sky/jobs.tsv')
    leaves = read('leaves_scratch/litter/floor.json')
    floor = jobs('leaves_scratch/litter/floor.tsv')
    roads = read('leaves_scratch/roads/jobs.json')
    roadFiles = {hashes(p):p.name for p in (work/'leaves_scratch/roads/processed').glob('*.tex')}
    lines = []
    masks = defaultdict(int)
    def add(*parts):
        lines.append('\t'.join(map(str,parts))+'\n')
    assert hashes(original/'Rally.exe')=='66bc16017420ccab8a88731023036ed90920f1dcd455255d973400288ff59a1c'
    assert len(assets)==93
    for rel,rows in assets.items():
        name = 'Data/'+rel
        stem = Path(rel).stem
        a = Archive(original/name)
        b = Archive(mod/name)
        if stem in sky:
            # Use the final panorama render. The earlier reference was
            # installed just before the last skyline material revision.
            updates = {int(i):(work/'distance_scratch/sky/rendered'/(k+'.tex')).read_bytes()
                       for i,k in sky[stem].items()}
            b = Archive(b.build(updates))
            track = stem.lower().split('_')[0]
            stage = regions.index(track[:-1])*4+int(track[-1])
            for entry,*_ in rows:
                sig = signature(b.read(entry))
                if sig is not None:
                    masks[sig] |= 1 << (stage-1)
        add('A',name,sha256(a._data).hexdigest(),sha256(b._data).hexdigest())
        textures = {i:key for i,_,key,*_ in rows}
        for e in b.files:
            idx = e.index
            i = str(idx)
            old = a.entries[idx]
            raw = b._data[e.offset:e.offset+e.stored_size]
            if raw==a._data[old.offset:old.offset+old.stored_size]:
                continue
            assert old.path==e.path and not e.unpacked_size
            if e.name.lower()=='config.cfg':
                add('C',idx)
                continue
            assert e.name.lower().endswith('.tex')
            tag = sha256(raw).hexdigest()
            key = textures.get(idx,'')
            panorama = sky.get(stem,{}).get(i)
            litter = leaves.get(stem,{}).get(i)
            road = roadFiles.get(tag)
            assert key or panorama
            assert sum(map(bool,(panorama,litter,road)))<=1
            r = roads.get(road)
            addon = ''
            if panorama:
                addon = 'sky|'+params[panorama]
            elif litter:
                addon = 'leaf|'+floor[litter]
            elif road:
                addon = '|'.join(map(str,('road',road,r['kind'],r['metres'],r['scale'],int(r['large']))))
            add('T',idx,tag,key,terrain.get(key,''),veg.get(key,''),addon)
    assert sum('road|' in x for x in lines)==321
    assert sum('leaf|' in x for x in lines)==104
    for n in range(1,25):
        for suffix in ('bin','slope','woods'):
            name = 'Data/RCX-Grass/%02d.%s'%(n,suffix)
            add('G',name,hashes(mod/name))
    assert all(1<<n in masks.values() for n in range(24))
    index = struct.pack('<II',0x31584352,len(masks))+b''.join(
        struct.pack('<II',k,v) for k,v in sorted(masks.items()))
    (here/'signatures.bin').write_bytes(index)
    add('G','Data/RCX-Grass/stages.bin',sha256(index).hexdigest())
    add('G','Data/RCX-Grass/woods.bin',hashes(mod/'Data/RCX-Grass/woods.bin'))
    recipe=''.join(lines).encode('ascii')
    (here/'recipe.tsv.gz').write_bytes(gzip.compress(recipe,mtime=0))
    print(len(lines),'release instructions;',len(recipe),'bytes unpacked')


if __name__=='__main__':
    freeze(Path(sys.argv[1]),Path(sys.argv[2]))
