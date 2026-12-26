"""Build the Georgian race data from the same world-space points as the road.

The XZ plane is horizontal. Up is -Y. The donor supplies record names, camera
options and references to its own assets. All positions are generated locally.
"""
from bisect import bisect_left
import math
from struct import pack, pack_into, unpack_from

START = 20
RUNOUT = 20
GATES = 9
SIGN_OFFSET = 4.1


def _name(data):
    return bytes(data.partition(b'\0')[0]).lower()


def _records(data, size):
    if not data or len(data) % size:
        raise ValueError(f'Expected {size}-byte records')
    return [bytearray(data[i:i+size]) for i in range(0, len(data), size)]


def _distances(points):
    if len(points) < 70 or not all(len(p) == 3 and all(map(math.isfinite, p)) for p in points):
        raise ValueError('Expected a continuous road with room before and after the race')
    distances = [0.]
    for (x, _, z), (xx, _, zz) in zip(points, points[1:]):
        step = math.hypot(xx-x, zz-z)
        if step < 0.01:
            raise ValueError('Repeated road sample')
        distances.append(distances[-1] + step)
    return distances


def _forward(points, i):
    x, _, z = points[max(0, i-1)]
    xx, _, zz = points[min(len(points)-1, i+1)]
    n = math.hypot(xx-x, zz-z)
    if n < .01:
        raise ValueError(f'Road reverses at knot {i}')
    return (xx-x)/n, (zz-z)/n


def _offset(points, i, left, height=0.):
    x, y, z = points[i]
    dx, dz = _forward(points, i)
    return x-left*dz, y-height, z+left*dx


def _matrix(record, offset, points, i, left=0., sign=False):
    # The car's nose is local -Z. The timing board faces the other way.
    x, z = _forward(points, i)
    if sign:
        x, z = -x, -z
    location = _offset(points, i, left, .0 if sign else .08)
    pack_into('<16f', record, offset, -z, 0, x, 0, 0, 1, 0, 0,
              -x, 0, -z, 0, *location, 1)


def _spline(header, points):
    # Each Bezier knot stores incoming handle, centre and outgoing handle.
    buf = bytearray(header)
    for i, p in enumerate(points):
        prev = points[max(0, i-1)]
        nxt = points[min(len(points)-1, i+1)]
        tangent = [(b-a)/6 for a, b in zip(prev, nxt)]
        buf.extend(pack('<II', 2, 0))
        for sign in (-1, 0, 1):
            xyz = [v + sign*d for v, d in zip(p, tangent)]
            buf.extend(pack('<6f', *xyz, -1, -1, -1))
    return bytes(buf)


def _limits(points, side):
    # Match the two ends of the left and right reset boundaries beyond the
    # run-in and run-out. Keep the boundaries wider than the timing signs.
    last = len(points)-1
    result = [_offset(points, i, side*7.5) for i in range(2, last-1, 3)]
    return [points[0], *result, points[-1]]


def _cameras(data, points, start, finish):
    cameras = _records(data, 628)
    scene = [cam for cam in cameras if _name(cam[:260]) == b'scenecamera.obj']
    if len(scene) != 1 or len(cameras) < 3:
        raise ValueError('Expected the Scottish 2 camera set')
    # Preserve the scene camera's far plane, including the graphics mod setting.
    pack_into('<3f', scene[0], 588, *points[start])
    pack_into('<3f', scene[0], 616, *points[start+3])
    roadside = sorted((cam for cam in cameras if cam is not scene[0]), key=_name)
    for k, cam in enumerate(roadside):
        i = start + round((finish-start)*k/(len(roadside)-1))
        eye = _offset(points, i-2, 4.4 if k % 2 else -4.4, 2.8)
        target = _offset(points, i+2, 0., .9)
        length = math.dist(eye, target)
        x, y, z = ((b-a)/length for a, b in zip(eye, target))
        h = math.hypot(x, z)
        pack_into('<16f', cam, 540, z/h, 0, -x/h, 0, x, y, z, 0,
                  x*y/h, -h, z*y/h, 0, *eye, 1)
        pack_into('<3f', cam, 616, *target)
    return b''.join(cameras)


def gates(points, turtle=False):
    """The native timing boards and the roadside post exclusions use the same knots."""
    ds = _distances(points)
    first, finish = START+1, len(points)-1-RUNOUT
    gates = [first] + [bisect_left(ds, ds[first] + (ds[finish]-ds[first])*i/(GATES-1))
                       for i in range(1, GATES-1)] + [finish]
    if turtle:
        # Keep each split near its scheduled distance but off the apex.
        for n,i in enumerate(gates[1:-1],1):
            for j in range(i,min(i+11,gates[n+1])):
                a,b=_forward(points,j-6)
                c,d=_forward(points,j+6)
                if a*c+b*d>math.cos(math.radians(10)):
                    gates[n]=j
                    break
    if len(set(gates)) != GATES:
        raise ValueError('Not enough road for timing gates')
    return gates


