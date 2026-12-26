"""Add collision-only trunks to an original RCX 11 map at installer build time.

The render vertices, triangle strips, visible material IDs, existing collision
spans and texture table stay intact. There is one extra hidden group per leaf
with trees. The map contains no additional draw calls.
"""
from collections import defaultdict
from math import floor
from struct import Struct, pack, pack_into, unpack_from

NODE = Struct('<13I6f16f4i')
MATERIAL = Struct('<4IB10I')
PLANT = Struct('<6fII')
VERTEX = Struct('<3f20x')
TRIANGLES = Struct('<12H')
BOX = Struct('<6f')
PAIR = Struct('<HH')
SPAN = Struct('<IHH')
HALF_WIDTH = (.026, .028, .019, .045, .020, .028)


def _require(ok, message):
    if not ok:
        raise ValueError(message)


def _cell(x, z):
    # Morton order, Z first, as in the original depth-three collision grid.
    return (z&1) | ((x&1)<<1) | ((z&2)<<1) | ((x&2)<<2) | ((z&4)<<2) | ((x&4)<<3)


def _axis(v, low, high):
    return min(7, max(0, floor(8*(v-low)/(high-low))))


def _expand(box, extra):
    for i in range(3):
        box[i] = min(box[i], extra[i])
        box[i+3] = max(box[i+3], extra[i+3])


def _placement(woods):
    count, = unpack_from('<I', woods)
    _require(0<count<=150000 and len(woods)==4+count*PLANT.size, 'Invalid woodland table')
    trees = {}
    for x,y,z,w,h,angle,colour,k in PLANT.iter_unpack(memoryview(woods)[4:]):
        _require(abs(x)<10000 and abs(y)<10000 and abs(z)<10000 and
                 0<w<100 and 0<h<100 and k<11 and abs(angle)<100, 'Invalid plant')
        if k>=6:
            continue
        _require((x,z) not in trees, 'Repeated tree position')
        r = max(.11, min(.42, w*HALF_WIDTH[k]))
        # Round before assigning grid cells so that the generated floats
        # and the extrema checked by the engine agree at cell boundaries.
        trees[x,z] = BOX.unpack(BOX.pack(x-r, y-.94*h, z-r, x+r, y+.60, z+r))
    return trees


class _Node:
    def __init__(self, source, pos, number, base, first):
        h = self.header = list(NODE.unpack_from(source, pos))
        index,leaf,start,n,render,nf,mat,ng,visible,_,nv,ni,ns = h[:13]
        _require(index==number and leaf<=1 and start==base and n==3*nf and
                 mat==first and visible<=ng and render<=nv, 'Unexpected node header')
        self.box = h[13:19]
        self.children = [i for i in h[-4:] if i!=-1]
        self.trees = []
        self.end = pos+NODE.size
        if not leaf:
            _require(self.children and not (nv or ni or ns), 'Invalid branch node')
            return
        _require(not self.children and ni==n and nv<=65535 and nf<=65535, 'Invalid leaf')
        def read(size):
            start = self.end
            self.end += size
            _require(self.end<=len(source), 'Truncated map')
            return source[start:self.end]
        def array(stride):
            count, = unpack_from('<I',read(4))
            _require(count<=65535, 'Too many collision records')
            return read(count*stride)
        self.indices = read(2*ni)
        self.vertices = read(32*nv)
        self.strips = read(2*ns)
        _require(unpack_from('<II',read(8))==(3,64), 'Unsupported collision grid')
        self.cells = list(PAIR.iter_unpack(read(64*4)))
        self.pairs = array(4)
        self.spans = array(8)
        self.refs = array(2)

    def buckets(self):
        old = self.header[13:19]
        cells = []
        for n,start in self.cells:
            _require(2*(start+n)<=len(self.refs), 'Invalid cell range')
            cells.append(list(unpack_from(f'<{n}H',self.refs,2*start)))
        if not self.trees:
            return cells
        # A trunk near a tile edge can enlarge its bounds by a fraction of
        # a metre. Keep every original reference, and also cover every new
        # cell that overlaps the old occupied cell in world coordinates.
        ranges = []
        for i in (0,2):
            lo,hi = self.box[i],self.box[i+3]
            a,b = old[i],old[i+3]
            _require(a<b, 'Flat horizontal tile extent')
            if a==lo and b==hi:
                ranges.append([range(j,j+1) for j in range(8)])
                continue
            step = (b-a)/8
            ranges.append([range(_axis(a+j*step,lo,hi),_axis(a+(j+1)*step,lo,hi)+1)
                           for j in range(8)])
        moved = [row.copy() for row in cells]
        for x,xs in enumerate(ranges[0]):
            for z,zs in enumerate(ranges[1]):
                old_id = _cell(x,z)
                for u in xs:
                    for v in zs:
                        new_id = _cell(u,v)
                        if old_id!=new_id:
                            moved[new_id].extend(cells[old_id])
        return [list(dict.fromkeys(row)) for row in moved]


