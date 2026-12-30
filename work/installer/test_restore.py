"""Install the standalone EXE beside disposable game files and verify exact recovery."""
import argparse
import gzip
import hashlib
import math
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[2]
scratch = root/'work/installer_scratch'
sys.path.insert(0, str(root/'work'))
from archive_jobs import original_archives
from dirt_signatures import fingerprint
from georgia import verify
from texinfo.rcx import Archive

LANGUAGES = tuple(f'Data/{language}.txt'
                  for language in ('English', 'French', 'German', 'Italian', 'Spanish'))
CONFIG = 'Data/xtreme.cfg'
CD_LAUNCHER = 'efc94948966ffe14b5dcfef6ea2b712db6f1e817b044dd0823c7425fa231a355'
KENYA = 'Data/Levels/Kenya2.rcx'
RETAIL_KENYA = '6c986d5155ccddda7a5911e110383c528e7e0925ea8be43bdb683f21dd04899d'
BACKUP = 'RCX Graphics Backup'
SETUP_340 = '9b1e75e531743b6e481c1220df555cc2b2a7dd1e61feb4858c18da5d4a11fe3c'
RENDERER_340 = '5ff2e89fae3d1c9c92e97b3528112a159e11fcdbecd48df01f52acf61ed6d469'
SETUP_350 = '6086cfdbeea538056d54ac85bd593adc303e218fc2f16ad7534efae6b366d81f'
RENDERER_350 = 'a4deb29141023b7963f2f782d772818a14ee9b01633326a4ccc187fdc247d2de'
GEORGIA_RENDERER_350 = '2153a4076f9ed679e4b04a780cb4127932de8df3dcbe08e3a5fd1b542b6d99c9'
MUSTANG_350 = {
    'Data/Cars/ford mustang65.rcx': '0111ee3b415e742fa41b5c5544cac3eaf0fc09b2ecea3e9a96343fecd79725a6',
    'Data/Cars/ford mustang65_arcade.rcx': '884181df0cc0bb66f2823dd9f65aed83d0f98f818ed0abf246ef6c238fd912c3',
}
SETUP_351 = '66f46c3e6242825813c5f3b1f0b7226d8b287eb9a231c4956c1e692102431c10'
RENDERER_351 = '72e1f6406ee1c390a53984fc662bcb8711aad200169f057d2df9499c8bb7f61d'
GEORGIA_RENDERER_351 = 'e17b212e851f4fb4c3b45bca72c3199eee529cbd388272a170750a6ae5a37b7c'
MUSTANG_351 = {
    'Data/Cars/ford mustang65.rcx': 'a4cd4ddc772e5b4f974d2d5523625cc1a2e343fa2cad1c965e2d77b506961d9c',
    'Data/Cars/ford mustang65_arcade.rcx': '7c53fdb52f92ef8b7b3e30af525f2d6d81abc2317a6db72d9dbb0b4cf7cd47d7',
}
SETUP_352 = '7faea45f0110dd540e0c4202525ae53dfa30d105860272a4632ca81c240badee'
RENDERER_352 = '1b9113a429c8fa2730d4df1afe10f970ce33a4834a7129856816d8b11b4def2b'
GEORGIA_RENDERER_352 = '1e1e443ebb2f350cc6460558d8f549b62acc2c1dcfc9ec0d6d188832cfcae83a'
PREVIOUS_SETUPS = {
    SETUP_340: ('3.4.0', RENDERER_340, RENDERER_340),
    SETUP_350: ('3.5.0', RENDERER_350, GEORGIA_RENDERER_350),
    SETUP_351: ('3.5.1', RENDERER_351, GEORGIA_RENDERER_351),
    SETUP_352: ('3.5.2', RENDERER_352, GEORGIA_RENDERER_352),
}
STRATOS_INTERIOR = 'd07f562c64898bbc648751357383a1c974bd4f245150a8ff9e0e5e11795c9bb7'
DONORS = {'impreza': 'subaru impreza01', 'mustang': 'lancia stratos'}
MODELS = {'impreza': 'subaru impreza04', 'mustang': 'ford mustang65'}
SUFFIX = {('impreza',): '04', ('mustang',): '65', ('impreza', 'mustang'): '30'}
MUSTANG_POWER = struct.pack('<f', 1.15 * 271 / 270)
DEFAULT = ('cars', 'stages', 'trees', '4k', 'controls')
PARTS = {
    'base': DEFAULT,
    'georgia': (*DEFAULT, 'georgia'),
    'core': ('core',),
    'controls': ('controls',),
    'cars': ('cars',),
    'mixed': ('stages', '4k'),
    'georgia-only': ('georgia',),
    'impreza': ('impreza',),
    'mustang': ('mustang',),
    'pair': ('4k', 'impreza', 'mustang'),
    'complete': (*DEFAULT, 'georgia', 'impreza', 'mustang'),
}
GROUPS = {'both': ('base', 'georgia'), 'choices': tuple(PARTS)[2:], 'all': tuple(PARTS),
          'garage': ('impreza', 'mustang', 'pair')}


