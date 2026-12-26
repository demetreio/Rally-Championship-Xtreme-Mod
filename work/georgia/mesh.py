"""Write a version 11 RCX terrain, render strips and physical collision cells."""
from collections import defaultdict
from math import sin, cos, dist, floor
from struct import pack, iter_unpack
from .road import area, normal, landscape
from . import lake

BUILDING_TILE='tex00953.tex'
BUILDING=7
PAVEMENT=8

# Material slots refer to the template's texture name table.
MATERIALS = ((77,8198,2), (34,8198,3), (37,8198,7), (105,262,14),
             (104,262,14),(118,262,14),(133,262,14),(100,262,14),(100,8198,3),
             (0xffffffff,9220,0))
# Scottish 2 uses an untextured, non-rendered group after its visible groups.
TRUNK = len(MATERIALS)-1


def _trunk(x,y,z,width,height,kind):
    """Four outward triangles like the stock tree proxies. Y increases down."""
    # The opaque stem widths near ground level differ by canopy texture.
    half=max(.11,min(.42,width*{0:.026,2:.019,3:.045}[kind]))
    base=[(x+u*half,y+.60,z+v*half,0,0.,0.) for u,v in
          ((-1,-1),(1,-1),(1,1),(-1,1))]
    tip=(x,y-.94*height,z,0,0.,0.)
    return [(TRUNK,base[i-1],base[i],tip) for i in range(4)]


def diffuse(x,z,shade=1.):
    # Warm shafts of light at irregular intervals, cooler in the understory.
    light = .81 + .065*sin(x*.21+z*.37) + .05*cos(z*.11-x*.067)+.061*sin(x*.62-z*.096)
    n = min(247,int(light*shade*255))
    return (n+4)<<16 | n<<8 | (n-6)


def terrain(points,course="sabaduri",sites=None):
    left,right,land=landscape(points,course,sites)
    faces=[]
    shoulder=[]
    def face(k,a,b,c):
        if area(a,b,c)<0:
            b,c=c,b
        if area(a,b,c)<.00001:
            raise ValueError('Degenerate terrain face')
        faces.append((k,a,b,c))
        if k==1:
            shoulder.append((a[:3],b[:3],c[:3]))
    for tri in land:
        if course=='turtle' and all(y==lake.WATER for _,y,_ in tri):
            # Water follows the same triangulation as the bank, even in the inlets.
            faces.append(lake.surface(tri))
        paved=sites.paving(tri) if sites else None
        if paved:
            face(PAVEMENT,*paved)
        else:
            face(2,*[(x,y,z,diffuse(x,z,.92),x/10,z/10) for x,y,z in tri])
    length=0.
    for i,(x,y,z) in enumerate(points):
        if i:
            length+=dist(points[i-1],points[i])
        dx,dz=normal(points,i)
        def point(offset,u):
            px,pz=x+offset*dx,z+offset*dz
            return (px,y,pz,diffuse(px,pz,1.08),u,length/20)
        road=[point(t,u) for t,u in ((4.6,0),(3.2,0),(0,.5),(-3.2,1),(-4.6,1))]
        row=[road[1:4]]
        for j,outer in ((1,left[i]),(3,right[i])):
            edge=road[j]
            row.append([(edge[0],edge[1],edge[2],edge[3],0.,length/6),
                        (*outer,diffuse(outer[0],outer[2]),1.,length/6)])
        if i:
            for n,(a,b) in enumerate(zip(last,row)):
                for j in range(len(a)-1):
                    face(int(n!=0),a[j],a[j+1],b[j])
                    face(int(n!=0),b[j],a[j+1],b[j+1])
        last=row
    # The outer terrain carries no individual instances beyond the treeline.
    land=[tri for tri in land if max(dist(tri[i],tri[i-1]) for i in range(3))<35]
    return faces,land+shoulder