def _assign(nodes, trees):
    by_area = defaultdict(list)
    for leaf in nodes:
        if leaf.children:
            continue
        x0,y0,z0,x1,y1,z1 = leaf.box
        # Reject reapplying a trunk pass to a map, including the case
        # where only a subset of the supplied trees is already present.
        for x,y,z in VERTEX.iter_unpack(leaf.vertices[32*leaf.header[4]:]):
            if (x,z) in trees and y==trees[x,z][1]:
                raise ValueError('Tree collisions already present')
        for x in range(floor(x0/64),floor(x1/64)+1):
            for z in range(floor(z0/64),floor(z1/64)+1):
                by_area[x,z].append(leaf)
    for (x,z),box in trees.items():
        best,score = None, float('inf')
        for leaf in by_area[floor(x/64),floor(z/64)]:
            a,b,c,u,v,w = leaf.header[13:19]
            if not (a<=x<=u and c<=z<=w):
                continue
            growth = max(0,a-box[0],box[3]-u,c-box[2],box[5]-w)
            cost = growth + max(0,b-box[1],box[4]-v)
            if cost<score:
                best,score = leaf,cost
        _require(best is not None, 'Tree lies outside the map')
        best.trees.append((x,z,box))
        _expand(best.box,box)
    for node in reversed(nodes):
        for i in node.children:
            _require(node.header[0]<i<len(nodes), 'Invalid child')
            _expand(node.box,nodes[i].box)


# A hidden four-sided trunk has no render strip. Like the stock Scottish
# tree proxies, order the base clockwise with Y pointing down and use the
# same tip for all four faces. The high bit of the extrema word is clear.
_ORDER = (3,0,4, 0,1,4, 1,2,4, 2,3,4)
def _trunk_extrema():
    v = [(-1,1,-1),(1,1,-1),(1,1,1),(-1,1,1),(0,-1,0)]
    words = []
    for side in range(4):
        ids = _ORDER[side*3:side*3+3]
        word = 0
        for axis in range(3):
            a,_,b = sorted(range(3),key=lambda j:v[ids[j]][axis])
            word |= (a|(b<<2)) << (axis*4)
        words.append(word)
    return pack('<4I',*words)


_EXTREMA = _trunk_extrema()