def car_files(stem):
    return (f'Data/Cars/{stem}.rcx', f'Data/Cars/{stem}_arcade.rcx',
            f'Data/CarStats/{stem}.cog', f'Data/Outros/driver_{stem}.rcx',
            f'Data/Outros/codriver_{stem}.rcx')


def progress(suffix):
    return {
        'Data/GlobalData.dat': f'Data/Global{suffix}.dat',
        'Data/SavedGames/SeasonSlot  0.sav': f'Data/Saved{suffix}/SeasonSlot  0.sav',
        'Data/Profiles/ProfileSaveMap.map': f'Data/Garage{suffix}/ProfileSaveMap.map',
        'Data/Profiles/ProfileSlot  0/ProfileSlot  0.ppf': f'Data/Garage{suffix}/ProfileSlot  0/ProfileSlot  0.ppf',
        'Data/Replays/track_0.rec': f'Data/Clips{suffix}/track_0.rec',
        'Data/RallyRecords.dat': f'Data/Rally{suffix}.dat',
        'Data/TrackRecords.dat': f'Data/Track{suffix}.dat',
        'Data/TrackTimes.dat': f'Data/Times{suffix}.dat',
    }


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def inventory(folder, skip_backup=False):
    return {f.relative_to(folder).as_posix(): digest(f)
            for f in folder.rglob('*') if f.is_file()
            and not (skip_backup and (folder/BACKUP) in f.parents)}


def compare(label, actual, expected):
    diff = sorted(k for k in actual.keys() | expected.keys() if actual.get(k) != expected.get(k))
    if diff:
        raise RuntimeError(f'{label} differs at {len(diff)} files: {diff[:8]}')


def upgrades(parts):
    """Derive the requested file set from the build manifests, independently of setup."""
    result = {}
    with zipfile.ZipFile(scratch/'scenery.zip') as archive:
        for name in ('rcx8.dll', 'Data/RCX-Graphics.ini'):
            result[name] = hashlib.sha256(archive.read(name)).hexdigest()
    recipe = gzip.decompress((root/'work/installer/recipe.tsv.gz').read_bytes())
    for line in recipe.decode('ascii').splitlines():
        fields = line.split('\t')
        if fields[0] == 'A':
            _, name, _, after = fields
            component = 'cars' if name.startswith('Data/Cars/') else 'stages'
            if component in parts:
                result[name] = after
        elif fields[0] == 'G':
            _, name, after = fields
            if 'stages' in parts or ('georgia' in parts and name.endswith('/woods.bin')):
                result[name] = after
    if 'trees' in parts:
        with zipfile.ZipFile(scratch/'collisions.zip') as archive:
            rows = archive.read('manifest').decode('ascii').splitlines()
        if len(rows) != 37:
            raise RuntimeError('Missing tree collision builds')
        for row in rows:
            name, _, template, after, _ = row.split('\t')
            if result.get(name) != template:
                raise RuntimeError('Unexpected tree collision template for ' + name)
            result[name] = after
    if 'georgia' in parts:
        with zipfile.ZipFile(scratch/'georgia.zip') as archive:
            rows = archive.read('manifest').decode('ascii').splitlines()
        for row in rows:
            name, _, after = row.split('\t')
            result[name] = after
    return result