def forest(woods,atlas):
    """Put half the canopy into the game's own static tree batches.
    The mod draws the other half, undergrowth and stones as scenery instances.
    Native trees continue past the instance cull distance.
    """
    if atlas[:4]!=b'WDX1' or len(atlas)!=13631476:
        raise ValueError('Expected the original mod woodland sheet')
    names={0:(3,'tree_a.tex'),2:(4,'tree_c.tex'),3:(5,'tree_d.tex')}
    tiles={}
    size=sum(4*(2**j)**2 for j in range(10))
    for k,(_,name) in names.items():
        tiles[name]=pack('<6I',0x0da7adde,1,512,512,21,10)+atlas[4+k*size:4+(k+1)*size]
    faces=[]
    for i,(x,y,z,width,height,angle,tint,k) in enumerate(iter_unpack('<6fII',woods[4:])):
        if k>=6:
            continue
        # Both native trees and renderer instances need physical trunks.
        # Shrubs, stones and canopy cards themselves never block a vehicle.
        faces.extend(_trunk(x,y,z,width,height,k))
        if i%2:
            continue
        top=tint&0xffffff
        foot=((top>>1)&0x7f7f7f)+((top>>2)&0x3f3f3f)
        y+=.043*height
        for direction in (angle,angle+1.570796327):
            u,v=.5*width*cos(direction),.5*width*sin(direction)
            a=(x-u,y,z-v,foot,0.,1.)
            b=(x-u,y-height,z-v,top,0.,0.)
            c=(x+u,y,z+v,foot,1.,1.)
            d=(x+u,y-height,z+v,top,1.,0.)
            faces.extend(((names[k][0],a,b,c),(names[k][0],c,b,d)))
    return faces,tiles


def octant(x,z):
    # Native 8x8 cells use Morton order, with Z in the low bits.
    return (z&1) | ((x&1)<<1) | ((z&2)<<1) | ((x&2)<<2) | ((z&4)<<2) | ((x&4)<<3)


def bounds(faces):
    coords=list(zip(*(pt[:3] for _,*abc in faces for pt in abc)))
    return tuple(min(axis) for axis in coords)+tuple(max(axis) for axis in coords)


