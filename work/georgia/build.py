"""Build the opt-in Georgian Rally profile. Run from a checkout on Windows."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

here = Path(__file__).resolve().parent
work = here.parent
sys.path.insert(0,str(work))
from georgia import road, mesh, race, scenery, menu, button, markers, buildings
from texinfo.rcx import Archive
from texinfo.stage_mesh import StageMesh

courses = {25:'sabaduri1', 26:'turtlelk2'}
scratch = work/'installer_scratch/georgia'
marker = 'Georgian Rally.json'


def signature(data):
    width,height,fmt = struct.unpack_from('<3I',data,8)
    if fmt!=0x31545844:
        raise ValueError('Expected DXT1')
    pitch=width*2
    value=2166136261^width^(height<<16)^fmt
    for i in range(1,4):
        offset=24+(i*height//16)*pitch+pitch//2
        for b in data[offset:offset+32]:
            value=((value^b)*16777619)&0xffffffff
    return value


def stage_index(data, tiles, stage):
    header,n=struct.unpack_from('<II',data)
    records=dict(struct.iter_unpack('<II',data[8:]))
    if header!=0x31584352 or len(records)!=n:
        raise ValueError('Invalid stage signatures')
    for tile in tiles.values():
        key=signature(tile)
        if key in records:
            raise ValueError('Texture signature already taken')
        records[key]=1<<(stage-1)
    return struct.pack('<II',header,len(records))+b''.join(
        struct.pack('<II',*item) for item in sorted(records.items()))


def compile_assets(zig):
    scratch.mkdir(parents=True,exist_ok=True)
    env=os.environ.copy()
    env['ZIG_GLOBAL_CACHE_DIR']=str(scratch/'cache')
    env['ZIG_LOCAL_CACHE_DIR']=str(scratch/'local')
    if subprocess.check_output([zig,'version'],env=env,text=True).strip()!='0.13.0':
        raise ValueError('Use Zig 0.13.0')
    subprocess.run([zig,'cc','-target','x86-windows-gnu','-shared','-O2','-s',
                    '-DRCX_GEORGIA','-DRCX_CONTROLS','rcx.c','-o',scratch/'rcx8.dll','-ld3d8','-luuid','-luser32'],
                   cwd=work/'renderer',env=env,check=True)
    csc=Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    exe=scratch/'materials.exe'
    subprocess.run([csc,'/nologo','/codepage:65001','/optimize+','/main:Materials',
                    '/r:System.Drawing.dll','/out:'+str(exe),here/'Materials.cs',here/'RallyArt.cs',here/'BuildingArt.cs',here/'StageMenu.cs',
                    work/'codec/DxtCodec.cs'],check=True)
    subprocess.run([exe,scratch,here/'sabaduri.png'],check=True)


def with_controls(payload):
    """Call the mod's input update once after native DirectInput polling."""
    raw=bytearray(payload)
    # This optional frame callback is normally empty. Leave the shared
    # return at 445f80 intact. Only the post-poll call enters the new slot.
    if (raw[0x110cb:0x110d5]!=bytes.fromhex('e8 00 ef ff ff e8 ab 4e 03 00') or
        raw[0x45f80:0x45f90]!=b'\xc3'+b'\x90'*15 or
        raw[0xa6116:0xa6124]!=b'CreateRally8@4' or raw[0xa6126:0xa612f]!=b'rcx8.dll\0'):
        raise ValueError('Expected the supported graphics launcher before adding controls')
    raw[0x110d1]=0xac
    raw[0x45f81:0x45f8a]=bytes.fromhex('6a ff ff 15 44 12 4a 00 c3')
    return bytes(raw)