def check_car_launcher(data, original, cars):
    """Both the relocated table and the original records must retain every stock car."""
    retail = len(original) == 770048
    stock = 0xaa0a0 if retail else 0xbaa00
    accessor = 0x76bb2 if retail else 0x776b2
    total = 28 + len(cars)
    pe = struct.unpack_from('<I', original, 60)[0]
    count = struct.unpack_from('<H', original, pe + 6)[0]
    section = pe + 24 + struct.unpack_from('<H', original, pe + 20)[0] + 40*count
    name, size, rva, physical, raw = struct.unpack_from('<8s4I', data, section)
    if (struct.unpack_from('<H', data, pe + 6)[0] != count + 1 or name != b'.rcxcar\0'
            or raw != len(original) or size < total*696 or raw + physical != len(data)):
        raise RuntimeError('Missing or incomplete car section')
    rows = original[stock:stock+28*696]
    if data[stock:stock+len(rows)] != rows or data[raw:raw+len(rows)] != rows:
        raise RuntimeError('A stock car record changed')
    table = 0x400000 + rva
    for at, address in ((accessor, table), (accessor+16, table), (accessor+35, table+total*696)):
        if struct.unpack_from('<I', data, at)[0] != address:
            raise RuntimeError('The new car table is not connected to the game')
    # The 30th slot extends past the previous description array. Test all
    # five lookups including their stock rows and the extra HUD icon space.
    lookups = 0x5200 if 'mustang' in cars else 0x5000
    compact = 0x33dc9 if retail else 0x355ce
    lookup = struct.pack('<3BIBB', 0x8b, 0x0c, 0x85, table+lookups, 3, 0xce if retail else 0xcf)
    base = 0x9e300 if retail else 0xaf22c
    if data[compact:compact+9] != lookup:
        raise RuntimeError('Invalid car description lookup')
    sources = (base, base+112, base+224, 0x9efd8 if retail else 0xaff04, 0xa4260 if retail else 0xb4ae0)
    donors = [26 if car == 'impreza' else 24 for car in cars]
    for i, source in enumerate(sources):
        at = raw + lookups + i*256
        original_rows = original[source:source+112]
        extras = b''.join(original_rows[4*j:4*j+4] for j in donors)
        if data[at:at+total*4] != original_rows + extras:
            raise RuntimeError(f'Invalid relocated lookup {i}')
    icons_end = struct.unpack_from('<I', data, 0x5ecd6 if retail else 0x5fb6d)[0]
    if icons_end != table + lookups + 0x500 + total*4:
        raise RuntimeError('Wrong number of timing icons')
    for index, car in enumerate(cars, 28):
        at = raw + index*696
        slot, group, title, make, stem = struct.unpack_from('<5I', data, at)
        sti = car == 'impreza'
        if (slot != index or group != (3 if sti else 4) or not table <= title < table+size
                or not table <= stem < table+size
                or data[raw+title-table:].split(b'\0', 1)[0] != (b"Impreza STI '04" if sti else b"Mustang GT '65")
                or data[raw+stem-table:].split(b'\0', 1)[0].lower() != MODELS[car].encode()):
            raise RuntimeError(f'Invalid {car} ID, title or archive name')
        if sti:
            donor = 26*696
            if (rows[donor+0x28:donor+0x2c] != struct.pack('<f', 1.20)
                    or data[at+0x28:at+0x2c] != struct.pack('<f', 1.28)
                    or data[at+0xe0:at+0x100] != rows[donor+0xe0:donor+0x100]):
                raise RuntimeError('Expected 320 bhp relative to the stock 300 bhp curve')
        elif (make != struct.unpack_from('<I', rows, 3*696+12)[0]
              or struct.unpack_from('<f', data, at+0x24)[0] != 0
              or data[at+0x28:at+0x2c] != MUSTANG_POWER
              or struct.unpack_from('<f', data, at+0x64)[0] != 1290
              or struct.unpack_from('<8f', data, at+0xe0) != (265, 325, 400, 455, 470, 480, 160, 0)
              or struct.unpack_from('<I', data, at+0x120)[0] != 6
              or data[at+0x12c:at+0x13c] != struct.pack('<4f', 2.78, 1.93, 1.36, 1.0)
              or struct.unpack_from('<2f', data, at+0x2ac) != (4300, 6250)
              or struct.unpack_from('<2f', data, at+0x294) != (6500, 6500)):
            raise RuntimeError('Expected the 271 bhp four-speed Ford')
    sites = ((0x1fe5d, 0x3527b, 0x352a7, 0x352c2, 0x352dd, 0x352ec, 0x35308, 0x35313, 0x3533b, 0x4776e)
             if retail else
             (0x221f3, 0x36b5b, 0x36b87, 0x36ba2, 0x36bbd, 0x36bcc, 0x36be8, 0x36bf3, 0x36c1b, 0x489ce))
    if (any(data[at] != total or original[at] != 28 for at in sites)
            or data[0x1fe8e if retail else 0x22224] != total-1):
        raise RuntimeError(f'The car selector does not cycle all {total} cars')
    globals_at = 0x508c0 if retail else 0x51590
    expected = 0x69f2c0 if retail else 0x6b93e0
    if (rva != (0x2a5000 if retail else 0x2c0000) or size != 0x6000 or
            data[globals_at:globals_at+6] != struct.pack('<BIB', 0xb8, expected, 0xc3)):
        raise RuntimeError('Unsupported car availability flag location')
    suffix = SUFFIX[cars]
    for old, new in (('globaldata.dat', f'global{suffix}.dat'), ('savedgames', f'saved{suffix}'),
                     ('profiles', f'garage{suffix}'), ('replays', f'clips{suffix}'),
                     ('rallyrecords.dat', f'rally{suffix}.dat'), ('trackrecords.dat', f'track{suffix}.dat'),
                     ('tracktimes.dat', f'times{suffix}.dat'), ('replays/track_%d.rec', f'clips{suffix}/track_%d.rec'),
                     ('replays/rtrack_%d.rec', f'clips{suffix}/rtrack_%d.rec')):
        at = original.lower().index(old.encode() + b'\0')
        if not data[at:].lower().startswith(new.encode() + b'\0'):
            raise RuntimeError('Launcher points to the wrong progress at ' + old)


def triangles(indices, stride):
    """Ignore degenerate joins, but catch faces culled on just one render path."""
    faces = []
    for i in range(0, len(indices)-2, stride):
        a, b, c = indices[i:i+3]
        if len({a, b, c}) < 3:
            continue
        if stride == 1 and i % 2:
            a, b = b, a
        faces.append(min((a, b, c), (b, c, a), (c, a, b)))
    return sorted(faces)


