"""Rebuild only the vegetation in the HD stage archives. Run after stage_hd.py."""
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from texinfo.rcx import Archive

root = Path(__file__).resolve().parent
source = root / 'RallyHD/Data'
build = root / 'veg_scratch'
raw = build / 'source'
dist = build / 'dist'
materials = json.loads((root / 'texinfo/materials_plus.json').read_text())
plants = json.loads((root / 'texinfo/vegetation.json').read_text())
packs = json.loads((root / 'texture_work/entries.json').read_text())


def build_stages(pack):
    raw.mkdir(parents=True, exist_ok=True)
    dist.mkdir(exist_ok=True)
    (build / 'Levels').mkdir(exist_ok=True)
    jobs = {}
    checked = {}
    outputs = {}
    counts = Counter()
    for rel, items in packs.items():
        if not rel.startswith('Levels/'):
            continue
        a = Archive(source / rel)
        changes = {}
        for i, name, key, w, h, fmt, levels in items:
            category = plants.get(key)
            if not category and materials.get(key) == 'grass':
                if name.lower() == 'tex03509.tex':
                    category = 'forest'
                else:
                    # The same green tile is shared by Wales and the US.
                    dry = rel.lower().startswith(('levels/kenya','levels/usa'))
                    category = 'dry' if dry and name.lower() != 'tex05333.tex' else 'grass'
            if not category:
                continue
            data = a.read(i)
            if a.entries[i].name != name or struct.unpack_from('<6I', data) != (
                    0x0da7adde, 1, w * 2, h * 2, fmt, levels + 1):
                raise ValueError(f'Unexpected asset in {rel} at index {i}')
            if key not in jobs:
                jobs[key] = category
                checked[key] = sha256(data).digest()
                if not pack:
                    (raw / key).write_bytes(data)
            if jobs[key] != category or checked[key] != sha256(data).digest():
                raise ValueError(f'Conflicting uses of {key}')
            counts[category] += 1
            if pack:
                updated = (dist / key).read_bytes()
                if len(updated) != len(data) or data[:24] != updated[:24]:
                    raise ValueError(f'Changed texture layout in {rel} at {i}')
                if data != updated:
                    changes[i] = updated
        if not pack or not changes:
            continue
        out = a.build(changes)
        path = build / rel
        path.write_bytes(out)
        b = Archive(path)
        if path.read_bytes() != out or a.entries != b.entries:
            raise ValueError(f'Archive layout changed in {rel}')
        for e in a.files:
            payload = slice(e.offset, e.offset + e.stored_size)
            if e.index not in changes and b._data[payload] != a._data[payload]:
                raise ValueError(f'Unrelated data changed in {rel} at {e.path}')
        outputs[rel] = dict(before=sha256(a._data).hexdigest(),
                            after=sha256(out).hexdigest(), changed=len(changes))
    if not set(plants) <= jobs.keys():
        raise ValueError('Missing foliage assets')
    if pack:
        (build / 'packs.json').write_text(json.dumps(outputs, indent=2))
        print(len(outputs), 'packs,', sum(o['changed'] for o in outputs.values()), 'modified entries')
    else:
        (build / 'jobs.json').write_text(json.dumps(jobs, indent=2))
    print('Unique textures', Counter(jobs.values()))
    print('Stage entries', counts)


if __name__ == '__main__':
    if sys.argv[1:] not in (['extract'], ['pack']):
        raise SystemExit('Specify extract or pack')
    build_stages(sys.argv[1] == 'pack')
