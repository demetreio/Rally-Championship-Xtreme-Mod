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
import tempfile
import zipfile

src = Path(__file__).resolve().parent
work = src.parent
sys.path.insert(0,str(work))
scratch = work/'installer_scratch'
out = work.parent/'outputs'
compiler = Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
bundle = scratch/'scenery.zip'
optional = scratch/'georgia.zip'
collisions = scratch/'collisions.zip'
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


def compile_renderer(build_dir,zig):
    build_dir.mkdir(parents=True,exist_ok=True)
    dll = build_dir/'rcx8.dll'
    env = os.environ.copy()
    env['ZIG_GLOBAL_CACHE_DIR'] = str(scratch/'georgia/cache')
    env['ZIG_LOCAL_CACHE_DIR'] = str(scratch/'georgia/local')
    subprocess.run([zig,'cc','-target','x86-windows-gnu','-shared','-O2','-s',
                    '-DRCX_CONTROLS','rcx.c','-o',dll,'-ld3d8','-luuid','-luser32'],cwd=work/'renderer',check=True,env=env)
    if b'CreateRally8@4\0' not in dll.read_bytes():
        raise ValueError('The renderer did not export the expected Direct3D entry point.')


def refresh_renderer(zig):
    # Reuse only the verified placement data. Keep the native renderer current
    # so both installation modes draw the solid trees even with props off.
    with tempfile.TemporaryDirectory(dir=scratch,prefix='Base renderer ') as tmp:
        root = Path(tmp)
        compile_renderer(root,zig)
        with zipfile.ZipFile(bundle) as old:
            for row in gzip.decompress((src/'recipe.tsv.gz').read_bytes()).decode('ascii').splitlines():
                if row.startswith('G\t'):
                    name = row.split('\t')[1]
                    if name.endswith(('/stages.bin','/woods.bin')):
                        continue
                    target = root/name
                    target.parent.mkdir(parents=True,exist_ok=True)
                    target.write_bytes(old.read(name))
        pack_scenery(root)


def from_game(data, zig):
    """Generate the scenery and compile the renderer without an installed mod."""
    import archive_jobs
    from texinfo import materials
    build_dir = scratch/'source'
    target = build_dir/'Data/RCX-Grass'
    target.mkdir(parents=True,exist_ok=True)
    (build_dir/'audit').mkdir(exist_ok=True)
    compile_renderer(build_dir,zig)
    # The placement algorithms only need stock stage meshes, routes, objects
    # and colour samples. No intermediate HD installations are required.
    archive_jobs.extract(data)
    materials.review(materials.catalogue())
    levels = data/'Levels'
    with ProcessPoolExecutor(max_workers=5) as pool:
        for i in pool.map(generate_stage,range(1,25),repeat(levels),repeat(target)):
            print(f'Generated scenery for course {i:02d}',flush=True)
    pack_scenery(build_dir)


def pack_scenery(build_dir):
    # Only original art, generated scenery placements and the custom renderer.
    # No player settings, unmodified game resources or launcher binaries.
    plan = gzip.decompress((src/'recipe.tsv.gz').read_bytes())
    scratch.mkdir(exist_ok=True)
    pending = scratch/'scenery.tmp'
    with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        z.writestr('recipe',plan)
        for name in ('woodland-3.2.7.tsv','woodland-3.3.0.tsv'):
            z.writestr(name,(src/name).read_text(encoding='ascii').strip())
        for row in plan.decode('ascii').splitlines():
            if row.startswith('G\t'):
                _,name,digest = row.split('\t')
                if name.endswith('/woods.bin'):
                    continue
                data = (src/'signatures.bin' if name.endswith('/stages.bin') else build_dir/name).read_bytes()
                if sha256(data).hexdigest()!=digest:
                    raise ValueError(f'Scenery differs from frozen release at {name}')
                z.writestr(name,data)
        for item in ('trees.png','ground.png'):
            z.write(work/'woodland'/item,item,compress_type=zipfile.ZIP_STORED)
        z.write(build_dir/'rcx8.dll','rcx8.dll')
        z.write(src/'RCX-Graphics.ini','Data/RCX-Graphics.ini')
    pending.replace(bundle)
    print('Packed',bundle.stat().st_size,'bytes')