def check_steering(part, mesh, start, vertices, animation):
    # A wheel can look correct at rest while having no weights at all.
    joint = 28 if part == 'int steering wheel' else 29
    _, bones, frames = struct.unpack_from('<3I', animation)
    record = 16 + joint*144
    if (bones != 32 or frames < 21 or
            animation[record:record+64].split(b'\0')[0] != part.encode()):
        raise RuntimeError(f'Missing steering animation for {part}')
    binding = struct.pack('<3fI', 1, 0, 0, joint)
    if any(mesh[i+12:i+28] != binding for i in range(start, start+vertices*64, 64)):
        raise RuntimeError(f'Unbound steering vertex in {part}')
    # The first steering sweep goes from one lock through neutral to the other.
    angles = []
    for frame in range(21):
        offset = 16 + bones*144 + frame*(4+bones*16) + 4 + joint*16
        z, w = struct.unpack_from('<2f', animation, offset+8)
        angles.append(2*math.atan2(z, w))
    if (abs(angles[10]) > 1e-4 or angles[0] < 1.55 or angles[-1] > -1.55 or
            any(a <= b for a,b in zip(angles, angles[1:]))):
        raise RuntimeError(f'Unexpected steering sweep for {part}')


def check_mustang_part(path, part, mesh, origin, paths, groups, start, vertices):
    """Check the generated surfaces independently of the retained mechanical rig."""
    arcade = path.stem.endswith('_arcade')
    cockpit = ('dashboard', 'steering wheel', 'int steering wheel')
    if part not in (*cockpit, 'body', 'body_hr', 'windows', 'interior', 'wing', 'bonnet',
                    'engine bay', 'headlamp l', 'headlamp r', 'brakelight l', 'brakelight r'):
        return
    expected = 'interior.tex' if part in cockpit else 'exterior.tex'
    if paths != [(path.stem + '\\' + expected).encode(), b'']:
        raise RuntimeError(f'Wrong Mustang material for {part} in {path.name}')
    flags = [struct.unpack_from('<I', mesh, 32+57*i+12)[0] for i in range(groups)]
    if flags != sorted(flags, reverse=True):
        raise RuntimeError(f'Mustang materials out of order on {part} in {path.name}')
    if arcade and part == 'body' and set(flags) != {0x300e, 0x3006}:
        raise RuntimeError('Expected arcade glass and paint without race lighting')
    for i in range(groups):
        offset = 32 + 57*i
        if struct.unpack_from('<I', mesh, offset+4)[0] != 0:
            raise RuntimeError(f'Untextured Mustang surface on {part} in {path.name}')
    points = []
    for i in range(vertices):
        x, y, z, diffuse, u, v = struct.unpack_from('<3f28xI4x2f', mesh, start+64*i)
        if diffuse != 0xffffffff or not (0 <= u <= 1 and 0 <= v <= 1):
            raise RuntimeError(f'Invalid diffuse colour or UV on {part} in {path.name}')
        points.append((x+origin[0], -y-origin[1], z+origin[2]))
    if part == 'wing' and any(abs(x) > .026 or h < .88 or z < 2.35 for x,h,z in points):
        raise RuntimeError('Detachable trim includes part of the Mustang trunk')
    if part in ('body', 'body_hr'):
        # Ignore the detachable wing altogether. The lid must still have
        # continuous metal from glass to tail, even across UV boundaries.
        n = struct.unpack_from('<I', mesh, 20)[0]
        indices = struct.unpack_from(f'<{n}H', mesh, start+64*vertices)
        edges = {}
        deck = set()
        for i in range(0,n,3):
            face = [tuple(round(c,4) for c in points[k]) for k in indices[i:i+3]]
            panel = all(h >= .93 and z >= 1.84 and abs(x) <= .75 for x,h,z in face)
            for a,b in zip(face, face[1:]+face[:1]):
                edge = tuple(sorted((a,b)))
                edges[edge] = edges.get(edge, 0)+1
                if panel:
                    deck.add(edge)
        # The showroom merges the roof lining into the body, adding
        # one inward-facing neighbour along the base of the rear glass.
        def neighbours(a, b):
            return 3 if arcade and a[2] == b[2] == 1.84 else 2
        if (not any(a[0] == b[0] == 0 for a,b in deck) or
                any(edges[edge] != neighbours(*edge) for edge in deck)):
            raise RuntimeError(f'Open Mustang trunk seam on {part} in {path.name}')
    # The external race camera omits the cockpit mesh. Test both seats
    # independently in the showroom, chase and interior draw paths.
    if part in ('body', 'body_hr', 'interior'):
        for side in (-1, 1):
            back = {(x, h, z) for x, h, z in points if .09 < side*x < .5
                    and .33 < z < .57 and .7 < h < 1.1}
            if len(back) < 20 or max(h for x, h, z in back) < 1.0:
                raise RuntimeError(f'Missing Mustang seat back on side {side} in {path.name}')
        if not any(.45 < abs(x) < .76 and .83 < h < .95 and z > 1.7 for x,h,z in points):
            raise RuntimeError(f'Missing rear shelf on {part} in {path.name}')
        if not arcade and part in ('body', 'body_hr'):
            for side in (-1, 1):
                wall = [h for x,h,z in points if .70 < side*x < .76 and -.66 < z < -.65]
                if not wall or min(wall) > .26 or max(wall) < .89:
                    raise RuntimeError(f'Open footwell in chase view on {part} in {path.name}')


