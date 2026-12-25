"""Build the standalone Windows graphics installer using the local renderer and art."""
from pathlib import Path
import gzip
import argparse
from concurrent.futures import ProcessPoolExecutor
from itertools import repeat
from hashlib import sha256
import os
import subprocess
import sys
import zipfile

src = Path(__file__).resolve().parent
work = src.parent
sys.path.insert(0,str(work))
scratch = work/'installer_scratch'
out = work.parent/'outputs'
compiler = Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
bundle = scratch/'scenery.zip'
optional = scratch/'georgia.zip'
codec = ['BuildTextures','BuildTerrain','BuildVegetation','Terrain','Meadow','Canopy',
         'DxtCodec','Skyline','LeafLitter','RoadSurface','WoodMaterials']


def original_data(folder):
    """Select the supported unmodified archives, including setup's own backup."""
    from archive_jobs import original_archives
    expected = original_archives()
    if len(expected) != 93:
        raise ValueError('Incomplete release recipe')
    folder = folder.resolve()
    if (folder/'RCX Graphics Backup/Installed.txt').is_file():
        folder = folder/'RCX Graphics Backup/Original'
    for name,digest in expected.items():
        path = folder/name
        if not path.is_file() or sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f'Missing or unsupported game archive: {path}')
    return folder/'Data'


def generate_stage(number, levels, target):
    import grass_points
    import grass_spread
    import woods
    grass_points.build(number, levels, target)
    grass_spread.build(number, levels, target, target)
    woods.build(number, levels, target, target.parent.parent/'audit')
    return number


def from_game(folder, zig):
    """Generate the scenery and compile the renderer without an installed mod."""
    import archive_jobs
    from texinfo import materials
    data = original_data(folder)
    version = subprocess.check_output([zig,'version'],text=True).strip()
    if version != '0.13.0':
        raise ValueError(f'Use Zig 0.13.0 for this renderer. Got {version}.')
    build_dir = scratch/'source'
    target = build_dir/'Data/RCX-Grass'
    target.mkdir(parents=True,exist_ok=True)
    (build_dir/'audit').mkdir(exist_ok=True)
    dll = build_dir/'rcx8.dll'
    subprocess.run([zig,'cc','-target','x86-windows-gnu','-shared','-O2','-s',
                    'rcx.c','-o',dll,'-ld3d8','-luuid'],cwd=work/'renderer',check=True)
    if b'CreateRally8@4\0' not in dll.read_bytes():
        raise ValueError('The renderer did not export the expected Direct3D entry point.')
    # The placement algorithms only need stock stage meshes, routes, objects
    # and colour samples. No intermediate HD installations are required.
    archive_jobs.extract(data)
    materials.review(materials.catalogue())
    levels = data/'Levels'
    with ProcessPoolExecutor(max_workers=5) as pool:
        for i in pool.map(generate_stage,range(1,25),repeat(levels),repeat(target)):
            print(f'Generated scenery for course {i:02d}',flush=True)
    payload(build_dir, built_here=True)


def payload(reference, built_here=False):
    # Only original art, generated scenery placements and the custom renderer.
    # No player settings, unmodified game resources or launcher binaries.
    plan = gzip.decompress((src/'recipe.tsv.gz').read_bytes())
    scratch.mkdir(exist_ok=True)
    pending = scratch/'scenery.tmp'
    with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        z.writestr('recipe',plan)
        for row in plan.decode('ascii').splitlines():
            if row.startswith('G\t'):
                _,name,digest = row.split('\t')
                if name.endswith('/woods.bin'):
                    continue
                data = (src/'signatures.bin' if name.endswith('/stages.bin') else reference/name).read_bytes()
                if sha256(data).hexdigest()!=digest:
                    raise ValueError(f'Scenery differs from frozen release at {name}')
                z.writestr(name,data)
        for item in ('trees.png','ground.png'):
            z.write(work/'woodland'/item,item,compress_type=zipfile.ZIP_STORED)
        dll = (reference/'rcx8.dll').read_bytes()
        if not built_here and sha256(dll).hexdigest()!='9ea89c14b81ce13147b6d65862af3630df20e949d2c0384ee6455af42e8dd361':
            raise ValueError('This release requires the tested 2.4 renderer')
        z.writestr('rcx8.dll',dll)
        z.write(work/'RallyHD/Data/RCX-Graphics.ini','Data/RCX-Graphics.ini')
    pending.replace(bundle)
    print('Packed',bundle.stat().st_size,'bytes')