def _leaf(node, materials, extrema, output, first, base):
    h = node.header
    shift = first-h[6]
    mat = first+h[7]
    n = len(node.trees)
    nv,ni,ns = h[10:13]
    pair_count,span_count = len(node.pairs)//4,len(node.spans)//8
    _require(max(nv+5*n,ni//3+4*n,pair_count+4*n,span_count+n,mat)<=65535,
             'Tree collision data exceeds 16-bit indices')
    pairs = bytearray(node.pairs)
    for i,(t,j) in enumerate(PAIR.iter_unpack(node.pairs)):
        _require(t<ni//3 and h[6]<=j<h[6]+h[7], 'Invalid original collision pair')
        if shift:
            pack_into('<H',pairs,4*i+2,j+shift)
    ids,verts,spans = bytearray(),bytearray(),bytearray(node.spans)
    cells = node.buckets()
    x0,_,z0,x1,_,z1 = node.box
    for i,(x,z,box) in enumerate(node.trees):
        vertex = nv+i*5
        a,tip,b,u,ground,v = box
        for xyz in ((a,ground,b),(u,ground,b),(u,ground,v),(a,ground,v),(x,tip,z)):
            verts.extend(VERTEX.pack(*xyz))
        ids.extend(TRIANGLES.pack(*(vertex+k for k in _ORDER)))
        spans.extend(SPAN.pack(0,4,pair_count+4*i))
        for t in range(4):
            pairs.extend(PAIR.pack(ni//3+4*i+t,mat))
        for gx in range(_axis(a,x0,x1),_axis(u,x0,x1)+1):
            for gz in range(_axis(b,z0,z1),_axis(v,z0,z1)+1):
                cells[_cell(gx,gz)].append(span_count+i)
    if n:
        materials.extend(MATERIAL.pack(0,0xffffffff,0,9220,0,base+ni,12*n,4*n,
                                       0,0,nv,nv+5*n,0,0,0))
        extrema.extend(_EXTREMA*n)
    output.extend(node.indices)
    output.extend(ids)
    output.extend(node.vertices)
    output.extend(verts)
    output.extend(node.strips)
    output.extend(pack('<II',3,64))
    refs = bytearray()
    for bucket in cells:
        _require(len(bucket)+len(refs)//2<=65535, 'Overflow in collision references')
        output.extend(PAIR.pack(len(bucket),len(refs)//2))
        refs.extend(pack(f'<{len(bucket)}H',*bucket))
    for block,stride in ((pairs,4),(spans,8),(refs,2)):
        output.extend(pack('<I',len(block)//stride))
        output.extend(block)


def add_trunks(data:bytes, woods:bytes) -> bytes:
    """Insert collision volumes for all kinds 0..5 in a matched v11 stock map."""
    version,count,_ = unpack_from('<III',data)
    _require(version==11 and 0<count<len(data)//NODE.size, 'Invalid stock map')
    source = memoryview(data)
    trees = _placement(woods)
    nodes = []
    pos,base,first = 12,0,0
    for i in range(count):
        node = _Node(source,pos,i,base,first)
        nodes.append(node)
        pos = node.end
        if not node.children:
            base += node.header[11]
            first += node.header[7]
    _require(unpack_from('<I',data,pos)[0]==first, 'Unexpected material count')
    m0 = pos+4
    names = m0+first*MATERIAL.size
    ex = names+4+260*unpack_from('<I',data,names)[0]
    _require(ex+4*(base//3)==len(data), 'Unexpected extrema table')
    _assign(nodes,trees)
    materials,extrema = bytearray(),bytearray()
    output = bytearray(source[:12])

    def emit(node):
        h = node.header
        head = len(output)
        output.extend(bytes(NODE.size))
        first = len(materials)//MATERIAL.size
        base = len(extrema)//4*3
        if node.children:
            for i in node.children:
                emit(nodes[i])
        else:
            for i in range(h[6],h[6]+h[7]):
                m = list(MATERIAL.unpack_from(source,m0+i*MATERIAL.size))
                _require(h[2]<=m[5] and m[5]+m[6]<=h[2]+h[3], 'Wrong material face range')
                m[5] += base-h[2]
                materials.extend(MATERIAL.pack(*m))
            offset = ex+4*(h[2]//3)
            extrema.extend(source[offset:offset+4*h[5]])
            _leaf(node,materials,extrema,output,first,base)
            h[10] += 5*len(node.trees)
            h[11] += 12*len(node.trees)
        h[2] = base
        h[5] = len(extrema)//4-base//3
        h[3] = 3*h[5]
        h[6] = first
        h[7] = len(materials)//MATERIAL.size-first
        h[13:19] = node.box
        NODE.pack_into(output,head,*h)

    emit(nodes[0])
    _require(len(extrema)==4*(base//3+4*len(trees)), 'Incomplete collision tree')
    output.extend(pack('<I',len(materials)//MATERIAL.size))
    output.extend(materials)
    output.extend(source[names:ex])
    output.extend(extrema)
    return bytes(output)
