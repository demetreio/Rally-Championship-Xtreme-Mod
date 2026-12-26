"""Deterministic Georgian Rally planting for the RCX woodland and grass passes.

The stage mesh supplies XYZ in metres, with Y increasing downhill. Sampling
the actual terrain faces keeps the roots on the rendered ground. Crossed
canopy sprites, solid rocks and logs use the existing woods.bin materials.
"""
from collections import defaultdict
from itertools import pairwise
from math import atan2, floor, hypot, sin, tau
from random import Random
from struct import Struct, pack
from . import lake


PLANT = Struct('<6fII')  # renderer/woodland.h, Plant
ROOT = Struct('<3fI')    # renderer/verge.h, Seed
FOOT = Struct('<bbBB')   # renderer/blades.h, Footprint
CELL = 5
REACH = 24


def _corridor(points):
    """Get distances to the closest road segment, including other hairpin legs."""
    cells = defaultdict(list)
    for (x, _, z), (u, _, v) in pairwise(points):
        dx, dz = u-x, v-z
        if not (dx or dz):
            continue
        segment = x, z, dx, dz, 1/(dx*dx + dz*dz)
        for i in range(floor((min(x, u)-REACH)/CELL), floor((max(x, u)+REACH)/CELL)+1):
            for j in range(floor((min(z, v)-REACH)/CELL), floor((max(z, v)+REACH)/CELL)+1):
                cells[i, j].append(segment)

    # A segment farther than one cell diagonal beyond the closest at
    # the centre cannot win anywhere in the cell. Prune once per cell.
    def squared(x, z, segment):
        a, b, dx, dz, inv = segment
        x -= a
        z -= b
        t = (x*dx + z*dz)*inv
        if t > 0:
            t = min(1., t)
            x -= dx*t
            z -= dz*t
        return x*x + z*z

    for (i, j), segments in cells.items():
        scores = [squared((i+.5)*CELL, (j+.5)*CELL, item) for item in segments]
        limit = (min(scores)**.5 + 1.415*CELL)**2
        cells[i, j] = [item for item, score in zip(segments, scores) if score <= limit]

    def distance(x, z):
        nearby = cells.get((floor(x/CELL), floor(z/CELL)), ())
        return min((squared(x, z, item) for item in nearby), default=REACH**2)**.5
    def touches(a, b, c):
        xs, zs = (a[0], b[0], c[0]), (a[2], b[2], c[2])
        return any((i, j) in cells
                   for i in range(floor(min(xs)/CELL), floor(max(xs)/CELL)+1)
                   for j in range(floor(min(zs)/CELL), floor(max(zs)/CELL)+1))
    return distance, touches


def _colour(rgb, gain):
    r, g, b = (min(255, round(n*gain)) for n in rgb)
    return 0xff000000 | r << 16 | g << 8 | b


def _plant(rng, x, z, distance, dx, dz, tree):
    """Return kind, width, height, yaw, lighting and trunk/prop clearance."""
    yaw = rng.random()*tau
    # Groups of turning leaves on sheltered slopes, with some cooler stands.
    warmth = .50 + .24*sin(.044*x+.036*z) + .21*sin(.077*z-.055*x)
    light = rng.uniform(.86, 1.04)
    if tree:
        kind = rng.choice((0, 2, 2, 2, 3, 3, 3, 3, 3))
        height = rng.uniform(10.2, 19.5) * (.79 if distance < 10 else 1)
        width = min(12., 2*(distance-3.85), height*rng.uniform(.78, 1.)*(.44, .44, .60, .74)[kind])
        pad = min(2.05, max(1.3, .20*width))
        turn = max(0., min(1., warmth + rng.uniform(-.28, .28))) if kind else 0
        rgb = 217+48*turn, 234-80*turn, 210-110*turn
    else:
        kind = rng.choice((6, 6, 6, 7, 8, 8, 8, 8, 9, 9, 10))
        if kind == 10 and hypot(dx, dz) > .27:
            kind = 9
        if kind == 10:
            # Logs lie along a contour so neither cut end floats above a bank.
            width, height = rng.uniform(1.6, 3.2), rng.uniform(.22, .43)
            yaw = atan2(dx, -dz)
        elif kind == 9:
            width = rng.uniform(.36, 1.46)
            height = width*rng.uniform(.47, .76)
        else:
            width = rng.uniform(.72, 1.6) * (.87 if kind == 8 else 1)
            height = width*rng.uniform(.53, .78) * (.73 if kind == 8 else 1)
        pad = width*.55 + .06
        rgb = (227, 231-46*warmth, 175) if kind < 9 else (221, 216, 206)
    return kind, width, height, yaw, _colour(rgb, light), pad