def _leaf(faces,box,first_group,first_index,materials,extrema):
    buckets=defaultdict(list)
    for k,*tri in faces:
        buckets[k].append(tri)
    vertices=bytearray()
    indices=bytearray()
    strips=bytearray()
    # Array 1 maps cells to spans of array 4, whose entries reference
    # groups in array 3. Each group here contains one local triangle.
    cells=[[] for _ in range(64)]
    physical=bytearray()
    spans=bytearray()
    render=None
    for k in sorted(buckets):
        texture,flags,surface=MATERIALS[k]
        mat=first_group+sorted(buckets).index(k)
        first=len(vertices)//32
        if k==TRUNK:
            render=first
        start=len(indices)//2
        strip=len(strips)//2
        cache={}
        for tri in buckets[k]:
            ids=[]
            for v in tri:
                if v not in cache:
                    cache[v]=len(vertices)//32
                    vertices.extend(pack('<3fI4f',*v,0.,0.))
                ids.append(cache[v])
            t=len(indices)//6
            indices.extend(pack('<3H',*ids))
            if k!=TRUNK and len(strips)//2>strip:
                tail=int.from_bytes(strips[-2:],'little')
                # Two degenerate edges join consecutive triangle strips.
                if (len(strips)//2-strip)%2:
                    strips.extend(pack('<H',tail))
                strips.extend(pack('<HH',tail,ids[0]))
            if k!=TRUNK:
                strips.extend(pack('<3H',*ids))
            # Hidden collision faces have no high render bit in stock maps.
            word=0x80000000 if flags&8192 and k!=TRUNK else 0
            axis_ranges=[]
            for axis in range(3):
                order=sorted(range(3),key=lambda j:tri[j][axis])
                word|=(order[0]|(order[2]<<2))<<(4*axis)
                if axis!=1 and flags&8192:
                    def cell(j):
                        f=(tri[j][axis]-box[axis])/(box[axis+3]-box[axis])
                        return max(0,min(7,floor(f*8)))
                    axis_ranges.append(range(cell(order[0]),cell(order[-1])+1))
            extrema.extend(pack('<I',word))
            if flags&8192:
                group=len(physical)//4
                physical.extend(pack('<HH',t,mat))
                spans.extend(pack('<IHH',0,1,group))
                for x in axis_ranges[0]:
                    for z in axis_ranges[1]:
                        cells[octant(x,z)].append(group)
        count=len(indices)//2-start
        length=len(strips)//2-strip
        strip_info=(0,0,0) if k==TRUNK else (strip,length,length-2)
        materials.extend(pack('<4IB10I',0,texture,0,flags,surface,first_index+start,count,
                              count//3,0,0,first,len(vertices)//32,*strip_info))
    table=bytearray()
    refs=bytearray()
    for cell in cells:
        table.extend(pack('<HH',len(cell),len(refs)//2))
        if cell:
            refs.extend(pack(f'<{len(cell)}H',*cell))
    nv,ni,ns=len(vertices)//32,len(indices)//2,len(strips)//2
    if max(nv,ni,ns,len(refs)//2)>65535:
        raise ValueError('Leaf exceeds 16-bit indices')
    payload=b''.join((indices,vertices,strips,pack('<II',3,64),table,
                      pack('<I',len(physical)//4),physical,pack('<I',len(spans)//8),spans,
                      pack('<I',len(refs)//2),refs))
    if render is None:
        render=nv
    return nv,ni,ns,render,payload


def _split(faces,box):
    midx,midz=(box[0]+box[3])*.5,(box[2]+box[5])*.5
    bins=[[] for _ in range(4)]
    for face in faces:
        _,a,b,c=face
        if face[0]==TRUNK:
            # Use the shared tip to keep all four sides in the same leaf.
            q=int(c[0]<midx)+2*int(c[2]<midz)
        else:
            q=int(a[0]+b[0]+c[0]<3*midx)+2*int(a[2]+b[2]+c[2]<3*midz)
        bins[q].append(face)
    return bins


def encode(faces,names):
    """Emit the spatial tree depth-first. Every leaf contains its full face bounds."""
    for k,expected in [(77,'tex03420.tex'),(34,'tex03713.tex'),(37,'tex03701.tex')]:
        if names[k].lower()!=expected:
            raise ValueError('Unexpected donor map texture table')
    if any(f[0]==BUILDING for f in faces) and names[MATERIALS[BUILDING][0]].lower()!=BUILDING_TILE:
        raise ValueError('Missing building material slot')
    nodes=[]
    materials=bytearray()
    extrema=bytearray()
    def node(batch,depth):
        index=len(nodes)
        nodes.append(None)
        box=bounds(batch)
        first=len(materials)//57
        start=len(extrema)*3//4
        children=[-1]*4
        # Hidden faces have no draw cost. Avoid extra draw calls and leaves
        # consisting solely of hidden vertices (no strip to submit).
        leaf=len(batch)<=2600 and sum(f[0]!=TRUNK for f in batch)<=1300
        if not leaf:
            parts=_split(batch,box)
            leaf=any(part and all(f[0]==TRUNK for f in part) for part in parts)
        nv=ni=ns=render=0
        body=b''
        matrix=[0.]*16
        if leaf:
            nv,ni,ns,render,body=_leaf(batch,box,first,start,materials,extrema)
            scale=1/max(box[3]-box[0],box[5]-box[2],1.)
            matrix[0],matrix[9],matrix[6]=scale,-scale,1/max(box[4]-box[1],.001)
            matrix[12],matrix[13]=.5-scale*(box[3]+box[0])*.5,-.5+scale*(box[5]+box[2])*.5
            matrix[14],matrix[15]=-box[1]*matrix[6],1.
        else:
            if depth>9:
                raise ValueError('Unbalanced spatial tree')
            if index==0:
                matrix[0]=matrix[5]=matrix[10]=matrix[15]=1.
            for j,part in enumerate(parts):
                if part:
                    children[j]=node(part,depth+1)
        groups=len(materials)//57-first
        nodes[index]=pack('<13I6f16f4i',index,int(leaf),start,len(batch)*3,render,len(batch),
                          first,groups,groups-int(render<nv) if leaf else 0,0,nv,ni,ns,*box,*matrix,*children)+body
        return index
    node(faces,0)
    return b''.join([pack('<III',11,len(nodes),1),*nodes,pack('<I',len(materials)//57),
                     materials,pack('<I',len(names)),*(pack('<260s',n.encode('cp1252')) for n in names),
                     extrema])
