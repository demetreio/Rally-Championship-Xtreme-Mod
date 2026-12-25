"""Exercise setup on disposable copies of only the files it manages."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root/'work'))
from archive_jobs import original_archives


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def inventory(folder):
    return {f.relative_to(folder).as_posix(): digest(f)
            for f in folder.rglob('*') if f.is_file()}


def exercise(game, setup, restore_setup, interrupted):
    scratch = root/'work/installer_scratch'
    scratch.mkdir(exist_ok=True)
    names = [*original_archives(), 'Rally.exe', 'Data/xtreme.cfg']
    if len(names) != 95:
        raise ValueError('Unexpected release manifest')
    with tempfile.TemporaryDirectory(prefix='Restore test ', dir=scratch) as tmp:
        target = Path(tmp)
        for name in names:
            dest = target/name
            if not dest.resolve().is_relative_to(target):
                raise ValueError(name)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(game/name, dest)
        (target/'Data/test-profile.sav').write_bytes(b'preserve this file')
        before = inventory(target)
        subprocess.run([setup, '--install', target], check=True)
        backup = target/'RCX Graphics Backup'
        if inventory(backup/'Original') != {k: before[k] for k in names}:
            raise RuntimeError('Backup does not match the original inputs')
        if interrupted:
            # Simulate closing setup between the two file moves on restore.
            (backup/'Installed.txt').rename(backup/'Prepared.txt')
            first = names[0]
            pending = backup/'Pending'/first
            pending.parent.mkdir(parents=True, exist_ok=True)
            (target/first).rename(pending)
        subprocess.run([restore_setup, '--restore', target], check=True)
        after = inventory(target)
        diff = sorted(k for k in before.keys() | after.keys() if before.get(k) != after.get(k))
        if diff or backup.exists() or (target/'Data/RCX-Grass').exists():
            raise RuntimeError(f'Restore left unexpected changes: {diff}')
        print('Passed', 'interrupted' if interrupted else 'normal',
              'restore of 95 files with the test profile intact.', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game', required=True, type=Path, help='Clean game folder to read')
    parser.add_argument('--restore-setup', type=Path, help='Optional second build for restore')
    args = parser.parse_args()
    setup = root/'outputs/Rally Xtreme Graphics Setup.exe'
    for interrupted in (False, True):
        exercise(args.game.resolve(), setup, args.restore_setup or setup, interrupted)