def digest_source():
    digest = sha256(bundle.read_bytes()).hexdigest()
    extra = sha256(optional.read_bytes()).hexdigest() if optional.exists() else ''
    solid = sha256(collisions.read_bytes()).hexdigest() if collisions.exists() else ''
    marker = scratch/'Digest.cs'
    marker.write_text('internal static class Release { internal const string Hash="'+digest+
                      '"; internal const string Georgia="'+extra+'"; internal const string Collisions="'+solid+'"; }\n')
    return marker


def compile_source_tool():
    tool = scratch/'StageSource.exe'
    inputs = [work/'codec'/(name+'.cs') for name in codec]+[src/name for name in
             ('Assets.cs','Archive.cs','Georgia.cs','GeorgiaSource.cs','TreeCollision.cs',
              'Impreza.cs','ImprezaMesh.cs','ImprezaLivery.cs','ImprezaSlot.cs',
              'Mustang.cs','MustangMesh.cs','MustangBody.cs','MustangPaint.cs','MustangCabin.cs')]+[digest_source()]
    subprocess.run([compiler,'/nologo','/codepage:65001','/optimize+','/platform:x64',
                    '/main:GeorgiaSource','/define:BUILD_TEMPLATE','/r:System.Drawing.dll',
                    '/r:System.Windows.Forms.dll','/r:System.Web.Extensions.dll',
                    '/r:System.IO.Compression.dll','/r:System.IO.Compression.FileSystem.dll',
                    '/resource:'+str(bundle)+',payload','/out:'+str(tool)]+inputs,check=True)
    return tool


def build_stage(game, data, zig):
    from georgia_pack import pack
    original = data.parent
    language_dir = data
    if not (language_dir/'English.txt').is_file():
        language_dir = game/'Data'
    tool = compile_source_tool()
    pack([tool],original,language_dir,optional,zig)
    import solid_pack
    with tempfile.TemporaryDirectory(dir=scratch,prefix='Stage templates ') as tmp:
        subprocess.run([tool,original,tmp,'--levels'],check=True)
        solid_pack.package(Path(tmp),bundle,collisions)


def compile_setup():
    if not all(path.is_file() for path in (bundle, optional, collisions)):
        raise ValueError('Missing cached installer inputs. Build with --game first.')
    marker = digest_source()
    output = out/'RCX-Mod-Setup.exe'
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
                         '/resource:'+str(optional)+',georgia','/resource:'+str(collisions)+',collisions',
                         '/out:'+str(output)]+inputs,check=True)
    print(output,output.stat().st_size,sha256(output.read_bytes()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game', type=Path,
                        help='Game folder for a full build. Omit for a setup-only rebuild using cached inputs.')
    parser.add_argument('--zig', default='zig', help='Path to Zig 0.13.0 for --game')
    parser.add_argument('--reuse-scenery', action='store_true',
                        help='Reuse cached scenery placements when building with --game')
    args = parser.parse_args()
    if args.reuse_scenery and not args.game:
        parser.error('--reuse-scenery requires --game.')
    if args.game:
        if args.reuse_scenery and not bundle.is_file():
            parser.error('No cached base scenery. Omit --reuse-scenery for the first build.')
        zig = str(Path(args.zig).resolve()) if Path(args.zig).is_file() else args.zig
        version = subprocess.check_output([zig, 'version'], text=True).strip()
        if version != '0.13.0':
            parser.error(f'Use Zig 0.13.0 for this renderer. Got {version}.')
        data = original_data(args.game)
        if args.reuse_scenery:
            refresh_renderer(zig)
        else:
            from_game(data, zig)
        build_stage(args.game, data, zig)
    compile_setup()


if __name__ == '__main__':
    main()
