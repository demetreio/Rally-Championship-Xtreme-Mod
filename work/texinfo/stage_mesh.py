"""Read RCX 11 stage render meshes without changing the map or collision grid.

The map uses metre-scale world positions with -Y up. The horizontal plane is
X,Z. Each stage has its own origin. StageMesh.bounds gives its (minimum,
maximum) XYZ corners. StageMesh.driving_line gives successive X,Z knots of
the route spline. A positive signed area in X,Z means an upward face.

mesh_groups(path) yields primary name, secondary name or None, material
flags, surface number, vertices and locally rebased strip indices. Vertices
are the native (x,y,z,packed_color,u0,v0,u1,v1), with the upper color byte
controlling the weight of the second layer. The lower 24 bits hold lighting.
The positions and triangle strip lengths can also identify visible batches.

grass_triangles(path) yields (texture_key, a, b, c) where each vertex is
(x,y,z,packed_color,u,v). The upper byte now expresses the NON-grass weight
on all faces, including those with grass on the second texture layer.
"""
from functools import lru_cache
import json
from pathlib import Path
from struct import Struct, unpack_from

if __package__:
    from .rcx import Archive
else:
    from rcx import Archive

_HERE = Path(__file__).resolve().parent
_MATERIAL = Struct("<4IB10I")
_VERTEX = Struct("<3fI4f")
_NODE = Struct("<13I6f64x4i")


def _uint(data, offset):
    return unpack_from("<I", data, offset)[0]


def _driving_line(archive):
    entry, = [e for e in archive.files if e.name.lower() == "config.cfg"]
    config = archive.read(entry)
    if config[:4] != b"TCFG":
        raise ValueError("Missing stage configuration header")
    pos = 12
    while pos < len(config):
        tag, size = unpack_from("<4sI", config, pos)
        pos += 8
        if pos + size > len(config):
            raise ValueError("Truncated stage configuration")
        if tag == b"SPLN" and config[pos:pos+13].lower() == b"driving line\0":
            # Spline knots include two handles. Use the center point and
            # discard the artificial spline Y, which is not the ground height.
            if size < 424 or (size - 264) % 80:
                raise ValueError("Invalid driving spline")
            return [unpack_from("<f4xf", config, i + 32)
                    for i in range(pos + 264, pos + size, 80)]
        pos += size
    raise ValueError("Missing driving line")


class StageMesh:
    def __init__(self, path):
        self.path = Path(path)
        archive = Archive(self.path)
        self.driving_line = _driving_line(archive)
        entry, = [e for e in archive.files if e.name.lower().endswith(".map")]
        data = self.data = archive.read(entry)
        version, nodes, _ = unpack_from("<3I", data)
        if version != 11 or not nodes:
            raise ValueError(f"Unexpected map format in {self.path}")
        pos = 12
        self.leaves = []
        for node in range(nodes):
            info = _NODE.unpack_from(data, pos)
            i, leaf, _, _, render_count, _, first, groups, visible, _, nv, ni, ns = info[:13]
            if i != node or leaf > 1 or render_count > nv or visible > groups:
                raise ValueError(f"Invalid spatial node {node} in {self.path}")
            if not node:
                self.bounds = info[13:16], info[16:19]
                total_groups = groups
                faces = info[5]
            pos += _NODE.size
            if leaf:
                if first + groups > total_groups:
                    raise ValueError("Material range outside table")
                # The triangle list and acceleration grid include collision-only
                # points. Render strips reference just the visible vertex prefix.
                pos += 2 * ni
                strip = pos + _VERTEX.size * nv
                self.leaves.append((pos, render_count, strip, ns, first, visible))
                pos = strip + 2 * ns
                pos += 8 + 4 * _uint(data, pos + 4)
                for stride in (4, 8, 2):
                    pos += 4 + stride * _uint(data, pos)
        if _uint(data, pos) != total_groups:
            raise ValueError("Material count does not match root node")
        self.materials = pos + 4
        pos = self.materials + total_groups * _MATERIAL.size
        count = _uint(data, pos)
        pos += 4
        end = pos + count * 260
        if end + 4 * faces != len(data):
            raise ValueError("Unexpected surface table size")
        self.names = [data[i:i+260].partition(b"\0")[0].decode("cp1252").lower()
                      for i in range(pos, end, 260)]

    def groups(self, keys=None):
        for base, num_vertices, strip, num_indices, first, count in self.leaves:
            for idx in range(first, first + count):
                header = _MATERIAL.unpack_from(self.data, self.materials + idx * _MATERIAL.size)
                _, t0, t1, flags, surface = header[:5]
                if t0 == 0xffffffff:
                    continue
                primary = self.names[t0]
                secondary = self.names[t1] if flags & 8 else None
                if keys is not None and primary not in keys and secondary not in keys:
                    continue
                start, stop, index, length, _ = header[10:]
                if not (start < stop <= num_vertices and index + length <= num_indices):
                    raise ValueError(f"Invalid render group {idx} in {self.path}")
                block = memoryview(self.data)[base + start*32:base + stop*32]
                vertices = list(_VERTEX.iter_unpack(block))
                ids = unpack_from(f"<{length}H", self.data, strip + index*2)
                if not ids or min(ids) < start or max(ids) >= stop:
                    raise ValueError("Vertex index outside render group")
                yield primary, secondary, flags, surface, vertices, [i-start for i in ids]


def mesh_groups(path):
    mesh = path if isinstance(path, StageMesh) else StageMesh(path)
    yield from mesh.groups()


@lru_cache(maxsize=1)
def _grass_keys():
    materials = json.loads((_HERE / "materials_plus.json").read_text())
    entries = json.loads((_HERE.parent / "texture_work/entries.json").read_text())
    return {Path(rel).name.lower(): {
        name.lower(): key for _, name, key, _, _, fmt, _ in rows
        if fmt == 0x31545844 and materials.get(key) == "grass"
    } for rel, rows in entries.items() if rel.startswith("Levels/")}


def grass_triangles(path):
    mesh = path if isinstance(path, StageMesh) else StageMesh(path)
    keys = _grass_keys()[mesh.path.name.lower()]
    for primary, secondary, _, surface, vertices, ids in mesh.groups(keys):
        if surface not in (7, 8, 15, 16, 18):
            continue
        key = keys.get(primary) or keys[secondary]
        solo = secondary is None or (primary in keys and secondary in keys)
        points = []
        for x, y, z, color, u, v, s, t in vertices:
            if solo:
                color &= 0xffffff
            elif primary not in keys:
                color ^= 0xff000000
                u, v = s, t
            points.append((x, y, z, color, u, v))
        for i in range(2, len(ids)):
            j, k, l = ids[i-2], ids[i-1], ids[i]
            if j == k or j == l or k == l:
                continue
            if i & 1:
                j, k = k, j
            a, b, c = points[j], points[k], points[l]
            area = (b[0]-a[0])*(c[2]-a[2]) - (c[0]-a[0])*(b[2]-a[2])
            if area > 0.0001 and (a[3] & b[3] & c[3]) < 0xff000000:
                yield key, a, b, c
