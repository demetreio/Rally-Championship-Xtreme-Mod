"""Exercise setup on disposable copies of only the files it manages."""
import argparse
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root/'work'))
from archive_jobs import original_archives
from georgia import verify

LANGUAGES = tuple(f'Data/{language}.txt'
                  for language in ('English', 'French', 'German', 'Italian', 'Spanish'))
GEORGIA_FILES = (
    'Levels/sabaduri1.rcx', 'Pacenotes/sabaduri1.pn',
    'FrontEnd/Tracks/sabaduri1.tex', 'FrontEnd/Tracks/RallyGeorgia.tex',
    'FrontEnd/stagegeo 1.tex', 'FrontEnd/stagegeo 2.tex',
    'RCX-Grass/25.woods', 'RCX-Grass/25.bin', 'RCX-Grass/25.slope',
    'RCX-Grass/georgia0.bgra', 'RCX-Grass/georgia1.bgra', 'RCX-Grass/georgia-card.bgra',
)


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def inventory(folder):
    return {f.relative_to(folder).as_posix(): digest(f)
            for f in folder.rglob('*') if f.is_file()}


def check_variant(target, before, georgia):
    data = target/'Data'
    expected = b'sabaduri1\0' if georgia else b'scottish5\0'
    for name in ('Rally.exe', 'Rally4K.exe'):
        with (target/name).open('rb') as stream:
            stream.seek(0xb7c2c)  # Course table entry 16
            if stream.read(len(expected)) != expected:
                raise RuntimeError(f'Wrong course in {name} slot 16')
    for name in GEORGIA_FILES:
        path = data/name
        if georgia:
            if not path.is_file() or not path.stat().st_size:
                raise RuntimeError(f'Missing Georgian Rally asset: {name}')
        elif path.exists():
            raise RuntimeError(f'Unexpected Georgian Rally asset in base install: {name}')
    for name in LANGUAGES:
        if georgia:
            if b'Sabaduri Forest' not in (target/name).read_bytes():
                raise RuntimeError(f'Missing Sabaduri name in {name}')
        elif digest(target/name) != before[name]:
            raise RuntimeError(f'Base install changed {name}')
    if georgia:
        print('Verified Sabaduri Forest', verify.verify(data), flush=True)
    else:
        index = (data/'RCX-Grass/stages.bin').read_bytes()
        if any(mask & (1 << 24) for _, mask in struct.iter_unpack('<II', index[8:])):
            raise RuntimeError('Base install registered a Georgian Rally texture')


def exercise(game, setup, restore_setup, interrupted, variant='base'):
    georgia = variant == 'georgia'
    scratch = root/'work/installer_scratch'
    scratch.mkdir(exist_ok=True)
    if scratch.resolve() != scratch:
        raise ValueError('Use a local scratch folder without links')
    names = [*original_archives(), 'Rally.exe', 'Data/xtreme.cfg']
    if len(names) != 95:
        raise ValueError('Unexpected release manifest')
    backed_up = names + list(LANGUAGES) if georgia else names
    with tempfile.TemporaryDirectory(prefix='Restore test ', dir=scratch) as tmp:
        target = Path(tmp)
        for name in (*names, *LANGUAGES):
            dest = target/name
            if not dest.resolve().is_relative_to(target):
                raise ValueError(name)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(game/name, dest)
        for folder in ('Data/FrontEnd/Tracks', 'Data/Pacenotes'):
            (target/folder).mkdir(parents=True, exist_ok=True)
        (target/'Data/test-profile.sav').write_bytes(b'preserve this file')
        before = inventory(target)
        command = '--install-georgia' if georgia else '--install'
        subprocess.run([setup, command, target], check=True)
        backup = target/'RCX Graphics Backup'
        if inventory(backup/'Original') != {k: before[k] for k in backed_up}:
            raise RuntimeError('Backup does not match the original inputs')
        check_variant(target, before, georgia)
        if interrupted:
            # Stop between the two restore moves. For the optional stage the
            # live language file is absent when setup resumes from Prepared.
            (backup/'Installed.txt').rename(backup/'Prepared.txt')
            missing = LANGUAGES[0] if georgia else names[0]
            pending = backup/'Pending'/missing
            pending.parent.mkdir(parents=True, exist_ok=True)
            (target/missing).rename(pending)
        subprocess.run([restore_setup, '--restore', target], check=True)
        after = inventory(target)
        diff = sorted(k for k in before.keys() | after.keys() if before.get(k) != after.get(k))
        if diff or backup.exists() or (target/'Data/RCX-Grass').exists():
            raise RuntimeError(f'Restore left unexpected changes: {diff}')
        print('Passed', variant, 'interrupted' if interrupted else 'normal',
              f'restore of {len(backed_up)} files with the test profile intact.', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game', required=True, type=Path, help='Clean game folder to read')
    parser.add_argument('--restore-setup', type=Path, help='Optional second build for restore')
    parser.add_argument('--variant', choices=('base', 'georgia', 'both'), default='both',
                        help='Which install mode to exercise (default: both)')
    parser.add_argument('--normal-only', action='store_true', help='Skip interrupted restore tests')
    args = parser.parse_args()
    setup = root/'outputs/Rally Xtreme Graphics Setup.exe'
    variants = ('base', 'georgia') if args.variant == 'both' else (args.variant,)
    for interrupted in ((False,) if args.normal_only else (False, True)):
        for mode in variants:
            exercise(args.game.resolve(), setup, args.restore_setup or setup, interrupted, mode)
