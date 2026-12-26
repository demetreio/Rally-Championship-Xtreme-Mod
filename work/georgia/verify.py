"""Read back the installed Sabaduri stage, independently of its generators."""
from collections import Counter, defaultdict
from itertools import pairwise
from math import dist, floor, hypot, isfinite
from pathlib import Path
from struct import Struct, unpack_from, iter_unpack
import sys

if __package__ and '.' in __package__:
    from ..texinfo.rcx import Archive
    from ..texinfo.stage_mesh import StageMesh
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from texinfo.rcx import Archive
    from texinfo.stage_mesh import StageMesh

NODE = Struct('<13I6f16f4i')
GROUP = Struct('<4IB10I')
VERTEX = Struct('<3fI4f')
SURFACES = {2: 'tex03420.tex', 3: 'tex03713.tex', 7: 'tex03701.tex'}


def _check(ok, message):
    if not ok:
        raise ValueError(message)


def _cell(x, z):
    # Interleave X and Z from the top of the three-level spatial subdivision.
    return sum((2*((x >> b) & 1) + ((z >> b) & 1)) * 4**b for b in range(3))


def _axis(value, lo, hi):
    return min(7, max(0, floor(8*(value-lo)/(hi-lo))))


def _array(raw, pos, fmt):
    n, = unpack_from('<I', raw, pos)
    row = Struct(fmt)
    end = pos+4+n*row.size
    _check(end <= len(raw), 'Truncated collision array')
    return list(row.iter_unpack(raw[pos+4:end])), end


def _trunks(vertices, ids, roots):
    """Match hidden, outward-facing solids one-to-one against the planted trees."""
    _check(len(ids)%12==0, 'Truncated trunk mesh')
    for offset in range(0,len(ids),12):
        corners = ids[offset:offset+12:3]
        tip = ids[offset+2]
        x, y, z = vertices[tip][:3]
        root = roots.pop((x,z), None)
        _check(root is not None, 'Unmatched or duplicate trunk')
        ground, height, radius = root
        _check(abs(y-(ground-.94*height))<.001, 'Trunk height mismatch')
        for side, index in enumerate(corners):
            following = corners[(side+1)%4]
            i = offset+side*3
            _check(ids[i+1]==following and ids[i+2]==tip, 'Open trunk wall')
            u,v,w = vertices[index][:3]
            a,_,b = vertices[following][:3]
            _check(abs(v-ground-.6)<.001 and abs(abs(u-x)-radius)<.001 and
                   abs(abs(w-z)-radius)<.001, 'Trunk width or depth mismatch')
            _check((u-x)*(b-z) > (a-x)*(w-z), 'Reversed trunk wall')