def digest_source():
    digest = sha256(bundle.read_bytes()).hexdigest()
    extra = sha256(optional.read_bytes()).hexdigest() if optional.exists() else ''
    marker = scratch/'Digest.cs'
    marker.write_text('internal static class Release { internal const string Hash="'+digest+
                      '"; internal const string Georgia="'+extra+'"; }\n')
    return marker


def build_stage(game, zig):
    from georgia_pack import pack
    original = original_data(game).parent
    language_dir = original/'Data'
    if not (language_dir/'English.txt').is_file():
        language_dir = game/'Data'
    tool = scratch/'StageSource.exe'
    inputs = [work/'codec'/(name+'.cs') for name in codec]+[src/name for name in
             ('Assets.cs','Archive.cs','Georgia.cs','GeorgiaSource.cs')]+[digest_source()]
    subprocess.run([compiler,'/nologo','/codepage:65001','/optimize+','/platform:x64',
                    '/main:GeorgiaSource','/define:BUILD_TEMPLATE','/r:System.Drawing.dll',
                    '/r:System.Windows.Forms.dll','/r:System.Web.Extensions.dll',
                    '/r:System.IO.Compression.dll','/r:System.IO.Compression.FileSystem.dll',
                    '/resource:'+str(bundle)+',payload','/out:'+str(tool)]+inputs,check=True)
    pack([tool],original,language_dir,optional,zig)


def compile_setup():
    if not optional.is_file():
        raise ValueError('Rebuild setup with --game to include Georgian Rally.')
    marker = digest_source()
    output = out/'Rally Xtreme Graphics Setup.exe'
    out.mkdir(exist_ok=True)
    inputs = [work/'codec'/(name+'.cs') for name in codec]+sorted(src.glob('*.cs'))+[marker]
    args = [compiler,'/nologo','/codepage:65001','/optimize+','/platform:x64','/main:Program',
            '/r:System.Drawing.dll','/r:System.Windows.Forms.dll','/r:System.Web.Extensions.dll',
            '/r:System.IO.Compression.dll','/r:System.IO.Compression.FileSystem.dll',
            '/target:winexe','/win32manifest:'+str(src/'app.manifest')]
    icon = scratch/'Rally.ico'
    subprocess.run(args+['/out:'+str(scratch/'Icon.exe')]+inputs,check=True)
    subprocess.run([scratch/'Icon.exe','--icon',icon],check=True)
    subprocess.run(args+['/win32icon:'+str(icon),'/resource:'+str(bundle)+',payload',
                         '/resource:'+str(optional)+',georgia','/out:'+str(output)]+inputs,check=True)
    print(output,output.stat().st_size,sha256(output.read_bytes()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference',nargs='?',type=Path,help='Verified 2.4 mod folder')
    parser.add_argument('--game',type=Path,help='Original game folder, or an installation with its restore backup')
    parser.add_argument('--zig',default='zig',help='Path to Zig 0.13.0 for --game')
    parser.add_argument('--reuse-scenery', action='store_true',help='Use verified cached base scenery with --game')
    parser.add_argument('--pack-only',action='store_true',help='Build the payload without compiling setup')
    args = parser.parse_args()
    if args.reference and not args.game:
        if (args.reference/'RCX Graphics Backup/Installed.txt').is_file():
            args.game = args.reference
        elif args.pack_only or optional.is_file():
            # Keep the original positional cache-refresh workflow available.
            payload(args.reference)
            if not args.pack_only:
                compile_setup()
            return
        else:
            parser.error('Supply --game for the first Georgian Rally build.')
    if args.game:
        zig = str(Path(args.zig).resolve()) if Path(args.zig).is_file() else args.zig
        if args.reference:
            payload(args.reference)
        elif not args.reuse_scenery:
            from_game(args.game,zig)
        elif not bundle.is_file():
            parser.error('No cached base scenery. Omit --reuse-scenery.')
        build_stage(args.game,zig)
    elif args.reuse_scenery:
        parser.error('Pass --game with the original installation for the optional course.')
    elif not bundle.is_file():
        parser.error('No cached scenery. Provide --game.')
    if not args.pack_only:
        compile_setup()


if __name__=='__main__':
    main()