def config(original: bytes, points: list[tuple[float, float, float]], turtle=False) -> bytes:
    """Replace Scottish 2's complete race layout, retaining its nine timing gates."""
    checkpoints=gates(points,turtle)
    first,finish=checkpoints[0],checkpoints[-1]
    if original[:12] != pack('<4sII', b'TCFG', 4, 5):
        raise ValueError('Unexpected TCFG header')
    buf = bytearray(original[:12])
    pos = 12
    required = {b'ENVO', b'MESH', b'INSU', b'CAMP', b'SUN ', b'STRT', b'CHKP', b'SNDT'}
    paths = {b'driving line': points, b'driving limit left': _limits(points, 1),
             b'driving limit right': _limits(points, -1)}
    while pos < len(original):
        tag, size = unpack_from('<4sI', original, pos)
        pos += 8
        data = bytearray(original[pos:pos+size])
        pos += size
        if len(data) != size or (tag != b'SPLN' and tag not in required):
            raise ValueError(f'Unexpected stage record {tag!r}')
        required.discard(tag)
        if tag == b'SPLN':
            data = _spline(data[:264], paths.pop(_name(data[:260])))
        elif tag == b'STRT':
            _matrix(data, 260, points, START)
        elif tag == b'CHKP':
            checks = _records(data, 284)
            if len(checks) != GATES:
                raise ValueError('Unexpected number of gates')
            for check, i in zip(checks, checkpoints):
                pack_into('<6f', check, 260, *_offset(points, i, 10), *_offset(points, i, -10))
            data = b''.join(checks)
        elif tag == b'INSU':
            # Only mesh 33, the native timing board, belongs on the new course.
            signs = [r for r in _records(data, 588) if _name(r[260:520]) == b'33']
            places = [(i, s) for i in checkpoints[1:-1] for s in (-SIGN_OFFSET, SIGN_OFFSET)]
            if len(signs) != len(places):
                raise ValueError('Expected the Scottish 2 timing boards')
            for sign, (i, offset) in zip(signs, places):
                _matrix(sign, 520, points, i, offset, sign=True)
            data = b''.join(signs)
        elif tag == b'CAMP':
            data = _cameras(data, points, START, finish)
        elif tag == b'SNDT':
            crowd = [r for r in _records(data, 604) if b'crowd' in _name(r[260:520])][:2]
            if len(crowd) != 2:
                raise ValueError('Missing start and finish crowd events')
            for record, i in zip(crowd, (first, finish)):
                pack_into('<3f', record, 568, *_offset(points, i, 5.2, 1.4))
            data = b''.join(crowd)
        buf.extend(pack('<4sI', tag, len(data)))
        buf.extend(data)
    if required or paths:
        raise ValueError('Missing Scottish 2 race data')
    return bytes(buf)


def pacenotes(points: list[tuple[float, float, float]], turtle=False) -> bytes:
    """Generate native .pn bend calls, giving faster bends more advance notice."""
    ds = _distances(points)
    finish = len(points)-1-RUNOUT
    bends = []
    for i in range(START+7, finish-4):
        before = max(0, bisect_left(ds, ds[i]-34)-1)
        after = min(len(points)-1, bisect_left(ds, ds[i]+34))
        ax, _, az = points[before]
        bx, _, bz = points[i]
        cx, _, cz = points[after]
        ux, uz, vx, vz = bx-ax, bz-az, cx-bx, cz-bz
        angle = math.degrees(math.atan2(ux*vz-uz*vx, ux*vx+uz*vz))
        if abs(angle) >= 13:
            bends.append((abs(angle), i, angle > 0))
    # Pick the strongest bend within each calling window. Shorter spacing is
    # allowed through alternating bends. Positive turns are left in this frame.
    selected = []
    for angle, i, left in sorted(bends, reverse=True):
        if any(abs(ds[i]-ds[j]) < (94 if left == side else 60) for j, _, side in selected):
            continue
        selected.append((i, angle, left))
    calls = []
    earliest = ds[START+1]+3
    for i, angle, left in sorted(selected):
        grade = bisect_left([17, 24, 33, 45, 90 if turtle else 59], angle)
        code = (20, 19, 18, 17, 16, 14)[grade] if left else (21, 22, 23, 24, 25, 27)[grade]
        trigger = max(ds[START]+1, ds[i] - (130-5*grade))
        if turtle:
            # Wait for the start line and the previous apex. Give the
            # switchbacks extra braking distance after the long straights.
            trigger = max(earliest, ds[i] - (140 if grade==5 else 130-5*grade))
        if calls:
            trigger = max(trigger, calls[-1][0]+47)
        if trigger < ds[i]-20:
            calls.append((trigger, code))
            earliest = ds[i]
    # Route samples are spaced nearly uniformly. Normalize over the full spline,
    # including both tails. Header stores count and allocated count.
    records = [pack('<fBBHII', distance/ds[-1], 0, 0xcd, code, 0, 0xcdcdcdcd)
               for distance, code in calls]
    if not records:
        records.append(pack('<fBBHII', ds[START]/ds[-1], 2, 0xcd, 10, 0, 0xcdcdcdcd))
    return pack('<4I', len(records), len(records), 0, 0) + b''.join(records)