def _grid(mesh, roots):
    """Check quadtree, indices, strip winding, cells, spans and collision face bounds."""
    raw = mesh.data
    _, node_count, _ = unpack_from('<3I', raw)
    groups, = unpack_from('<I', raw, mesh.materials-4)
    extrema = mesh.materials + groups*GROUP.size + 4 + len(mesh.names)*260
    parents = {0: None}
    road = []
    counts = Counter()
    pos, next_group, next_index = 12, 0, 0
    for node in range(node_count):
        h = NODE.unpack_from(raw, pos)
        pos += NODE.size
        ix, leaf, base, size, render, faces, first, nmat, visible, _, nv, ni, ns = h[:13]
        bounds = h[13:19]
        children = [c for c in h[-4:] if c != -1]
        _check(ix == node and node in parents and bool(children) != bool(leaf), f'Bad spatial node {node}')
        _check(all(isfinite(a) for a in h[13:35]) and all(bounds[i] <= bounds[i+3] for i in range(3)),
               f'Invalid extents at node {node}')
        if node:
            outer = parents[node]
            _check(all(outer[j] <= bounds[j] and bounds[j+3] <= outer[j+3] for j in range(3)),
                   f'Node {node} leaves its parent bounds')
        _check(size == faces*3 and base == next_index and first == next_group and first+nmat <= groups,
               f'Invalid face or material ranges at node {node}')
        for child in children:
            _check(node < child < node_count and child not in parents, 'Invalid quadtree child')
            parents[child] = bounds
        if not leaf:
            continue
        _check(ni == size and 0 < render <= nv and nmat == visible+int(render<nv), f'Invalid leaf counts at {node}')
        next_index += ni
        next_group += nmat
        indices = unpack_from(f'<{ni}H', raw, pos)
        pos += ni*2
        verts = list(VERTEX.iter_unpack(raw[pos:pos+nv*VERTEX.size]))
        pos += nv*VERTEX.size
        strips = unpack_from(f'<{ns}H', raw, pos)
        pos += ns*2
        _check(max(indices) < nv and max(strips) < render, f'Bad vertex index at {node}')
        for v in verts:
            _check(all(bounds[i] <= v[i] <= bounds[i+3] for i in range(3))
                   and all(map(isfinite, v[4:])), f'Invalid vertex at node {node}')
        level, = unpack_from('<I', raw, pos)
        cells, pos = _array(raw, pos+4, '<HH')
        pairs, pos = _array(raw, pos, '<HH')
        spans, pos = _array(raw, pos, '<IHH')
        refs, pos = _array(raw, pos, '<H')
        owners = {}
        next_face = base
        for j in range(first, first+nmat):
            g = GROUP.unpack_from(raw, mesh.materials+GROUP.size*j)
            _, texture, _, flags, surface, start, n, nf, _, _, low, high, si, length, _ = g
            _check(start == next_face and start < start+n <= base+ni
                   and start % 3 == 0 and n == 3*nf and 0 <= low < high <= nv and si+length <= ns,
                   f'Invalid material {j}')
            next_face += n
            if j>=first+visible:
                _check((texture,flags,surface,low,high,si,length,g[-1])==
                       (0xffffffff,9220,0,render,nv,0,0,0), f'Wrong trunk group {j}')
                ids = indices[start-base:start-base+n]
                _check(low <= min(ids) <= max(ids) < high, 'Trunk uses render vertices')
                _trunks(verts, ids, roots)
                counts[0] += nf
                for t in range((start-base)//3,(start-base+n)//3):
                    owners[t] = j, surface
                continue
            _check(texture<len(mesh.names) and high<=render, 'Bad render material')
            if surface in SURFACES:
                _check(flags & 8192 and mesh.names[texture] == SURFACES[surface], f'Wrong surface {j}')
            else:
                # The roadside planes can be vertical and have no collision volume.
                _check(surface == 14 and flags in (6, 262), f'Unexpected visual material {j}')
            # Visible faces have both a strip and a triangle list.
            ids = strips[si:si+length]
            _check(low <= min(ids) <= max(ids) < high, f'Strip leaves vertex span at material {j}')
            rendered = Counter()
            for k in range(2, len(ids)):
                a, b, c = ids[k-2:k+1]
                if a != b and b != c and c != a:
                    rendered[(b,a,c) if k % 2 else (a,b,c)] += 1
            for t in range((start-base)//3, (start-base+n)//3):
                abc = indices[3*t:3*t+3]
                _check(rendered[abc] > 0, f'Face {t} missing from strip in leaf {node}')
                rendered[abc] -= 1
                word, = unpack_from('<I', raw, extrema+4*(base//3+t))
                _check(bool(word & (1<<31)) == bool(flags & 8192), f'Collision flag at {node}/{t}')
                counts[surface] += 1
                if flags & 8192:
                    owners[t] = j, surface
            _check(not any(rendered.values()), f'Unexpected strip faces at material {j}')
        _check(next_face == base+ni, f'Unassigned triangles at node {node}')
        if not owners:
            _check(not (pairs or spans or refs or any(n for n, _ in cells)),
                   f'Visual-only node {node} has collision data')
            continue
        _check(bounds[0] < bounds[3] and bounds[2] < bounds[5] and level == 3 and len(cells) == 64,
               f'Unexpected collision grid dimensions at {node}')
        _check(all(key < len(spans) for key, in refs)
               and all(0 < n and off+n <= len(pairs) for _,n,off in spans)
               and all(t in owners and owners[t][0] == mat for t,mat in pairs), f'Invalid references at {node}')
        found = defaultdict(set)
        buckets = [[] for _ in range(64)]
        for cell, (n, start) in enumerate(cells):
            _check(start+n <= len(refs), f'Truncated cell {node}/{cell}')
            for key, in refs[start:start+n]:
                _, count, offset = spans[key]
                for t, mat in pairs[offset:offset+count]:
                    found[t].add(cell)
                    if owners[t][1] == 2:
                        buckets[cell].append(tuple(verts[q] for q in indices[3*t:3*t+3]))
        if any(buckets):
            road.append((bounds, buckets))
        for t in owners:
            abc = [verts[q] for q in indices[3*t:3*t+3]]
            a, b, c = abc
            word, = unpack_from('<I', raw, extrema+4*(base//3+t))
            if owners[t][1]==0:
                _check(word>>31==0, 'Unexpected hidden face flag')
            else:
                _check((b[0]-a[0])*(c[2]-a[2]) > (b[2]-a[2])*(c[0]-a[0]),
                       f'Inverted collision face at {node}/{t}')
            ranges = []
            for axis in range(3):
                vals = [v[axis] for v in abc]
                lo, hi = min(vals), max(vals)
                a, b = word >> (4*axis) & 3, word >> (4*axis+2) & 3
                _check(a < 3 and b < 3 and vals[a] == lo and vals[b] == hi, f'Bad extrema {node}/{t}')
                if axis != 1:
                    # Allow for quantization at an exact cell edge.
                    f = lambda value: _axis(value, bounds[axis], bounds[axis+3])
                    pad = min(.001, (hi-lo)*.25)
                    ranges.append(range(f(lo+pad), f(hi-pad)+1))
            _check(all(_cell(x,z) in found[t] for x in ranges[0] for z in ranges[1]),
                   f'Physical triangle {node}/{t} missing from collision grid')
    _check(pos+4 == mesh.materials and next_group == groups and extrema+4*(next_index//3) == len(raw),
           'Spatial tree does not cover map')
    _check(all(counts[k] > 0 for k in SURFACES), 'Missing road, shoulder or ground')
    _check(not roots, 'Missing tree collisions')
    return road, counts


def _height(road, point, tolerance):
    """Query the actual acceleration grid, then interpolate asphalt at X,Z."""
    x,y,z = point
    for (x0, _, z0, x1, _, z1), cells in road:
        if not (x0 <= x <= x1 and z0 <= z <= z1):
            continue
        for a,b,c in cells[_cell(_axis(x,x0,x1), _axis(z,z0,z1))]:
            ux,uz,vx,vz = b[0]-a[0], b[2]-a[2], c[0]-a[0], c[2]-a[2]
            det = ux*vz-uz*vx
            _check(det > 0, 'Reversed or flat collision face on road')
            s = ((x-a[0])*vz-(z-a[2])*vx)/det
            t = ((z-a[2])*ux-(x-a[0])*uz)/det
            if min(s, t, 1-s-t) >= -.0004:
                h = a[1]+s*(b[1]-a[1])+t*(c[1]-a[1])
                if abs(h-y) <= tolerance:
                    return
    raise ValueError(f'No physical asphalt within {tolerance} m of {point}')


def _race(archive, mesh, road, pn):
    cfg = archive.read(next(e for e in archive.files if e.name.lower() == 'config.cfg'))
    _check(cfg[:4] == b'TCFG', 'Invalid race settings')
    chunks = {}
    pos = 12
    while pos < len(cfg):
        tag, n = unpack_from('<4sI', cfg, pos)
        raw = cfg[pos+8:pos+8+n]
        pos += 8+n
        _check(len(raw) == n, 'Truncated race settings')
        key = raw[:260].partition(b'\0')[0].lower() if tag == b'SPLN' else tag
        chunks[key] = raw
    for key in (b'driving line', b'driving limit left', b'driving limit right'):
        _check(len(chunks[key]) >= 424 and (len(chunks[key])-264) % 80 == 0, 'Invalid race spline')
    spline = chunks[b'driving line']
    pts = [unpack_from('<3f', spline, i+32) for i in range(264, len(spline), 80)]
    _check([(x,z) for x,_,z in pts] == mesh.driving_line, 'Driving line mismatch')
    for point in pts:
        _height(road, point, .01)
    for a,b in pairwise(pts):
        _check(1 < dist(a,b) < 8, 'Discontinuity in driving line')
        x,y,z = ((u+v)/2 for u,v in zip(a,b))
        dx,dz = b[0]-a[0], b[2]-a[2]
        for offset in (-2.4, 0, 2.4):
            q = offset/hypot(dx,dz)
            _height(road, (x-q*dz, y, z+q*dx), .15)
    car = unpack_from('<16f', chunks[b'STRT'], 260)
    _height(road, car[12:15], .2)
    _check(dist(car[12:15], pts[20]) < .2, 'Spawn leaves the road centre')
    dx,dz = pts[21][0]-pts[19][0], pts[21][2]-pts[19][2]
    _check(-(car[8]*dx + car[10]*dz)/hypot(dx,dz) > .999, 'Car facing the wrong direction')
    gates = []
    for x,y,z,u,v,w in iter_unpack('<260x6f', chunks[b'CHKP']):
        mid = ((x+u)/2, (y+v)/2, (z+w)/2)
        i = min(range(len(pts)), key=lambda k: dist(mid, pts[k]))
        _check(0 < i < len(pts)-1 and dist(mid,pts[i]) < .01, 'Timing gate off course')
        _height(road, mid, .01)
        dx,dz = pts[i+1][0]-pts[i-1][0], pts[i+1][2]-pts[i-1][2]
        _check((dx*(z-w)-dz*(x-u))/hypot(dx,dz) > 8, 'Reversed or narrow gate')
        gates.append(i)
    _check(len(gates) == 9 and gates == sorted(set(gates)) and gates[0] == 21
           and gates[-1] == len(pts)-21, 'Missing or unordered timing gates')
    count, capacity = unpack_from('<II', pn)
    _check(0 < count <= capacity and len(pn) == 16*(count+1), 'Invalid pacenote size')
    last = -1
    for t,kind,code in iter_unpack('<fBxH8x', pn[16:]):
        _check(last < t < 1 and t >= 0 and kind < 3 and code < (42,20,11)[kind], 'Invalid pacenote')
        last = t
    distance = sum(dist(a,b) for a,b in pairwise(pts[20:gates[-1]+1]))
    return dict(knots=len(pts), gates=len(gates), pacenotes=count, distance_m=round(distance, 1))


def _scenery(folder, archive, line):
    # Index nearby road segments so we can test the clearance of every trunk
    # against both sides of a hairpin, independently of the placement code.
    nearby = defaultdict(list)
    for (x,z),(u,v) in pairwise(line):
        for i in range(floor((min(x,u)-7)/10),floor((max(x,u)+7)/10)+1):
            for j in range(floor((min(z,v)-7)/10),floor((max(z,v)+7)/10)+1):
                nearby[i,j].append((x,z,u-x,v-z))
    index = (folder/'stages.bin').read_bytes()
    magic, count = unpack_from('<II', index)
    rows = list(iter_unpack('<II', index[8:]))
    signatures = dict(rows)
    _check(magic == 0x31584352 and 0 < count < 16384 and count == len(signatures) == len(rows)
           and sorted(rows) == rows, 'Invalid renderer index')
    for name in SURFACES.values():
        tile = archive.read(next(e for e in archive.files if e.name.lower() == name))
        tag, version, w, h, fmt, levels = unpack_from('<6I', tile)
        _check((tag,version,fmt) == (0xda7adde,1,0x31545844) and levels == max(w,h).bit_length()
               and len(tile) == 24 + sum(max(4,w>>i)*max(4,h>>i)//2 for i in range(levels)), name)
        # Match courseTile() in renderer/verge.h.
        key = 2166136261 ^ w ^ (h<<16) ^ fmt
        for j in (1, 2, 3):
            off = 24 + (h*j//16)*w*2 + w
            for b in tile[off:off+32]:
                key = ((key ^ b)*16777619) & 0xffffffff
        _check(signatures.get(key) == 1 << 24, f'Wrong stage signature for {name}')
    woods = (folder/'25.woods').read_bytes()
    grass = (folder/'25.bin').read_bytes()
    slopes = (folder/'25.slope').read_bytes()
    nw, = unpack_from('<I', woods)
    nr, = unpack_from('<I', grass)
    _check(0 < nw <= 150000 and len(woods) == 4+32*nw, 'Invalid woodland count')
    _check(0 < nr <= 600000 and len(grass) == 4+16*nr and len(slopes) == 4*nr, 'Bad grass count')
    roots = {}
    for x,y,z,w,h,angle,colour,k in iter_unpack('<6fII', woods[4:]):
        _check(all(abs(q)<10000 for q in (x,y,z)) and 0<w<100 and 0<h<100 and abs(angle)<100
               and k<11, 'Invalid woodland record')
        if k<6:
            _check(k in (0,2,3) and (x,z) not in roots, 'Unexpected tree')
            r = max(.11,min(.42,w*{0:.026,2:.019,3:.045}[k]))
            roots[x,z] = (y,h,r)
            for a,b,dx,dz in nearby.get((floor(x/10),floor(z/10)),()):
                t = max(0.,min(1.,((x-a)*dx+(z-b)*dz)/(dx*dx+dz*dz)))
                clearance = hypot(x-a-t*dx,z-b-t*dz)-hypot(r,r)
                _check(clearance>5.5, 'Trunk intrudes on road or shoulder')
    trees = len(roots)
    _check(0 < trees < nw, 'Missing trees or roadside props')
    _check(all(all(abs(q)<10000 for q in xyz) for xyz in iter_unpack('<3f4x', grass[4:])),
           'Invalid grass coordinates')
    return dict(trees=trees, props=nw-trees, grass=nr), roots


def verify(data: Path):
    """Read the generated profile's Data folder. Return counts or raise on any failed check."""
    data = Path(data)
    path = data/'Levels/sabaduri1.rcx'
    archive = Archive(path)
    mesh = StageMesh(path)
    scenery, roots = _scenery(data/'RCX-Grass', archive, mesh.driving_line)
    road, counts = _grid(mesh, roots)
    result = _race(archive, mesh, road, (data/'Pacenotes/sabaduri1.pn').read_bytes())
    result.update(scenery, collidable_trees=counts[0]//4)
    result.update(leaves=len(mesh.leaves), asphalt=counts[2], visual_faces=counts[14],
                  collision_faces=counts[0]+sum(counts[k] for k in SURFACES))
    return result


def verify_profile(root: Path):
    '''Check all playable slots and profile hashes, including both display modes.'''
    from hashlib import sha256
    import json
    manifest = json.loads((root/'Georgian Rally.json').read_text())
    _check(manifest['stage']=='sabaduri1', 'Wrong profile')
    files = manifest['generated']
    _check(not set(files).intersection(manifest['shared_archives']), 'Generated file is shared')
    for rel, digest in files.items():
        path = (root/rel).resolve()
        _check(root.resolve() in path.parents and path.is_file(), f'Missing profile file {rel}')
        _check(path.stat().st_nlink==1 and sha256(path.read_bytes()).hexdigest()==digest,
               f'Unexpected profile file {rel}')
    names = ('kenya','welsh','scottish','manx','arctic','usa')
    expected = {6*i+j: f'{name}{j+1}' for i,name in enumerate(names) for j in range(4)}
    expected[16] = 'sabaduri1'
    for launcher in ('Rally.exe','Rally4K.exe'):
        raw = (root/launcher).read_bytes()
        for index, name in expected.items():
            pos = 0xb74f8+(index-16)*60
            key, ptr = unpack_from('<II',raw,pos)
            start = ptr-0x400000
            _check(key==index and raw[start:start+len(name)+1]==name.encode()+b'\0',
                   f'{launcher} has an unexpected course in slot {index}')
            _check((root/'Data/Levels'/(name+'.rcx')).is_file(), f'Missing {name}')
    result = verify(root/'Data')
    _check(result['visual_faces']>0, 'Missing stage scenery')
    _check((root/'Data/RCX-Grass/georgia-card.bgra').stat().st_size==1024*1024*4,
           'Missing stage card')
    result.update(playable_tracks=len(expected), launchers=2)
    return result


if __name__ == '__main__':
    data = Path(sys.argv[1])
    print(verify_profile(data.parent) if (data.parent/'Georgian Rally.json').exists()
          else verify(data))
