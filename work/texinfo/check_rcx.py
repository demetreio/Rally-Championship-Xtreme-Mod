"""Pass the game's Data directory to check the pack reader and writer."""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse

from rcx import Archive


def verify(source: Path) -> None:
    packs = sorted(p for p in source.rglob("*") if p.suffix.lower() == ".rcx")
    if not packs:
        raise ValueError(f"No RCX archives in {source}")
    for path in packs:
        assert Archive(path).build({}) == path.read_bytes(), path
    print(f"Identical no-change repacks for all {len(packs)} archives")
    with TemporaryDirectory(dir=Path(__file__).parent) as tmp:
        for filename in ("Cars/Astra.rcx", "Levels/carfloor.rcx", "Levels/arctic1.rcx", "HUD.RCX"):
            path = source / filename
            a = Archive(path)
            dest = Path(tmp) / path.name
            a.repack(dest, {})
            assert dest.read_bytes() == path.read_bytes()
            try:
                a.repack(dest, {})
            except FileExistsError:
                pass
            else:
                raise AssertionError("Overwrite protection failed")
            changes = {a.files[0].index: b"A" * 5592428, a.files[1].index: b"b" * 21}
            synthetic = a.repack(Path(tmp) / ("synthetic_" + path.name), changes)
            b = Archive(synthetic)
            assert len(a.files) == len(b.files)
            for entry in a.files:
                assert entry.path == b.entries[entry.index].path
                expected = changes[entry.index] if entry.index in changes else a.read(entry)
                assert b.read(entry.index) == expected
            print(f"{filename} passed disk and resized-data checks")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run checks without Python optimization")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    verify(parser.parse_args().data)