def launcher(path):
    raw=bytearray(path.read_bytes())
    # Two unused records in the 36-entry table. Neither the original 24 IDs
    # nor their filenames change. Only the two profile executables are built.
    if len(raw)!=851968 or raw[0xb7c20:0xb7c36]!=b'scottish6\0\0\0scottish5\0':
        raise ValueError('Unexpected game version')
    # A base installation made by 2.6 already has the input callback.
    if raw[0x110d1]==0xac:
        old=bytearray(raw)
        old[0x110d1]=0xab
        old[0x45f81:0x45f8a]=bytes([0x90])*9
        if with_controls(old)!=raw:
            raise ValueError('Unknown input callback')
        raw=old
    # Profiles can start from either side of the 3.2.7 tyre plume update.
    norm=bytearray(raw)
    if norm[0xa1d18:0xa1d1c]==struct.pack('<f',3.6):
        struct.pack_into('<f',norm,0xa1d18,2.8)
    struct.pack_into('<f',norm,0xa12b0,16/9)
    if sha256(norm).hexdigest()!='f4b6239992137f733aaa93e1aefe0d0821752fd1c5184b6df69e80c25c89ba7d':
        raise ValueError('Build this profile from the supported graphics mod')
    struct.pack_into('<f',raw,0xa1d18,3.6)
    raw[0xb7c2c:0xb7c36]=courses[25].encode('ascii')+b'\0'
    raw[0xb7c20:0xb7c2a]=courses[26].encode('ascii')+b'\0'
    struct.pack_into('<f',raw,0xb74f8+60+32,2.562)
    struct.pack_into('<f',raw,0xb74f8+32,6.166)
    return with_controls(raw)


def pack_track(template, points, faces, tiles, slot):
    a=Archive(template)
    entries={e.name.lower():e for e in a.files}
    replace={entries[k]:v for k,v in tiles.items()}
    cfg=entries['config.cfg']
    replace[cfg]=race.config(a.read(cfg),points,turtle=slot==courses[26])
    replace[entries['scottish2.map']]=mesh.encode(faces,StageMesh(template).names)
    # RCX object paths have fixed-width names. Re-key the directory and
    # every internal reference, including those in compressed sky objects.
    def rename(data):
        return re.sub(rb'scottish2',slot.encode('ascii'),data,flags=re.I)
    for e in a.files:
        if e.name.lower().endswith(('.tex','.map')):
            continue
        data=replace.get(e) or a.read(e)
        if b'scottish2' in data.lower():
            replace[e]=rename(data)
    packed=a.build(replace)
    result=rename(packed[:a._start])+packed[a._start:]
    test=Archive(result)
    if not any(e.name==slot+'.map' for e in test.files):
        raise ValueError('Missing map')
    return result


def generate(data):
    routes={25:road.centreline(),26:road.centreline('turtle')}
    index=(data/'RCX-Grass/stages.bin').read_bytes()
    atlas=(data/'RCX-Grass/woods.bin').read_bytes()
    assets={}
    for number,slot in courses.items():
        points=routes[number]
        turtle=number==26
        prefix='turtle-' if turtle else ''
        sites=buildings.Settlement(points) if turtle else None
        faces,ground=mesh.terrain(points,'turtle' if turtle else 'sabaduri',sites)
        print(slot,len(points),'knots,',len(faces),'triangles',flush=True)
        tiles={k:(scratch/(prefix+name+'.tex')).read_bytes() for k,name in
               [('tex03420.tex','road'),('tex03713.tex','shoulder'),('tex03701.tex','ground')]}
        index=stage_index(index,tiles,number)
        assets.update(scenery.build(points,ground,number,sites))
        if turtle:
            # Keep the north-up map and DEM in geographic coordinates. In RCX
            # the camera's right vector is (dz,-dx), so west is positive X.
            # Reflect all world layers together, never the order of the knots.
            points=[(-x,y,z) for x,y,z in points]
            faces.extend(sites.geometry())
            def reflect(v):
                return (-v[0],*v[1:])
            faces=[(kind,reflect(b),reflect(a),reflect(c)) for kind,a,b,c in faces]
            faces.extend(sites.solids())
            tiles[mesh.BUILDING_TILE]=(scratch/'turtle-buildings.tex').read_bytes()
        trees,canopies=mesh.forest(assets[f'RCX-Grass/{number}.woods'],atlas)
        signs,boards=markers.build(points,turtle)
        faces.extend(trees)
        faces.extend(signs)
        print(len(trees),'tree and collision faces,',len(signs),'roadside marker faces',flush=True)
        tiles.update(canopies)
        tiles['scot flag 2.tex']=boards
        assets['Levels/'+slot+'.rcx']=pack_track(data/'Levels/scottish2.rcx',points,faces,tiles,slot)
        assets['Pacenotes/'+slot+'.pn']=race.pacenotes(points,turtle=turtle)
    assets['RCX-Grass/stages.bin']=index
    assets.update(menu.build(data,routes[25],scratch,routes[26]))
    assets.update(button.build(scratch/'materials.exe',routes[25],routes[26]))
    print('Stage assets:',len(assets),sum(map(len,assets.values())),'bytes',flush=True)
    return {'Data/'+name:buf for name,buf in assets.items()}