def check_car_files(target, car, setup_hash=None):
    preview = {SETUP_350: MUSTANG_350, SETUP_351: MUSTANG_351}.get(setup_hash, {})
    for name in car_files(MODELS[car]):
        path = target/name
        if name in preview:
            # The old installer has its own paint signatures, mesh and cabin.
            if digest(path) != preview[name]:
                raise RuntimeError('Unexpected preview archive ' + name)
            continue
        if path.suffix == '.cog':
            data = path.read_bytes()
            if car == 'impreza':
                if len(data) != 248 or data[0xc4:0xc8] != struct.pack('<f', 1.28):
                    raise RuntimeError('Unexpected Impreza handling data')
            elif (len(data) != 252 or data[0xc4:0xc8] != MUSTANG_POWER
                  or struct.unpack_from('<2f', data, 0xe0) != (6500, 6500)):
                raise RuntimeError('Unexpected Mustang handling data')
            continue
        archive = Archive(path)
        files = {entry.name.lower(): entry for entry in archive.files}
        if (path.stem + '.msh' not in files or any(DONORS[car] in entry.path.lower() for entry in archive.entries)):
            raise RuntimeError('Archive still points to a different car ' + name)
        if path.parent.name == 'Cars':
            panels = (root/'work/renderer/dirt_panels.h').read_text(encoding='ascii')
            for width, value in fingerprint(archive.read(files['exterior.tex'])):
                if f'{{0x{value:08x}u,{width},"{MODELS[car]}.rcx"}}' not in panels:
                    raise RuntimeError(f'Missing dirt signature for {name} at {width}px')
        if car != 'mustang':
            continue
        # Resolve every material in both race meshes and the driver outros.
        model = archive.read(files[path.stem + '.msh'])
        expected = sum(key.endswith('.qto') for key in files)
        if len(model) != 8+136*expected or struct.unpack_from('<II', model) != (0xb00b10ad, expected):
            raise RuntimeError('Invalid Mustang assembly ' + name)
        positions = {}
        for pos in range(8, len(model), 136):
            part = model[pos:pos+32].split(b'\0', 1)[0].decode('cp1252').lower()
            positions[part] = struct.unpack_from('<3f', model, pos+120)
            mesh = archive.read(files[part + '.qto'])
            groups, textures, vertices, faces, strips = struct.unpack_from('<5I', mesh, 8)
            start = len(mesh) - 64*vertices - 2*(faces+strips)
            paths = mesh[32+57*groups:start].split(b'\0')
            if len(paths) != textures+1 or paths[-1] or not groups or not vertices or not faces or faces % 3:
                raise RuntimeError(f'Invalid Mustang mesh {part} in {name}')
            if path.parent.name == 'Cars':
                check_mustang_part(path, part, mesh, positions[part], paths, groups, start, vertices)
                if part in ('int steering wheel', 'steering wheel'):
                    check_steering(part, mesh, start, vertices, archive.read(files[path.stem+'.anm']))
            # Race and arcade render paths can use different index buffers.
            # Each draw must stay within its material's own vertex range.
            indices = struct.unpack_from(f'<{faces+strips}H', mesh, start+64*vertices)
            for group in range(groups):
                offset = 32 + 57*group
                texture = struct.unpack_from('<I', mesh, offset+4)[0]
                first, n, tris, _, _, lo, hi, strip, size, steps = struct.unpack_from('<10I', mesh, offset+17)
                listed, stripped = indices[first:first+n], indices[faces+strip:faces+strip+size]
                used = listed + stripped
                if ((texture != 0xffffffff and texture >= textures) or n != 3*tris or first+n > faces
                        or size != steps+2 or strip+size > strips or not used
                        or not lo <= min(used) <= max(used) < hi <= vertices
                        or triangles(listed, 3) != triangles(stripped, 1)):
                    raise RuntimeError(f'Invalid draw for {part} group {group} in {name}')
            # Each damage, collision and shadow hull also has a separate
            # edge file. Rescaling one without the other breaks its fit.
            if part.endswith('_xmesh'):
                edges = archive.read(files[part + '.edg'])
                points, lines = struct.unpack_from('<II', edges)
                if (len(edges) != 32+points*12+lines*8
                        or struct.unpack_from('<3f', edges, 8) != positions[part]
                        or {edges[32+i*12:44+i*12] for i in range(points)}
                        != {mesh[start+i*64:start+i*64+12] for i in range(vertices)}):
                    raise RuntimeError('Mismatched Mustang hull ' + part)
            for texture in paths[:-1]:
                folder, filename = texture.decode('cp1252').lower().split('\\')
                if folder != path.stem or filename not in files:
                    raise RuntimeError(f'Unresolved texture {texture} in {name}')
        if path.parent.name == 'Cars':
            if struct.unpack_from('<II', archive.read(files['exterior.tex']), 8) != (1024, 1024):
                raise RuntimeError('Missing Mustang exterior texture')
            upholstery = archive.read(files['interior.tex'])
            if (struct.unpack_from('<4I', upholstery, 8) != (512, 512, 0x31545844, 10)
                    or hashlib.sha256(upholstery).hexdigest() == STRATOS_INTERIOR):
                raise RuntimeError('Missing custom Mustang instrument texture in ' + name)
            if not path.stem.endswith('_arcade'):
                if not {'dashboard', 'steering wheel', 'int steering wheel', 'interior'} <= positions.keys():
                    raise RuntimeError('Incomplete Mustang cockpit')
                rim = archive.read(files['wheel01.tex'])
                if rim[24:] != struct.pack('<Q', 0xbdf8)*7:
                    raise RuntimeError('Close-up Mustang wheels do not use silver rims')
            for side in ('l', 'r'):
                wheelbase = positions['wheelback '+side][2] - positions['wheelfront '+side][2]
                if not 2.72 < wheelbase < 2.76:
                    raise RuntimeError(f'Unexpected Mustang wheelbase in {name}: {wheelbase}')


