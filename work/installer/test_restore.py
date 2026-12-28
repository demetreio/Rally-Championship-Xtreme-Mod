"""Install the standalone EXE beside disposable game files and verify exact recovery."""
import argparse
import gzip
import hashlib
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
from georgia import verify

LANGUAGES = tuple(f'Data/{language}.txt'
                  for language in ('English', 'French', 'German', 'Italian', 'Spanish'))
CONFIG = 'Data/xtreme.cfg'
CD_LAUNCHER = 'efc94948966ffe14b5dcfef6ea2b712db6f1e817b044dd0823c7425fa231a355'
KENYA = 'Data/Levels/Kenya2.rcx'
RETAIL_KENYA = '6c986d5155ccddda7a5911e110383c528e7e0925ea8be43bdb683f21dd04899d'
BACKUP = 'RCX Graphics Backup'
IMPREZA = ('Data/Cars/subaru impreza04.rcx', 'Data/Cars/subaru impreza04_arcade.rcx',
           'Data/CarStats/subaru impreza04.cog', 'Data/Outros/driver_subaru impreza04.rcx',
           'Data/Outros/codriver_subaru impreza04.rcx')
PROGRESS_04 = {
    'Data/GlobalData.dat': 'Data/Global04.dat',
    'Data/SavedGames/SeasonSlot  0.sav': 'Data/Saved04/SeasonSlot  0.sav',
    'Data/Profiles/ProfileSaveMap.map': 'Data/Garage04/ProfileSaveMap.map',
    'Data/Profiles/ProfileSlot  0/ProfileSlot  0.ppf': 'Data/Garage04/ProfileSlot  0/ProfileSlot  0.ppf',
    'Data/Replays/track_0.rec': 'Data/Clips04/track_0.rec',
    'Data/RallyRecords.dat': 'Data/Rally04.dat',
    'Data/TrackRecords.dat': 'Data/Track04.dat',
    'Data/TrackTimes.dat': 'Data/Times04.dat',
}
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
    'complete': (*DEFAULT, 'georgia', 'impreza'),
}
GROUPS = {'both': ('base', 'georgia'), 'choices': tuple(PARTS)[2:], 'all': tuple(PARTS)}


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


def check_impreza_launcher(data, original):
    """Both the relocated table and the original records must retain every stock car."""
    retail = len(original) == 770048
    stock = 0xaa0a0 if retail else 0xbaa00
    accessor = 0x76bb2 if retail else 0x776b2
    pe = struct.unpack_from('<I', original, 60)[0]
    count = struct.unpack_from('<H', original, pe + 6)[0]
    section = pe + 24 + struct.unpack_from('<H', original, pe + 20)[0] + 40*count
    name, size, rva, physical, raw = struct.unpack_from('<8s4I', data, section)
    if (struct.unpack_from('<H', data, pe + 6)[0] != count + 1 or name != b'.rcxcar\0'
            or raw != len(original) or size < 29*696 or raw + physical != len(data)):
        raise RuntimeError('Missing or incomplete 2004 Impreza section')
    rows = original[stock:stock+28*696]
    if data[stock:stock+len(rows)] != rows or data[raw:raw+len(rows)] != rows:
        raise RuntimeError('The Impreza changed a stock car record')
    table = 0x400000 + rva
    for at, address in ((accessor, table), (accessor+16, table), (accessor+35, table+29*696)):
        if struct.unpack_from('<I', data, at)[0] != address:
            raise RuntimeError('The new car table is not connected to the game')
    slot, group, title, _, stem = struct.unpack_from('<5I', data, raw+len(rows))
    if (slot != 28 or group != 3 or not table <= title < table+size or not table <= stem < table+size
            or b'04' not in data[raw+title-table:].split(b'\0', 1)[0]
            or data[raw+stem-table:].split(b'\0', 1)[0].lower() != b'subaru impreza04'):
        raise RuntimeError('Invalid 2004 Impreza car ID, title or archive name')
    donor, sti = 26*696, raw+len(rows)
    if (rows[donor+0x28:donor+0x2c] != struct.pack('<f', 1.20)
            or data[sti+0x28:sti+0x2c] != struct.pack('<f', 1.28)
            or data[sti+0xe0:sti+0x100] != rows[donor+0xe0:donor+0x100]):
        raise RuntimeError('Expected 320 bhp relative to the stock 300 bhp curve')
    compact = 0x33dc9 if retail else 0x355ce
    lookup = struct.pack('<3BIBB', 0x8b, 0x0c, 0x85, table+0x5000, 3, 0xce if retail else 0xcf)
    base = 0x9e300 if retail else 0xaf22c
    if (data[compact:compact+9] != lookup
            or data[raw+0x5000:raw+0x5070] != original[base:base+28*4]
            or struct.unpack_from('<I', data, raw+0x5070)[0] != 750):
        raise RuntimeError('Invalid car description lookup')
    # Visibility and availability are separate checks. In particular a visible
    # ID 28 with no availability support lets you select a locked wireframe.
    sites = ((0x3527b, 0x352a7, 0x352c2, 0x352dd, 0x352ec, 0x35308, 0x35313, 0x3533b, 0x4776e)
             if retail else
             (0x36b5b, 0x36b87, 0x36ba2, 0x36bbd, 0x36bcc, 0x36be8, 0x36bf3, 0x36c1b, 0x489ce))
    if any(data[at] != 29 or original[at] != 28 for at in sites):
        raise RuntimeError('The car selector does not cycle all 29 cars')
    globals_at = 0x508c0 if retail else 0x51590
    expected = 0x69f2c0 if retail else 0x6b93e0
    if (rva != (0x2a5000 if retail else 0x2c0000) or size != 0x6000 or
            data[globals_at:globals_at+6] != struct.pack('<BIB', 0xb8, expected, 0xc3)):
        raise RuntimeError('Unsupported STI availability flag location')
    for old, new in (('globaldata.dat', 'global04.dat'), ('savedgames', 'saved04'), ('profiles', 'garage04'), ('replays', 'clips04'),
                     ('rallyrecords.dat', 'rally04.dat'), ('trackrecords.dat', 'track04.dat'),
                     ('tracktimes.dat', 'times04.dat'), ('replays/track_%d.rec', 'clips04/track_%d.rec'),
                     ('replays/rtrack_%d.rec', 'clips04/rtrack_%d.rec')):
        at = original.lower().index(old.encode() + b'\0')
        if not data[at:].lower().startswith(new.encode() + b'\0'):
            raise RuntimeError('Impreza launcher still shares vanilla progress at ' + old)


