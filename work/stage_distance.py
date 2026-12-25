"""Rebuild every HD stage from the first vegetation pass with doubled scenery range."""
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
import grass_index
from grass_points import TRACKS
from texinfo.rcx import Archive

root = Path(__file__).resolve().parent
base = root/'veg_scratch'
out = root/'distance_scratch'
launchers = {
    'Rally.exe':'1bece4c608adfa5e42f225db60c63a4f2f10fc08d0895f067a51898c09a32779',
    'Rally4K.exe':'7a9c8c9ce63ad6999dcb669dac86deb6b84c397c6dfe88601e971adfa10f2421'
}


def launcher_data(name):
    """Raise the upper bound in the scene camera selector on this build only."""
    data = bytearray((root/'RallyHD'/name).read_bytes())
    if sha256(data).hexdigest()!=launchers[name]:
        raise ValueError(f'Unsupported mod executable {name}')
    # This limit is applied before the game's user-selectable far plane scale.
    # The per-stage CAMP record remains the source of the actual distance.
    if (data[0x620c7:0x620d3]!=bytes.fromhex('c744241000007a4433ff33db')
        or data[0xb9234:0xb9244]!=b'scenecamera.obj\0'):
        raise ValueError('Unrecognized scene camera selector')
    struct.pack_into('<f',data,0x620cb,2000.0)
    return data


def build_launchers():
    for name in launchers:
        (out/name).write_bytes(launcher_data(name))


def scenery_camera(data):
    if data[:4] != b'TCFG':
        raise ValueError('Missing config header')
    pos = 12
    fields = []
    while pos < len(data):
        tag, size = struct.unpack_from('<4sI', data, pos)
        pos += 8
        if pos + size > len(data):
            raise ValueError('Truncated config chunk')
        if tag == b'CAMP':
            if size%628:
                raise ValueError('Unknown camera record layout')
            for record in range(pos, pos+size, 628):
                name = data[record:record+256].partition(b'\0')[0].lower()
                if name == b'scenecamera.obj':
                    fields.append(record+612)
        pos += size
    if len(fields)!=1:
        raise ValueError('Expected exactly one scene camera')
    return fields[0], struct.unpack_from('<f', data, fields[0])[0]


def extended(data):
    position, distance = scenery_camera(data)
    if not 350 <= distance <= 800:
        raise ValueError(f'Unexpected original range {distance}')
    payload = bytearray(data)
    struct.pack_into('<f', payload, position, 2*distance)
    return bytes(payload), distance


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def build():
    build_launchers()
    original = json.loads((base/'packs.json').read_text())
    sky = json.loads((out/'sky/entries.json').read_text())
    (out/'Levels').mkdir(exist_ok=True)
    report = {}
    for rel, item in original.items():
        src = base/rel
        if digest(src)!=item['after']:
            raise ValueError(f'Unexpected vegetation baseline {rel}')
        a = Archive(src)
        cfg, = (e for e in a.files if e.name.lower()=='config.cfg')
        payload, distance = extended(a.read(cfg))
        updates = {cfg.index:payload}
        patches = out/'sky/patches'/src.stem
        for i, key in sky[src.stem].items():
            idx = int(i)
            tile = a.read(idx)
            if tile != (out/'sky/originals'/f'{key}.tex').read_bytes():
                raise ValueError(f'Unexpected source tile {rel} {idx}')
            dest = (out/'sky/rendered'/f'{key}.tex').read_bytes()
            if tile != dest:
                if dest != (patches/f'{idx}.tex').read_bytes():
                    raise ValueError(f'Unverified sky tile {rel} {idx}')
                updates[idx] = dest
        if len(updates)<2:
            raise ValueError(f'No panorama changes for {rel}')
        result = a.build(updates)
        (out/rel).write_bytes(result)
        b = Archive(out/rel)
        if b._data!=result or len(b.entries)!=len(a.entries):
            raise ValueError(f'Archive verification failed on {rel}')
        # Compare original compressed data directly even though offsets change.
        for old,new in zip(a.entries,b.entries):
            if old.path!=new.path or old.is_dir!=new.is_dir:
                raise ValueError(f'Index mismatch on {rel}')
            if old.is_dir or old.index in updates:
                continue
            left = a._data[old.offset:old.offset+old.stored_size]
            right = b._data[new.offset:new.offset+new.stored_size]
            if left!=right or old.size!=new.size:
                raise ValueError(f'Unrelated asset changed {rel} {old.path}')
        report[rel]=dict(before=item['after'],after=sha256(result).hexdigest(),
                         tiles=len(updates)-1,previous=distance,far=2*distance)
    if len(report)!=37:
        raise ValueError('Incomplete stage set')
    (out/'packs.json').write_text(json.dumps(report,indent=2))
    grass_index.main(out)


def verify(data):
    for name in launchers:
        if (data.parent/name).read_bytes()!=launcher_data(name):
            raise ValueError(f'Wrong scene camera cap in {name}')
    report = json.loads((out/'packs.json').read_text())
    mask_table = (data/'RCX-Grass/stages.bin').read_bytes()
    magic,n = struct.unpack_from('<II',mask_table)
    masks = dict(struct.iter_unpack('<II',mask_table[8:]))
    if magic!=0x31584352 or len(masks)!=n:
        raise ValueError('Unexpected stage index')
    roots = 0
    for i in range(1,25):
        name = f'{i:02d}'
        raw = data/'RCX-Grass'/f'{name}.bin'
        if digest(raw)!=digest(base/'RCX-Grass'/raw.name):
            raise ValueError(f'Unknown root set {name}')
        with raw.open('rb') as f:
            count, = struct.unpack('<I', f.read(4))
        roots += count
        slope = data/'RCX-Grass'/f'{name}.slope'
        if slope.stat().st_size!=4*count or digest(slope)!=digest(out/'RCX-Grass'/slope.name):
            raise ValueError(f'Invalid grass footprints {name}')
    for rel,entry in report.items():
        a = Archive(data/rel)
        if sha256(a._data).hexdigest()!=entry['after']:
            raise ValueError(f'Unexpected archive {rel}')
        cfg, = (e for e in a.files if e.name.lower()=='config.cfg')
        if scenery_camera(a.read(cfg))[1]!=2*entry['previous']:
            raise ValueError(f'Invalid camera range in {rel}')
        mask=(1<<24)-1
        for i,*rest in grass_index.packs[rel]:
            sig=grass_index.signature(a.read(i))
            if sig is not None:
                mask &= masks[sig]
        if mask!=1<<TRACKS.index(Path(rel).stem.lower().split('_')[0]):
            raise ValueError(f'Wrong terrain ID for {rel}')
    print(len(report),'verified archives,',sum(e['tiles'] for e in report.values()),
          'panorama entries,',roots,'root groups')


if __name__=='__main__':
    if len(sys.argv)==1:
        build()
    elif len(sys.argv)==2:
        verify(Path(sys.argv[1]))
    else:
        raise SystemExit('Run without arguments to build or specify a Data directory to verify')