def check_launcher(path, original, parts, ratio):
    """Verify selected features, including any optional extension of the car table."""
    classic = len(original) == 770048
    aspect, distance, renderer = ((0x912a0, 0x6127e, 0x9569e) if classic else
                                  (0xa12b0, 0x620cb, 0xa6116))
    changes = {
        aspect: struct.pack('<f', ratio),
        distance: struct.pack('<f', 2000),
        renderer: b'CreateRally8@4\0\0rcx8.dll\0',
    }
    if hashlib.sha256(original).hexdigest() == CD_LAUNCHER:
        # Only the disc edition starts with a drive-label query. Check both
        # launchers reach initialization and all other bytes stay intact.
        changes[0xe8a6] = bytes.fromhex('e9 0d 00 00 00')
    if not classic:
        # The updated edition's speed-dependent dust and snow lifetime.
        changes[0xa1d18] = struct.pack('<f', 3.6)
    if 'controls' in parts:
        if classic:
            changes[0xec32] = bytes.fromhex('e8 8a 8e 06 00')
            changes[0x77ac1] = bytes.fromhex('6a ff ff 15 38 12 49 00 c3')
        else:
            changes[0x110d0] = bytes.fromhex('e8 ac 4e 03 00')
            changes[0x45f81] = bytes.fromhex('6a ff ff 15 44 12 4a 00 c3')
    if 'georgia' in parts:
        first = 0xa739c if classic else 0xb7c2c
        length = 0xa6c88 if classic else 0xb74f8 + 32
        changes[first] = b'sabaduri1\0'
        changes[length] = struct.pack('<f', 6.166)
        changes[first - 12] = b'turtlelk2\0'
        changes[length + 60] = struct.pack('<f', 2.562)
    data = bytearray(path.read_bytes())
    actual = hashlib.sha256(data).hexdigest()
    for start, required in changes.items():
        end = start + len(required)
        if data[start:end] != required:
            raise RuntimeError(f'Wrong selected feature at {start:#x} in {path.name}')
        data[start:end] = original[start:end]
    cars = tuple(car for car in MODELS if car in parts)
    if cars:
        check_car_launcher(data, original, cars)
    elif data != original:
        raise RuntimeError(f'Unexpected launcher edits in {path.name}')
    return actual


