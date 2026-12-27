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
DEFAULT = ('cars', 'stages', 'trees', '4k', 'controls')
PARTS = {
    'base': DEFAULT,
    'georgia': (*DEFAULT, 'georgia'),
    'core': ('core',),
    'controls': ('controls',),
    'cars': ('cars',),
    'mixed': ('stages', '4k'),
    'georgia-only': ('georgia',),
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


def check_launcher(path, original, parts, ratio):
    """Check selected display features and reject edits to any other bytes."""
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
    if data != original:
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
    overrides = {'Rally.exe': classic_launcher, KENYA: classic_kenya}
    # Exercise the first-run path even when the developer has played before.
    if variant != 'core' and (game/CONFIG).is_file():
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
        subprocess.run([local, *args], cwd=target, check=True)
        backup = target/BACKUP
        changed = {'Rally.exe', CONFIG}
        if 'cars' in parts:
            changed.update(n for n in archives if n.startswith('Data/Cars/'))
        if 'stages' in parts:
            changed.update(n for n in archives if n.startswith('Data/Levels/'))
        if 'georgia' in parts:
            changed.update(LANGUAGES)
        originals = {name: before[name] for name in changed if name in before}
        compare('Automatic backup', inventory(backup/'Original'), originals)
        check_variant(target, before, parts)
        # Simulate a settings change on first launch. Restore must recover the exact
        # original file, or remove the generated settings if there was none.
        cfg = bytearray((target/CONFIG).read_bytes())
        cfg[20] ^= 1
        (target/CONFIG).write_bytes(cfg)
        if interrupted:
            (backup/'Installed.txt').rename(backup/'Prepared.txt')
            missing = LANGUAGES[0] if 'georgia' in parts else 'Rally.exe'
            pending = backup/'Pending'/missing
            pending.parent.mkdir(parents=True, exist_ok=True)
            (target/missing).rename(pending)
        recovery = local if setup.resolve() == restore_setup.resolve() else restore_setup.resolve()
        subprocess.run([recovery, '--restore', target], cwd=target, check=True)
        compare('Restored game', inventory(target), before)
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