def check_impreza_files(target):
    for name in IMPREZA:
        path = target/name
        data = path.read_bytes()
        if path.suffix == '.cog':
            if len(data) != 248 or data[0xc4:0xc8] != struct.pack('<f', 1.28):
                raise RuntimeError('Unexpected Impreza handling data')
            continue
        magic, version, count = struct.unpack_from('<3I', data)
        if magic != 0xb00b5ec6 or version not in (1, 4) or not 1 <= count <= (len(data)-12)//296:
            raise RuntimeError('Invalid Impreza archive ' + name)
        files = [data[12+i*296:268+i*296].split(b'\0', 1)[0].lower() for i in range(count)]
        if (path.stem + '.msh').encode() not in files or any(b'impreza01' in f for f in files):
            raise RuntimeError('Impreza archive points to the wrong car ' + name)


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
    if 'impreza' in parts:
        check_impreza_launcher(data, original)
    elif data != original:
        raise RuntimeError(f'Unexpected launcher edits in {path.name}')
    return actual


def check_variant(target, before, parts):
    expected = before | upgrades(parts)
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
    if 'impreza' in parts:
        check_impreza_files(target)
        renderer = (target/'rcx8.dll').read_bytes()
        if b'Global04.dat' not in renderer or b'subaru impreza04.rcx' not in renderer:
            raise RuntimeError('Renderer lacks STI availability or bodywork support')
        expected.update({name: digest(target/name) for name in IMPREZA})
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
    scratch.mkdir(exist_ok=True)
    if scratch.resolve() != scratch:
        raise ValueError('Use a local scratch folder without links')
    archives = original_archives()
    if len(archives) != 93:
        raise ValueError('Unexpected release manifest')
    names = [*archives, 'Rally.exe', 'Mss32.dll', *LANGUAGES]
    if 'impreza' in parts:
        for name in IMPREZA:
            donor = name.replace('impreza04', 'impreza01')
            if donor not in names:
                names.append(donor)
    overrides = {'Rally.exe': classic_launcher, KENYA: classic_kenya}
    # Exercise the first-run path even when the developer has played before.
    if variant not in ('core', 'impreza') and (game/CONFIG).is_file():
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
        if 'impreza' in parts and not interrupted:
            for name in (*PROGRESS_04, 'Data/Garage04/ProfileSlot  0/ProfileSlot  0.ppf'):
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
        if variant == 'impreza' and not interrupted:
            # Protect independent mods or user files that already occupy the new name.
            occupied = target/IMPREZA[0]
            occupied.write_bytes(b'pre-existing car')
            conflict = subprocess.run([local, *args], cwd=target, capture_output=True)
            if conflict.returncode == 0 or backup.exists() or occupied.read_bytes() != b'pre-existing car':
                raise RuntimeError('Unsafe install over an existing 2004 car')
            occupied.unlink()
            compare('Rejected Impreza install', inventory(target), before)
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
        if 'impreza' in parts:
            for folder in ('Saved04', 'Garage04', 'Clips04'):
                if not (target/'Data'/folder).is_dir():
                    raise RuntimeError('Missing Impreza player folder ' + folder)
            for original, copy in PROGRESS_04.items():
                if original in before:
                    retained.setdefault(copy, before[original])
        check_variant(target, retained, parts)
        if 'impreza' in parts and not interrupted:
            # Progress made using the extra car must survive restore and reinstall.
            slot = 'Data/Saved04/SeasonSlot  0.sav'
            (target/slot).write_bytes(b'new 2004 result')
            retained[slot] = digest(target/slot)
        # Simulate a settings change on first launch. Restore must recover the exact
        # original file, or remove the generated settings if there was none.
        cfg = bytearray((target/CONFIG).read_bytes())
        cfg[20] ^= 1
        (target/CONFIG).write_bytes(cfg)
        if interrupted:
            (backup/'Installed.txt').rename(backup/'Prepared.txt')
            missing = LANGUAGES[0] if 'georgia' in parts else 'Rally.exe'
            if 'impreza' in parts:
                missing = IMPREZA[-1]
            pending = backup/'Pending'/missing
            pending.parent.mkdir(parents=True, exist_ok=True)
            (target/missing).rename(pending)
        recovery = local if setup.resolve() == restore_setup.resolve() else restore_setup.resolve()
        subprocess.run([recovery, '--restore', target], cwd=target, check=True)
        compare('Restored game', inventory(target), retained)
        if variant == 'impreza' and not interrupted:
            subprocess.run([local, *args], cwd=target, check=True)
            check_variant(target, retained, parts)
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
                        help='both tests full installs, choices tests custom installs, all runs both groups')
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
