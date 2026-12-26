"""Independent readback checks for a pair of decoded RCX 11 race maps.

The installer appends collision-only tree trunks to the standard and arcade
courses. Compare each map with its own original, even where routes are shared.
"""
from dataclasses import dataclass
from math import floor, isfinite
from struct import Struct, iter_unpack, unpack_from


_NODE = Struct('<13I6f16f4i')
_GROUP = Struct('<4IB10I')
_PLANT = Struct('<6fII')
_TRUNK = Struct('<'+'3f20x'*5)
_FACES = Struct('<12H')
_WORDS = Struct('<4I')
# Cell order interleaves three bits from each horizontal coordinate.
_Z = (0, 1, 4, 5, 16, 17, 20, 21)
_X = tuple(2*z for z in _Z)


def _require(ok, message):
    if not ok:
        raise ValueError(message)


@dataclass
class _Leaf:
    indices: memoryview
    vertices: memoryview
    strips: memoryview
    cells: memoryview
    pairs: memoryview
    spans: memoryview
    refs: memoryview


def _read(blob):
    raw = memoryview(blob)
    version, count, _ = unpack_from('<3I', raw)
    _require(version == 11 and count > 0, 'Expected a version 11 race map')
    cursor = 12

    def take(size):
        nonlocal cursor
        cursor += size
        _require(cursor <= len(raw), 'Truncated map')
        return raw[cursor-size:cursor]

    def array(stride):
        return take(unpack_from('<I', take(4))[0] * stride)

    nodes, leaves = [], {}
    nindex = nmat = 0
    for i in range(count):
        h = _NODE.unpack(take(_NODE.size))
        nodes.append(h)
        key, leaf, base, size, render, faces, first, groups, visible, _, nv, ni, ns = h[:13]
        _require(key == i and base == nindex and first == nmat and size == 3*faces,
                 f'Invalid face or material range in node {i}')
        _require(all(map(isfinite, h[13:35])), f'Non-finite node {i}')
        if leaf:
            _require(leaf == 1 and size == ni and render <= nv and visible <= groups
                     and h[-4:] == (-1,)*4, f'Invalid leaf {i}')
            indices = take(ni*2)
            vertices = take(nv*32)
            strips = take(ns*2)
            _require(unpack_from('<I', take(4))[0] == 3, f'Invalid grid depth in leaf {i}')
            leaves[i] = _Leaf(indices, vertices, strips, array(4), array(4), array(8), array(2))
            nindex += ni
            nmat += groups

    # Every child must be reachable exactly once, in the original traversal order.
    seen = {0}
    for i,h in enumerate(nodes):
        if i in leaves:
            continue
        indices = groups = 0
        for child in h[-4:]:
            if child == -1:
                continue
            _require(i < child < count and child not in seen, f'Invalid child in node {i}')
            seen.add(child)
            c = nodes[child]
            _require(c[2] == h[2]+indices and c[6] == h[6]+groups and
                     all(h[j] <= c[j] <= c[j+3] <= h[j+3] for j in (13,14,15)),
                     f'Invalid child bounds or ranges in node {i}')
            indices += c[3]
            groups += c[7]
        _require(indices == h[3] and groups == h[7], f'Incorrect totals in node {i}')
    _require(len(seen) == count, 'Unreachable node')
    materials = array(_GROUP.size)
    names = array(260)
    extrema = take(4*(nindex//3))
    _require(cursor == len(raw) and len(materials) == nmat*_GROUP.size, 'Malformed map tail')
    return nodes, leaves, materials, names, extrema


def _plants(woods):
    count, = unpack_from('<I', woods)
    _require(len(woods) == 4+count*_PLANT.size, 'Incorrect woodland length')
    roots = {}
    for x,y,z,width,height,_,_,kind in _PLANT.iter_unpack(memoryview(woods)[4:]):
        if kind >= 6:
            continue
        _require((x,z) not in roots and width > 0 and height > 0, 'Bad tree placement')
        half = max(.11, min(.42, width*(.026,.028,.019,.045,.02,.028)[kind]))
        roots[x,z] = y+.6, y-.94*height, half
    return roots


def _grid(leaf):
    refs = unpack_from(f'<{len(leaf.refs)//2}H', leaf.refs)
    _require(len(leaf.cells) == 64*4 and (not refs or max(refs) < len(leaf.spans)//8),
             'Invalid cell table')
    cells = []
    for size, offset in iter_unpack('<HH', leaf.cells):
        _require(offset+size <= len(refs), 'Invalid span range in cell')
        cells.append(refs[offset:offset+size])
    return cells


def _range(low, high, box, axis):
    # Test the interior so a float32 vertex on a shared edge may round either way.
    pad = min(.001, (high-low)*.25)
    scale = 8/(box[axis+3]-box[axis])
    start = max(0, min(7, floor((low+pad-box[axis])*scale)))
    end = max(0, min(7, floor((high-pad-box[axis])*scale)))
    return range(start,end+1)


def _coverage(before, after, spans, tree_count, node, old_box, box):
    """Match original cell traversal, then invert the new trunk references to bitsets."""
    coverage = [0]*tree_count
    old_cells, new_cells = _grid(before), _grid(after)
    if any(old_box[i] != box[i] for i in (0,2,3,5)):
        # A wider leaf changes the physical area queried for each cell.
        # Formerly reachable spans must still cover the same world positions.
        def overlaps(axis):
            step = (old_box[axis+3]-old_box[axis])/8
            return [_range(old_box[axis]+j*step, old_box[axis]+(j+1)*step, box, axis)
                    for j in range(8)]
        xs,zs = overlaps(0),overlaps(2)
        lookup = list(map(set, new_cells))
        for x in range(8):
            for z in range(8):
                required = old_cells[_X[x]+_Z[z]]
                for u in xs[x]:
                    for v in zs[z]:
                        _require(lookup[_X[u]+_Z[v]].issuperset(required),
                                 f'Original collision area shrank in leaf {node}')
    for cell,(old,new) in enumerate(zip(old_cells,new_cells)):
        _require(new[:len(old)] == old, f'Original collision references lost in leaf {node}')
        for span in new[len(old):]:
            if span >= spans:
                coverage[span-spans] |= 1 << cell
    return coverage


def _trunk(vertices, indices, words, roots, box, mask):
    x,y,z = vertices[12:]
    root = roots.pop((x,z), None)
    _require(root is not None, 'Duplicate or displaced trunk')
    bottom, top, half = root
    _require(abs(y-top) < .001 and box[1] <= y, 'Incorrect trunk height')
    xmin,xmax = min(vertices[:12:3]),max(vertices[:12:3])
    zmin,zmax = min(vertices[2:12:3]),max(vertices[2:12:3])
    _require(box[0] <= xmin < x < xmax <= box[3] and box[2] <= zmin < z < zmax <= box[5],
             'Trunk extends outside its node')
    for cell_x in _range(xmin,xmax,box,0):
        for cell_z in _range(zmin,zmax,box,2):
            _require(mask & (1 << (_X[cell_x]+_Z[cell_z])), 'Trunk missing from collision grid')
    # The four sides meet in the same tip. Following their shared edges checks
    # winding, so an inward-facing or open wall cannot pass a corner count alone.
    for side in range(4):
        a,b,c = indices[3*side:3*side+3]
        _require(0 <= a < 4 and 0 <= b < 4 and b == indices[(3*side+3)%12] and c == 4,
                 'Trunk has an open wall or invalid index')
        ax,ay,az = vertices[a*3:a*3+3]
        bx,by,bz = vertices[b*3:b*3+3]
        _require(abs(ay-bottom) < .001 and ay <= box[4] and abs(abs(ax-x)-half) < .001
                 and abs(abs(az-z)-half) < .001 and (ax-x)*(bz-z) > (bx-x)*(az-z),
                 'Incorrect trunk dimensions or winding')
        word = words[side]
        _require(word < 4096, 'Unexpected trunk surface flags')
        for vals in ((ax,bx,x),(ay,by,y),(az,bz,z)):
            lo,hi = word & 3,(word>>2)&3
            _require(lo < 3 and hi < 3 and vals[lo] == min(vals) and vals[hi] == max(vals),
                     'Invalid trunk face extrema')
            word >>= 4

def verify(original: bytes, modified: bytes, woods: bytes) -> dict:
    """Validate one original/arcade course against the corresponding planting data."""
    old_nodes, old_leaves, old_groups, names, old_ext = _read(original)
    nodes, leaves, groups, new_names, ext = _read(modified)
    _require(original[:12] == modified[:12] and names == new_names, 'Map header or textures changed')
    roots = _plants(woods)
    trees = len(roots)
    touched = cells = 0
    for i,(before,after) in enumerate(zip(old_nodes,nodes)):
        _require(before[1] == after[1] and before[19:] == after[19:] and
                 all(after[j] <= before[j] and after[j+3] >= before[j+3] for j in (13,14,15)),
                 f'Stock traversal or bounds lost in node {i}')
        if i not in leaves:
            continue
        a,b = old_leaves[i],leaves[i]
        n,rest = divmod(after[10]-before[10],5)
        _require(n >= 0 and not rest and after[5]-before[5] == n*4 and
                 after[7]-before[7] == int(n>0) and after[8:10] == before[8:10] and
                 before[4] == after[4], f'Incorrect trunk counts in leaf {i}')
        old_offset,new_offset = before[2]//3*4,after[2]//3*4
        old_size = before[5]*4
        _require(a.strips == b.strips and b.indices[:len(a.indices)] == a.indices and
                 b.vertices[:len(a.vertices)] == a.vertices and
                 old_ext[old_offset:old_offset+old_size] == ext[new_offset:new_offset+old_size],
                 f'Original geometry changed in leaf {i}')
        # Each retained material may change only its absolute triangle offset.
        for j in range(before[7]):
            old = _GROUP.unpack_from(old_groups,(before[6]+j)*_GROUP.size)
            new = _GROUP.unpack_from(groups,(after[6]+j)*_GROUP.size)
            _require(old[:5] == new[:5] and old[6:] == new[6:] and
                     old[5]-before[2] == new[5]-after[2], f'Original material changed in leaf {i}')
        _require(len(b.spans) == len(a.spans)+8*n and len(b.pairs) == len(a.pairs)+16*n
                 and b.spans[:len(a.spans)] == a.spans, f'Invalid collision spans in leaf {i}')
        shift = after[6]-before[6]
        for (t,m),(u,k) in zip(iter_unpack('<HH',a.pairs),iter_unpack('<HH',b.pairs)):
            _require(t == u and k == m+shift, 'Original collision triangles changed')
        start = len(a.spans)//8
        coverage = _coverage(a,b,start,n,i,before[13:19],after[13:19])
        if not n:
            continue
        touched += 1
        material = after[6]+before[7]
        _require(_GROUP.unpack_from(groups,material*_GROUP.size) ==
                 (0,0xffffffff,0,9220,0,after[2]+before[3],12*n,4*n,0,0,before[10],after[10],0,0,0),
                 f'Unexpected trunk material in leaf {i}')
        for j,mask in enumerate(coverage):
            zero,count,offset = unpack_from('<IHH',b.spans,(start+j)*8)
            _require(zero == 0 and count == 4 and offset == len(a.pairs)//4+4*j,
                     'Incorrect trunk span')
            for k,(face,owner) in enumerate(iter_unpack('<HH',b.pairs[offset*4:offset*4+16])):
                _require(face == before[5]+j*4+k and owner == material, 'Incorrect trunk triangle')
            vertices = _TRUNK.unpack_from(b.vertices,len(a.vertices)+j*_TRUNK.size)
            indices = _FACES.unpack_from(b.indices,len(a.indices)+j*_FACES.size)
            local = tuple(v-before[10]-5*j for v in indices)
            words = _WORDS.unpack_from(ext,new_offset+old_size+16*j)
            _trunk(vertices,local,words,roots,after[13:19],mask)
            cells += mask.bit_count()
    _require(not roots, f'{len(roots)} trees have no collision volume')
    return dict(trees=trees, trunk_faces=4*trees, original_faces=old_nodes[0][5],
                leaves=len(leaves), touched=touched, cell_references=cells)
