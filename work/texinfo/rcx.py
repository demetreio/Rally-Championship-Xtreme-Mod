"""Read RCX archives used by Rally Championship Xtreme. Write only to new files."""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from struct import Struct, pack_into
from typing import Mapping


_HEADER = Struct("<III")
_RECORD = Struct("<256s10I")
_MAGIC = 0xB00B5EC6


def _unpack(data: bytes, expected: int) -> bytes:
    """Decode a headerless RefPack stream and validate its exact bounds."""
    dst = bytearray()
    p = 0
    while p < len(data):
        tag = data[p]
        p += 1
        if tag >= 252:
            if p + (tag & 3) != len(data) or len(dst) + (tag & 3) != expected:
                raise ValueError("RCX terminal size mismatch")
            dst.extend(data[p:])
            return bytes(dst)
        need = 1 if tag < 128 else 2 if tag < 192 else 3 if tag < 224 else 0
        if p + need > len(data):
            raise ValueError("Incomplete RCX command")
        if tag < 128:
            count = tag & 3
            length = ((tag & 28) >> 2) + 3
            distance = ((tag & 96) << 3) + data[p] + 1
        elif tag < 192:
            count = data[p] >> 6
            length = (tag & 63) + 4
            distance = ((data[p] & 63) << 8) + data[p + 1] + 1
        elif tag < 224:
            count = tag & 3
            length = ((tag & 12) << 6) + data[p + 2] + 5
            distance = ((tag & 16) << 12) + (data[p] << 8) + data[p + 1] + 1
        else:
            count = (tag - 223) * 4
            length = distance = 0
        p += need
        if p + count > len(data) or len(dst) + count + length > expected:
            raise ValueError("RCX command exceeds file bounds")
        dst.extend(data[p:p + count])
        p += count
        if length:
            start = len(dst) - distance
            if start < 0:
                raise ValueError("Invalid RCX reference")
            if length <= distance:
                dst.extend(dst[start:start + length])
            else:
                dst.extend((dst[start:] * ((length + distance - 1) // distance))[:length])
    raise ValueError("Missing RCX end marker")


@dataclass(frozen=True)
class Entry:
    index: int
    name: str
    path: str
    is_dir: bool
    offset: int
    stored_size: int
    unpacked_size: int  # 0 denotes an uncompressed file

    @property
    def size(self) -> int:
        return self.unpacked_size or self.stored_size


class Archive:
    """Entry.path uses forward slashes. Entries and integer indices work as keys."""
    def __init__(self, source: str | Path | bytes):
        self._data = source if isinstance(source, bytes) else Path(source).read_bytes()
        if len(self._data) < _HEADER.size:
            raise ValueError("Missing RCX header")
        sig, self.version, n = _HEADER.unpack_from(self._data)
        if sig != _MAGIC or self.version not in (1, 4):
            raise ValueError("Unsupported RCX header")
        self._start = _HEADER.size + n * _RECORD.size
        if not n or self._start > len(self._data):
            raise ValueError("Truncated RCX table")
        physical = virtual = self._start
        entries = []
        for i in range(n):
            pos = _HEADER.size + i * _RECORD.size
            raw, parent, kind, usize, ssize, offset, index, *_ = _RECORD.unpack_from(self._data, pos)
            name = raw.partition(b"\0")[0].decode("cp1252", errors="replace")
            if index != i or kind not in (5, 6):
                raise ValueError(f"Bad RCX record {i}")
            if kind == 5:
                # Directories reference positions in the fully unpacked archive.
                if offset != virtual or ssize or usize:
                    raise ValueError(f"Bad RCX directory {i}")
                path = name.replace(chr(92), "/")
            else:
                if parent >= i or not entries[parent].is_dir:
                    raise ValueError(f"Bad parent for RCX entry {i}")
                if not ssize or offset != physical or offset + ssize > len(self._data):
                    raise ValueError(f"Bad RCX payload {i}")
                path = entries[parent].path + name
                physical += self._align(ssize)
                virtual += self._align(usize or ssize)
            entries.append(Entry(i, name, path, kind == 5, offset, ssize, usize))
        if physical != len(self._data):
            raise ValueError("Unexpected RCX file size")
        self.entries = tuple(entries)
        self.files = tuple(e for e in entries if not e.is_dir)

    def _align(self, n: int) -> int:
        return (n + 3) & ~3 if self.version == 4 else n

    def _entry(self, key: Entry | int) -> Entry:
        i = key.index if isinstance(key, Entry) else key
        if type(i) is not int or not 0 <= i < len(self.entries) or self.entries[i].is_dir:
            raise KeyError(key)
        e = self.entries[i]
        if isinstance(key, Entry) and key is not e:
            raise KeyError("Entry belongs to a different archive")
        return e

    def read(self, key: Entry | int) -> bytes:
        e = self._entry(key)
        data = self._data[e.offset:e.offset + e.stored_size]
        return _unpack(data, e.unpacked_size) if e.unpacked_size else data

    def build(self, changes: Mapping[Entry | int, bytes]) -> bytes:
        """Retain original packed data and padding for each unmodified entry."""
        replacements = {}
        for key, raw in changes.items():
            e = self._entry(key)
            if e.index in replacements:
                raise ValueError("Duplicate replacement")
            if not isinstance(raw, (bytes, bytearray, memoryview)) or not raw:
                raise ValueError("Expected nonempty decoded bytes for replacement")
            replacements[e.index] = bytes(raw)
        out = bytearray(self._data[:self._start])
        virtual = self._start
        for e in self.entries:
            pos = _HEADER.size + e.index * _RECORD.size + 256
            if e.is_dir:
                pack_into("<I", out, pos + 16, virtual)
                continue
            if e.index in replacements:
                payload = replacements[e.index]
                # Native raw storage uses a zero unpacked length.
                pack_into("<III", out, pos + 8, 0, len(payload), len(out))
                out.extend(payload)
                out.extend(b"\0" * (self._align(len(payload)) - len(payload)))
                virtual += self._align(len(payload))
            else:
                pack_into("<I", out, pos + 16, len(out))
                out.extend(self._data[e.offset:e.offset + self._align(e.stored_size)])
                virtual += self._align(e.size)
        data = bytes(out)
        rebuilt = Archive(data)
        for i, raw in replacements.items():
            if rebuilt.read(i) != raw:
                raise ValueError(f"RCX readback failed at {i}")
        return data

    def repack(self, destination: str | Path, changes: Mapping[Entry | int, bytes]) -> Path:
        """Validate in memory, then create a new output file. Never overwrite."""
        data = self.build(changes)
        dest = Path(destination)
        with dest.open("xb") as f:
            if f.write(data) != len(data):
                raise OSError("Short RCX write")
        if dest.read_bytes() != data:
            raise OSError("RCX output verification failed")
        return dest
