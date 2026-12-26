"""Package only collision edits, keyed to each verified HD archive."""
from concurrent.futures import ProcessPoolExecutor
from hashlib import sha256
from pathlib import Path
from struct import unpack_from, pack
from zipfile import ZipFile, ZIP_DEFLATED

from grass_points import TRACKS
from texinfo.rcx import Archive


def sections(raw):
    """Align the map's original arrays with the longer collision arrays."""
    version,count,_ = unpack_from('<3I',raw)
    if version!=11:
        raise ValueError('Expected map version 11')
    yield raw[:12]
    pos = 12
    leaves = []
    for i in range(count):
        fields = unpack_from('<13I',raw,pos)
        if i!=fields[0]:
            raise ValueError('Unexpected node order')
        yield raw[pos:pos+156]
        pos += 156
        if not fields[1]:
            continue
        leaves.append((fields[7],fields[5]))
        for n in (fields[11]*2,fields[10]*32,fields[12]*2,4):
            yield raw[pos:pos+n]
            pos += n
        for stride in (4,4,8,2):
            size = 4+unpack_from('<I',raw,pos)[0]*stride
            yield raw[pos:pos+size]
            pos += size
    groups, = unpack_from('<I',raw,pos)
    if groups!=sum(n for n,_ in leaves):
        raise ValueError('Bad group count')
    yield raw[pos:pos+4]
    pos += 4
    for n,_ in leaves:
        yield raw[pos:pos+57*n]
        pos += 57*n
    size = 4+unpack_from('<I',raw,pos)[0]*260
    yield raw[pos:pos+size]
    pos += size
    for _,n in leaves:
        yield raw[pos:pos+4*n]
        pos += 4*n
    if pos!=len(raw):
        raise ValueError('Bad map length')


def edits(before,after):
    # Positive length copies old bytes unchanged. Negative length applies a
    # difference mask. Each record then appends newly generated data.
    buf = bytearray(pack('<I',len(after)))
    for old,new in zip(sections(before),sections(after),strict=True):
        n = len(old)
        if len(new)<n:
            raise ValueError('An original array lost entries')
        if not new:
            continue
        same = new.startswith(old)
        buf.extend(pack('<ii',n if same else -n,len(new)-n))
        if not same:
            mask = int.from_bytes(old,'little') ^ int.from_bytes(new[:n],'little')
            buf.extend(mask.to_bytes(n,'little'))
        buf.extend(new[n:])
    return buf


def build_one(job):
    from tree_collision import add_trunks
    from verify_trees import verify
    folder,bundle,filename,digest = job
    path = folder/filename
    raw = path.read_bytes()
    if sha256(raw).hexdigest()!=digest:
        raise ValueError('Wrong graphics template for '+filename)
    a = Archive(raw)
    entry, = [e for e in a.files if e.name.lower().endswith('.map')]
    number = 1+TRACKS.index(path.stem.lower().removesuffix('_arcade'))
    with ZipFile(bundle) as z:
        trees = z.read(f'Data/RCX-Grass/{number:02d}.woods')
    old = a.read(entry)
    new = add_trunks(old,trees)
    stats = verify(old,new,trees)
    patch = edits(old,new)
    course = a.build({entry:new})
    row = '\t'.join((filename,str(entry.index),digest,sha256(course).hexdigest(),sha256(new).hexdigest()))
    print(path.name,stats,'collision edits',len(patch),flush=True)
    return row,patch


def package(folder,bundle,destination):
    with ZipFile(bundle) as z:
        rows = [r.split('\t') for r in z.read('recipe').decode('ascii').splitlines()
                if r.startswith('A\tData/Levels/')]
    if len(rows)!=37:
        raise ValueError('Expected 24 courses and 13 arcade variants')
    jobs = [(folder,bundle,r[1],r[3]) for r in rows]
    pending = destination.with_suffix('.tmp')
    with ZipFile(pending,'w',ZIP_DEFLATED,compresslevel=5) as z, ProcessPoolExecutor(max_workers=4) as pool:
        manifest = []
        for row,patch in pool.map(build_one,jobs):
            manifest.append(row)
            z.writestr(row.split('\t')[0],patch)
        z.writestr('manifest','\n'.join(manifest))
    pending.replace(destination)
    print('Packed 37 collision maps',destination.stat().st_size,'bytes',flush=True)
