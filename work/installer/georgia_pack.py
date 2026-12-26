"""Package generated assets and edits to the player's own RCX and language files."""
from hashlib import sha256
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zipfile

from georgia import build, verify
from texinfo.rcx import Archive

STAGES = {'Data/Levels/'+slot+'.rcx' for slot in build.courses.values()}
TEMPLATE = 'Data/Levels/scottish2.rcx'
LANGUAGES = ('English','French','German','Italian','Spanish')


def patch(old, new):
    """Emit copy spans and literal edits. Offsets refer to one decoded file."""
    block = 20
    lookup = {old[i:i+block]: i for i in range(0,len(old)-block+1,block)}
    output = bytearray(struct.pack('<i',len(new)))
    def literal(a, b):
        if b>a:
            output.extend(struct.pack('<ii',-1,b-a))
            output.extend(new[a:b])
    cursor = start = 0
    while cursor+block <= len(new):
        offset = lookup.get(new[cursor:cursor+block])
        if offset is None:
            cursor += 1
            continue
        i = cursor
        while i>start and offset>0 and old[offset-1]==new[i-1]:
            i -= 1
            offset -= 1
        limit = min(len(new),i+len(old)-offset)
        cursor += block
        while cursor<limit and old[offset+cursor-i]==new[cursor]:
            cursor += 1
        literal(start,i)
        output.extend(struct.pack('<ii',offset,cursor-i))
        start = cursor
    literal(start,len(new))
    return output


def archive_edits(z, source, course, slot):
    prefix='stage/'+slot+'/'
    before, after = Archive(source), Archive(course)
    if len(before.entries)!=len(after.entries):
        raise ValueError('Template layout differs')
    custom = {'scottish2.map','tex03420.tex','tex03713.tex','tex03701.tex',
              'tree_a.tex','tree_c.tex','tree_d.tex','scot flag 2.tex'}
    if slot==build.courses[26]:
        custom.add(build.mesh.BUILDING_TILE)
    changes = []
    for a,b in zip(before.files,after.files,strict=True):
        if a.index!=b.index:
            raise ValueError('Unexpected archive index')
        old,new = before.read(a),after.read(b)
        if old==new:
            continue
        if a.name.lower() in custom:
            custom.remove(a.name.lower())
            data = struct.pack('<iii',len(new),-1,len(new))+new
        else:
            data = patch(old,new)
        z.writestr(prefix+str(a.index),data)
        changes.append(str(a.index))
    if custom:
        raise ValueError('Missing generated materials: '+str(custom))
    z.writestr(prefix+'index','\n'.join(changes))


def pack(template_command, original, language_dir, destination, zig):
    build.compile_assets(zig)
    pending = destination.with_suffix('.tmp')
    with tempfile.TemporaryDirectory(dir=destination.parent,prefix='Georgia ') as tmp:
        base = Path(tmp)
        subprocess.run([*template_command, original, base],check=True)
        for lang in LANGUAGES:
            name = lang+'.txt'
            shutil.copyfile(language_dir/name,base/'Data'/name)
        generated = build.generate(base/'Data')
        generated['rcx8.dll'] = (build.scratch/'rcx8.dll').read_bytes()
        manifest = []
        with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
            for name,data in sorted(generated.items()):
                old_hash = '-'
                if name in STAGES:
                    archive_edits(z,base/TEMPLATE,data,Path(name).stem)
                elif name.endswith('.txt'):
                    original_text = (base/name).read_bytes()
                    old_hash = sha256(original_text).hexdigest()
                    z.writestr(name,patch(original_text,data))
                else:
                    z.writestr(name,data)
                manifest.append('\t'.join((name,old_hash,sha256(data).hexdigest())))
                if name in STAGES or name.startswith(('Data/Pacenotes/','Data/RCX-Grass/')):
                    path = base/name
                    path.parent.mkdir(parents=True,exist_ok=True)
                    path.write_bytes(data)
            # Match ModEngine.ModularManifests to verify older installations on restore.
            for version, resource in (('3.0','legacy'), ('3.1','previous'),
                                      ('3.2','previous32'), ('3.2.1','previous321'),
                                      ('3.2.2','previous322'), ('3.2.3','previous323'),
                                      ('3.2.4','previous324'),
                                      ('3.2.5','previous325'),
                                      ('3.2.6','previous326'),
                                      ('3.2.7','previous327'),
                                      ('3.3.0','previous330')):
                records = Path(__file__).with_name(f'georgia-{version}.tsv').read_text(encoding='ascii')
                z.writestr(resource,records.strip())
            z.writestr('manifest','\n'.join(manifest))
        for stage in build.courses:
            print('Verified optional stage',stage,verify.verify(base/'Data',stage),flush=True)
    pending.replace(destination)
    print('Packed Georgian Rally',destination.stat().st_size,'bytes',flush=True)