def solid_stage(path, plant_dir):
    """Build a private map copy for a profile based on the older graphics mod."""
    from tree_collision import add_trunks
    from verify_trees import verify
    from grass_points import TRACKS
    name=path.stem.lower().removesuffix('_arcade')
    index=TRACKS.index(name)+1
    plants=(plant_dir/f'{index:02d}.woods').read_bytes()
    source=Archive(path)
    entry,=[e for e in source.files if e.name.lower().endswith('.map')]
    original=source.read(entry)
    updated=add_trunks(original,plants)
    verify(original,updated,plants)
    return source.build({entry:updated})


def build(game, dest, zig, share):
    game=game.resolve()
    dest=dest.resolve()
    if dest.exists() or game in dest.parents or dest in game.parents:
        raise ValueError('Choose a new, separate game folder')
    if not (game/'Data/RCX-Grass/woods.bin').is_file() or (game/marker).exists():
        raise ValueError('Use the graphics mod as the source for this profile')
    outputs={k:launcher(game/k) for k in ('Rally.exe','Rally4K.exe')}
    compile_assets(zig)
    outputs['rcx8.dll']=(scratch/'rcx8.dll').read_bytes()
    outputs.update(generate(game/'Data'))
    for rel in outputs:
        if (game/rel).exists() and (any(s in rel.lower() for s in (*courses.values(),'georgia','rcx-grass/25.','rcx-grass/26.','stagegeo'))):
            raise ValueError('A source asset already uses '+rel)
    shared=[]
    written={}
    installed=game/'RCX Graphics Backup/Installed.txt'
    solid=installed.is_file() and installed.read_text(encoding='utf-8-sig').splitlines()[0] in ('RCX 2.5.1','RCX 2.6.0')
    dest.mkdir()
    for src in [*game.glob('*'),*(game/'Data').rglob('*')]:
        rel=src.relative_to(game).as_posix()
        if not src.is_file() or rel in outputs or src.suffix.lower() in ('.log','.lnk'):
            continue
        if not rel.startswith('Data/') and src.suffix.lower() not in ('.dll','.asi','.txt'):
            continue
        if src.resolve()!=src or src.is_symlink():
            raise ValueError('Linked source file '+rel)
        target=dest/rel
        target.parent.mkdir(parents=True,exist_ok=True)
        if (not solid and rel.startswith('Data/Levels/') and src.suffix.lower()=='.rcx' and
                src.stem.lower()!='carfloor'):
            payload=solid_stage(src,game/'Data/RCX-Grass')
            with target.open('xb') as f:
                f.write(payload)
            written[rel]=sha256(payload).hexdigest()
        elif share and src.suffix.lower()=='.rcx' and rel.startswith(('Data/Levels/','Data/Cars/')):
            os.link(src,target)
            shared.append(rel)
        else:
            shutil.copyfile(src,target)
    for rel,payload in outputs.items():
        path=dest/rel
        path.parent.mkdir(parents=True,exist_ok=True)
        with path.open('xb') as f:
            f.write(payload)
        if path.read_bytes()!=payload:
            raise IOError(path)
    (dest/marker).write_text(json.dumps({'stage':courses[25],'stages':list(courses.values()),'shared_archives':shared,
        'generated':written | {k:sha256(v).hexdigest() for k,v in outputs.items()}},indent=2))
    from georgia.verify import verify_profile
    print(verify_profile(dest),flush=True)
    print(dest,len(shared),'unchanged archives shared',flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game',type=Path,required=True,help='Supported modded game')
    parser.add_argument('--destination',type=Path,required=True,help='New separate profile')
    parser.add_argument('--zig',default='zig')
    parser.add_argument('--share-archives',action='store_true',help='Use hard links for immutable stock level and car archives on the same volume')
    args=parser.parse_args()
    zig=str(Path(args.zig).resolve()) if Path(args.zig).is_file() else args.zig
    build(args.game,args.destination,zig,args.share_archives)
