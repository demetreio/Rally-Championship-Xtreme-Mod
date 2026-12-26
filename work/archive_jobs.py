"""Index the verified stage textures used to place scenery at build time."""
from hashlib import sha256
from pathlib import Path
import gzip
import json
import struct

from texinfo.rcx import Archive

here = Path(__file__).resolve().parent
cache = here/'texture_work'


def original_archives():
    """Input hashes are part of the checked-in release, independent of drive letters."""
    recipe = gzip.decompress((here/'installer/recipe.tsv.gz').read_bytes())
    return {row[1]:row[2] for line in recipe.decode('ascii').splitlines()
            if (row := line.split('\t'))[0]=='A'}


def extract(data):
    """Keep the original review order, but only cache pixels sampled by grass_points."""
    incoming = cache/'input'
    incoming.mkdir(exist_ok=True, parents=True)
    materials = json.loads((here/'texinfo/materials_plus.json').read_text())
    listing = {}
    memo = {}
    excluded = ('shade', 'gradient', 'headlights', 'envmap', 'metalbump',
                'light_beam', 'car floor', 'shadow')
    formats = (21, 22, 0x31545844, 0x33545844, 0x35545844)
    for name in original_archives():
        if not name.startswith('Data/Levels/'):
            continue
        rel = name.removeprefix('Data/')
        archive = Archive(data/rel)
        items = []
        for entry in archive.files:
            texture = entry.name.lower()
            if not texture.endswith('.tex') or texture.startswith(excluded):
                continue
            category = 'stage'
            if texture == 'exterior.tex':
                category = 'finish'
            elif texture in ('mudmap.tex', 'dustmap.tex'):
                category = 'overlay'
            raw = archive._data[entry.offset:entry.offset+entry.stored_size]
            digest = category, sha256(raw).digest()
            if digest not in memo:
                pixels = archive.read(entry)
                magic,version,w,h,fmt,mips = struct.unpack_from('<6I',pixels)
                if (magic,version)!=(0x0DA7ADDE,1) or fmt not in formats:
                    continue
                if (mips<2 and category!='overlay') or min(w,h)<16 or not 64<=max(w,h)<=512:
                    continue
                if fmt==22 and category=='stage':
                    continue
                key = category+'_'+sha256(pixels).hexdigest()+'.tex'
                if fmt==0x31545844 and materials.get(key)=='grass':
                    (incoming/key).write_bytes(pixels)
                memo[digest] = key,w,h,fmt,mips
            items.append([entry.index,entry.name,*memo[digest]])
        if items:
            listing[rel] = items
    (cache/'entries.json').write_text(json.dumps(listing,indent=1))
    print('Indexed',len(listing),'level archives and',len(memo),'unique textures',flush=True)
