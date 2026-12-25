"""Fit the existing grass points to local terrain and limit their offset radius.

Run after grass_points.py. Each headerless .slope holds one <bbBB per original
point, in the same order. X and Z derivatives of Y (positive down) use units
of 1/127, radius uses 2 mm units, and the final byte is reserved.
"""
import argparse
from concurrent.futures import ProcessPoolExecutor
from math import floor, hypot
from struct import Struct, unpack_from

from grass_points import BASE, DEST, LIMIT, POINT, TRACKS, turf
from texinfo.stage_mesh import StageMesh, grass_triangles


OUTPUT = BASE / "distance_scratch/RCX-Grass"
RECORD = Struct("<bbBB")
RADIUS = .36
MIN_RADIUS = .10       # The original clumps already spread up to .115 m.
PAD = .025             # Reserve the blade base width and rounding error.
EPS = .00045           # Allow for quantization of original XYZ float32s.
GRID = 4


def plane(a, b, c):
    """Signed edge distances inside a projected triangle and its Y gradient."""
    x, y, z = a[:3]
    bx, by, bz = b[0]-x, b[1]-y, b[2]-z
    cx, cy, cz = c[0]-x, c[1]-y, c[2]-z
    area = bx*cz - cx*bz
    if area <= .0001:
        return None
    sx, sz = (by*cz-cy*bz)/area, (bx*cy-cx*by)/area
    ab, ac, bc = hypot(bx, bz), hypot(cx, cz), hypot(cx-bx, cz-bz)
    return (x, y, z, sx, sz, -bz/ab, bx/ab, cz/ac, -cx/ac,
            (bz-cz)/bc, (cx-bx)/bc, area/bc)


def register(cells, a, b, c, data, kind, margin):
    x0 = floor((min(a[0], b[0], c[0])-margin)/GRID)
    x1 = floor((max(a[0], b[0], c[0])+margin)/GRID)
    z0 = floor((min(a[2], b[2], c[2])-margin)/GRID)
    z1 = floor((max(a[2], b[2], c[2])+margin)/GRID)
    for i in range(x0, x1+1):
        for j in range(z0, z1+1):
            entry = cells.get((i, j))
            if entry is not None:
                entry[kind].append(data)


def populate(cells, mesh):
    keys = turf()
    for key, a, b, c in grass_triangles(mesh):
        if key not in keys:
            continue
        pa, pb, pc = a[3] >> 24, b[3] >> 24, c[3] >> 24
        if min(pa, pb, pc) > 62:
            continue
        p = plane(a, b, c)
        if p is None or hypot(p[3], p[4]) > .880001:
            continue
        # A mixed material can become gravel before the end of the face.
        blend = None
        if max(pa, pb, pc) > 62:
            weights = plane((a[0], pa, a[2]), (b[0], pb, b[2]), (c[0], pc, c[2]))
            u, v = weights[3:5]
            scale = hypot(u, v)
            blend = ((62-pa)/scale, -u/scale, -v/scale)
        register(cells, a, b, c, (*p, blend), 0, EPS)
    # Match the road and water overlays excluded by grass_points.no_grass.
    for _, _, _, surface, vertices, ids in mesh.groups():
        if surface not in (2, 3, 5, 6, 17):
            continue
        for i in range(2, len(ids)):
            a, b, c = vertices[ids[i-2]], vertices[ids[i-1]], vertices[ids[i]]
            if i & 1:
                a, b = b, a
            p = plane(a, b, c)
            if p is not None:
                register(cells, a, b, c, p, 1, RADIUS+PAD)


def fit(x, y, z, faces, obstacles):
    for ax, ay, az, sx, sz, u, v, w, t, i, j, h, blend in faces:
        dx, dz = x-ax, z-az
        if abs(ay-y+sx*dx+sz*dz) > EPS:
            continue
        edge = min(dx*u+dz*v, dx*w+dz*t, dx*i+dz*j+h)
        if blend:
            edge = min(edge, blend[0]+blend[1]*dx+blend[2]*dz)
        if edge < -EPS:
            continue
        radius = min(RADIUS, max(MIN_RADIUS, edge-PAD))
        for ox, oy, oz, px, pz, u, v, w, t, i, j, h in obstacles:
            dx, dz = x-ox, z-oz
            # A separating edge is a conservative lower bound on distance
            # even if the nearest point of the overlay is a corner.
            dist = -min(dx*u+dz*v, dx*w+dz*t, dx*i+dz*j+h)
            if dist >= radius+PAD:
                continue
            # A bridge may also be separated vertically. Both separation
            # tests must fail before a projected point can hit the overlay.
            dy = abs(oy-y+px*dx+pz*dz)
            if dy > .405:
                delta = hypot(px-sx, pz-sz)
                if delta == 0:
                    continue
                dist = max(dist, (dy-.405)/delta)
            radius = min(radius, max(0., dist-PAD))
        # A conflicting overlay keeps the original center and no satellites.
        if radius < MIN_RADIUS:
            radius = 0.
        return round(sx*127), round(sz*127), floor(radius*500), 0
    return None


def build(number, levels=BASE/"RallyHD/Data/Levels", roots_dir=DEST, destination=OUTPUT):
    name = TRACKS[number-1]
    raw = (roots_dir / f"{number:02d}.bin").read_bytes()
    count, = unpack_from("<I", raw)
    if count > LIMIT or len(raw) != count * POINT.size + 4:
        raise ValueError(f"Unexpected root count for {name}")
    roots = memoryview(raw)[4:]
    cells = {(floor(x/GRID), floor(z/GRID)): ([], [])
             for x, y, z, color in POINT.iter_unpack(roots)}
    if count:
        populate(cells, StageMesh(levels/f"{name}.rcx"))
    out = bytearray(count * RECORD.size)
    full = missing = total = short = 0
    for idx, (x, y, z, color) in enumerate(POINT.iter_unpack(roots)):
        item = fit(x, y, z, *cells[floor(x/GRID), floor(z/GRID)])
        if item is None:
            missing += 1
            continue
        RECORD.pack_into(out, idx * RECORD.size, *item)
        total += item[2]
        full += item[2] == 180
        short += item[2] < 50
    target = destination / f"{number:02d}.slope"
    target.write_bytes(out)
    if target.read_bytes() != out:
        raise IOError(target)
    stats = count, full, missing, short, total
    print(summary(f"{number:02d} {name:10s}", *stats), flush=True)
    return stats


def summary(label, count, full, missing, short, total):
    mean = total / (500 * max(count, 1))
    return (f"{label} {count:7d} roots   {full:7d} full   {missing} unmatched"
            f"   {short} center only   {mean:.3f} m mean")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=int, nargs="*")
    stages = parser.parse_args().stage or list(range(1, 25))
    if len(set(stages)) != len(stages) or not all(1 <= i <= 24 for i in stages):
        parser.error("Use unique stage numbers from 1 to 24.")
    OUTPUT.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(max_workers=5) as pool:
        reports = list(pool.map(build, stages))
    print(summary("Total        ", *map(sum, zip(*reports))))