def build(points, triangles, stage=25, sites=None):
    """Build course scenery. Return paths relative to Data and their bytes."""
    if len(points) < 2:
        raise ValueError('Missing Georgian road centreline')
    distance, touches = _corridor(points)
    gates = (points[20], points[-21]) if len(points) > 41 else ()
    rng = Random(0x53414241 if stage==25 else 0x4c414b45)
    rand = rng.random
    occupied = defaultdict(list)
    woods, roots, slopes = bytearray(), bytearray(), bytearray()
    for a, b, c in triangles:
        x0, y0, z0 = a
        u, v, w = b[0]-x0, b[1]-y0, b[2]-z0
        p, q, r = c[0]-x0, c[1]-y0, c[2]-z0
        det = u*r-w*p
        if det <= .0001:
            continue
        dx, dz = (v*r-w*q)/det, (u*q-v*p)/det
        slope = hypot(dx, dz)
        if slope > .91:
            continue
        # The nearest possible distance in the triangle is bounded below by
        # the distance at one vertex minus the longest edge from that vertex.
        ab, ac, bc = hypot(u, w), hypot(p, r), hypot(u-p, w-r)
        near = distance(x0, z0)-max(ab, ac) if touches(a, b, c) else REACH
        trees = int(.5*det*(.100 if near < 14 else .051) + rand())
        props = int(.5*det*.126 + rand()) if near < 22 and slope < .62 else 0
        grass = int(.5*det*1.65 + rand()) if near < 15 and slope < .79 else 0
        for index in range(trees + props + grass):
            s, t = rand(), rand()
            if s+t > 1:
                s, t = 1-s, 1-t
            x, y, z = x0+u*s+p*t, y0+v*s+q*t, z0+w*s+r*t
            if stage==26 and 320<x<755 and z>464:
                if z>530 and lake.distance(x,z)<3:
                    continue
                if index<trees and lake.overlook(x,z):
                    continue
            if sites and sites.reserved(x,z,index<trees):
                continue
            d = distance(x, z)
            if index >= trees + props:
                if d < 3.99 or d > 15:
                    continue
                cover = .64 + .28*sin(.89*x+.62*z) + .20*sin(1.38*z-.81*x)
                if rand() > cover*min(1., (15-d)/6):
                    continue
                # Limit tuft offsets to this face and retain signed Y slopes.
                edge = det*min(s/ac, t/ab, (1-s-t)/bc)
                radius = min(171, int(520*edge))
                if radius < 18:
                    continue
                shade = .5+.5*sin(.16*x-.13*z)
                colour = _colour((73+22*shade, 87+4*shade, 40), rng.uniform(.71, 1.12))
                if stage==26:
                    x=-x
                roots.extend(ROOT.pack(x, y, z, colour))
                slopes.extend(FOOT.pack(round((-127 if stage==26 else 127)*dx), round(127*dz), radius, 0))
                continue

            tree = index < trees
            if (tree and d < 6.15) or (not tree and not 4.85 < d < 22):
                continue
            if d < 11 and any(hypot(x-gx, z-gz) < 14 for gx, _, gz in gates):
                continue
            cover = .80 + .17*sin(.069*x+.051*z) + .20*sin(.115*z-.048*x)
            if rand() > cover:
                continue
            kind, width, height, yaw, colour, pad = _plant(rng, x, z, d, dx, dz, tree)
            if not tree and d < 4.04+pad:
                continue
            i, j = floor(x/CELL), floor(z/CELL)
            if any((x-ox)**2 + (z-oz)**2 < (pad+clearance)**2
                   for ii in (i-1, i, i+1) for jj in (j-1, j, j+1)
                   for ox, oz, clearance in occupied.get((ii, jj), ())):
                continue
            occupied[i, j].append((x, z, pad))
            if stage==26:
                # Reserve the original spacing above. Both the baked forest
                # and the renderer must consume the same filtered records.
                if tree and lake.beach(x,y,z):
                    continue
                x,yaw=-x,tau*.5-yaw
            woods.extend(PLANT.pack(x, y, z, width, height, yaw, colour, kind))

    nw, nr = len(woods)//PLANT.size, len(roots)//ROOT.size
    if not (0 < nw <= 150000 and 0 < nr <= 600000):
        raise ValueError(f'Invalid RCX scenery counts: {nw} woodland, {nr} grass')
    return {f'RCX-Grass/{stage}.woods': pack('<I', nw)+woods,
            f'RCX-Grass/{stage}.bin': pack('<I', nr)+roots,
            f'RCX-Grass/{stage}.slope': bytes(slopes)}