def check_variant(target, before, parts, setup_hash):
    expected = before | upgrades(parts)
    # A previous installer carries its own renderer, independent of the
    # current cached build. Verify the last public version during migration.
    version = '3.6.0'
    if setup_hash in PREVIOUS_SETUPS:
        version, base_renderer, georgia_renderer = PREVIOUS_SETUPS[setup_hash]
        expected['rcx8.dll'] = georgia_renderer if 'georgia' in parts else base_renderer
    if (target/BACKUP/'Installed.txt').read_text().splitlines()[0] != 'RCX '+version:
        raise RuntimeError(f'Missing {version} backup record')
    display = (target/CONFIG).read_bytes()
    if len(display) != 88 or struct.unpack_from('<I', display)[0] != 12:
        raise RuntimeError('Invalid display configuration')
    width, height = struct.unpack_from('<II', display, 8)
    if not (1024 <= width <= 8192 and 720 <= height <= width):
        raise RuntimeError(f'Bad desktop dimensions {width} x {height}')
    saved = target/BACKUP/'Original'
    if CONFIG in before:
        original = (saved/CONFIG).read_bytes()
        if display[:8] != original[:8] or display[16:] != original[16:]:
            raise RuntimeError('Setup changed unrelated display settings')
    expected[CONFIG] = hashlib.sha256(display).hexdigest()
    original = (saved/'Rally.exe').read_bytes()
    expected['Rally.exe'] = check_launcher(target/'Rally.exe', original, parts, width/height)
    if '4k' in parts:
        expected['Rally4K.exe'] = check_launcher(target/'Rally4K.exe', original, parts, 16/9)
    cars = tuple(car for car in MODELS if car in parts)
    if cars:
        renderer = (target/'rcx8.dll').read_bytes()
        if f'Global{SUFFIX[cars]}.dat'.encode() not in renderer:
            raise RuntimeError('Renderer lacks support for the selected garage')
        for car in cars:
            check_car_files(target, car, setup_hash)
            expected.update({name: digest(target/name) for name in car_files(MODELS[car])})
        if 'impreza' in cars and b'subaru impreza04.rcx' not in renderer:
            raise RuntimeError('Renderer lacks STI bodywork support')
        if 'mustang' in cars and (b'Ford 289 V8' not in renderer or b'271 bhp' not in renderer):
            raise RuntimeError('Renderer lacks Mustang menu specs')
    # All unselected archives, the setup EXE, dependencies and user files must be unchanged.
    compare('Installed files', inventory(target, skip_backup=True), expected)
    if 'georgia' in parts:
        for name in LANGUAGES:
            if b'Sabaduri Forest' not in (target/name).read_bytes():
                raise RuntimeError(f'Missing Sabaduri name in {name}')
            if b'Turtle Lake Uphill' not in (target/name).read_bytes():
                raise RuntimeError(f'Missing Turtle Lake name in {name}')
        print('Verified Sabaduri Forest', verify.verify(target/'Data'), flush=True)
        print('Verified Turtle Lake Uphill', verify.verify(target/'Data',26), flush=True)


def exercise(game, setup, restore_setup, interrupted, variant='base',
             classic_launcher=None, classic_kenya=None):
    parts = PARTS[variant]
    cars = tuple(car for car in MODELS if car in parts)
    suffix = SUFFIX.get(cars)
    scratch.mkdir(exist_ok=True)
    if scratch.resolve() != scratch:
        raise ValueError('Use a local scratch folder without links')
    archives = original_archives()
    if len(archives) != 93:
        raise ValueError('Unexpected release manifest')
    names = [*archives, 'Rally.exe', 'Mss32.dll', *LANGUAGES]
    for car in cars:
        for name in car_files(DONORS[car]):
            if name not in names:
                names.append(name)
    overrides = {'Rally.exe': classic_launcher, KENYA: classic_kenya}
    # Exercise the first-run path even when the developer has played before.
    if variant not in ('core', 'impreza', 'mustang') and (game/CONFIG).is_file():
        names.append(CONFIG)
    with tempfile.TemporaryDirectory(prefix='Restore test ', dir=scratch) as tmp:
        target = Path(tmp)
        for name in names:
            dest = target/name
            if not dest.resolve().is_relative_to(target):
                raise ValueError(name)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(overrides.get(name) or game/name, dest)
        for folder in ('Data/FrontEnd/Tracks', 'Data/Pacenotes'):
            (target/folder).mkdir(parents=True, exist_ok=True)
        local = target/setup.name
        shutil.copyfile(setup, local)
        (target/'Data/test-profile.sav').write_bytes(b'preserve this file')
        (target/'Data/RCX-Controls.ini').write_bytes(b'[Controller]\r\nPlayer=2\r\n')
        # Use synthetic slots only. An existing mod profile must outrank the vanilla copy.
        if cars and not interrupted:
            # Cover a player switching from another optional roster. None
            # of its global data, profiles or records may leak across.
            files = [*progress(suffix), f'Data/Garage{suffix}/ProfileSlot  0/ProfileSlot  0.ppf']
            for other in SUFFIX.values():
                if other != suffix:
                    files.extend(progress(other).values())
            for name in files:
                (target/name).parent.mkdir(parents=True, exist_ok=True)
                (target/name).write_bytes(name.encode())
        before = inventory(target)
        if before[KENYA] == RETAIL_KENYA:
            archives[KENYA] = RETAIL_KENYA
        elif classic_kenya:
            raise ValueError('The --classic-kenya file is not the supported retail Kenya 2 archive')
        compare('Clean game archives', {name: before[name] for name in archives}, archives)
        if variant in ('base', 'georgia'):
            args = ['--install-georgia' if variant == 'georgia' else '--install', target]
        else:
            args = ['--install-parts', target, ','.join(parts)]
        print('Testing', variant, 'interrupted' if interrupted else 'normal', flush=True)
        backup = target/BACKUP
        if variant in GROUPS['garage'] and not interrupted:
            # Protect independent mods or user files that already occupy the new name.
            occupied = target/car_files(MODELS[cars[-1]])[0]
            occupied.write_bytes(b'pre-existing car')
            conflict = subprocess.run([local, *args], cwd=target, capture_output=True)
            if conflict.returncode == 0 or backup.exists() or occupied.read_bytes() != b'pre-existing car':
                raise RuntimeError(f'Unsafe install over an existing {cars[-1]}')
            occupied.unlink()
            compare('Rejected car install', inventory(target), before)
            if variant == 'mustang':
                # Failing donor verification must leave all game and save files intact.
                donor = target/'Data/CarStats/lancia stratos.cog'
                original = donor.read_bytes()
                donor.write_bytes(original[:-1])
                conflict = subprocess.run([local, *args], cwd=target, capture_output=True)
                if conflict.returncode == 0 or backup.exists() or donor.read_bytes() != original[:-1]:
                    raise RuntimeError('Unsafe install with an unsupported Mustang donor')
                donor.write_bytes(original)
                compare('Rejected donor', inventory(target), before)
        subprocess.run([local, *args], cwd=target, check=True)
        changed = {'Rally.exe', CONFIG}
        if 'cars' in parts:
            changed.update(n for n in archives if n.startswith('Data/Cars/'))
        if 'stages' in parts:
            changed.update(n for n in archives if n.startswith('Data/Levels/'))
        if 'georgia' in parts:
            changed.update(LANGUAGES)
        originals = {name: before[name] for name in changed if name in before}
        compare('Automatic backup', inventory(backup/'Original'), originals)
        retained = before.copy()
        if cars:
            for folder in (f'Saved{suffix}', f'Garage{suffix}', f'Clips{suffix}'):
                if not (target/'Data'/folder).is_dir():
                    raise RuntimeError('Missing player folder ' + folder)
            for original, copy in progress(suffix).items():
                if original in before:
                    retained.setdefault(copy, before[original])
        check_variant(target, retained, parts, before[local.name])
        if cars and not interrupted:
            # Progress made using the extra car must survive restore and reinstall.
            slot = f'Data/Saved{suffix}/SeasonSlot  0.sav'
            (target/slot).write_bytes(f'new {suffix} result'.encode())
            retained[slot] = digest(target/slot)
        # Simulate a settings change on first launch. Restore must recover the exact
        # original file, or remove the generated settings if there was none.
        cfg = bytearray((target/CONFIG).read_bytes())
        cfg[20] ^= 1
        (target/CONFIG).write_bytes(cfg)
        if interrupted:
            (backup/'Installed.txt').rename(backup/'Prepared.txt')
            missing = LANGUAGES[0] if 'georgia' in parts else 'Rally.exe'
            if cars:
                missing = car_files(MODELS[cars[-1]])[-1]
            pending = backup/'Pending'/missing
            pending.parent.mkdir(parents=True, exist_ok=True)
            (target/missing).rename(pending)
        recovery = local if setup.resolve() == restore_setup.resolve() else restore_setup.resolve()
        subprocess.run([recovery, '--restore', target], cwd=target, check=True)
        compare('Restored game', inventory(target), retained)
        if variant in GROUPS['garage'] and not interrupted:
            # In a migration, exercise the new installer against progress
            # created by the previous garage and verify the upgraded models.
            subprocess.run([recovery, *args], cwd=target, check=True)
            check_variant(target, retained, parts, digest(recovery))
            subprocess.run([recovery, '--restore', target], cwd=target, check=True)
            compare('Restored after reinstall', inventory(target), retained)
        if backup.exists() or (target/'Data/RCX-Grass').exists():
            raise RuntimeError('Restore left mod directories')
        print(f'Passed {variant} restore of {len(originals)} originals with player files intact.', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game', required=True, type=Path, help='Clean game folder to read')
    parser.add_argument('--classic-launcher', type=Path,
                        help='Use a separate original edition launcher in the disposable copy')
    parser.add_argument('--classic-kenya', type=Path,
                        help='Use a separate retail Kenya2.rcx in the disposable copy')
    parser.add_argument('--setup', type=Path, default=root/'outputs/RCX-Mod-Setup.exe',
                        help='Installer to test, including a locally built preview')
    parser.add_argument('--restore-setup', type=Path, help='Optional second build for restore')
    parser.add_argument('--variant', choices=(*PARTS, *GROUPS), default='both',
                        help='both tests standard installs, garage tests each extra car and the pair, all runs every variant')
    runs = parser.add_mutually_exclusive_group()
    runs.add_argument('--normal-only', action='store_true', help='Skip interrupted restore tests')
    runs.add_argument('--interrupted-only', action='store_true', help='Skip normal restore tests')
    args = parser.parse_args()
    setup = args.setup.resolve()
    variants = GROUPS.get(args.variant, (args.variant,))
    if args.classic_launcher:
        if args.classic_launcher.stat().st_size != 770048:
            parser.error('Use a 770,048-byte --classic-launcher')
    for interrupted in (False, True):
        if (interrupted and args.normal_only) or (not interrupted and args.interrupted_only):
            continue
        for mode in variants:
            exercise(args.game.resolve(), setup, args.restore_setup or setup, interrupted, mode,
                     args.classic_launcher, args.classic_kenya)
