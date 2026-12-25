"""Bake deterministic grass roots from the RCX stage surfaces and racing line.

Run after archive_jobs.py extract and texinfo/materials.py. Each file starts with
a little-endian uint32 count, then packed XYZ floats and an opaque ARGB colour.
The same course and its arcade variant use the same metre-scale coordinates.
"""
import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from hashlib import sha256
from math import ceil, floor, hypot, sin
from pathlib import Path
from random import Random
from struct import Struct, unpack_from, pack

from texinfo.stage_mesh import StageMesh, grass_triangles

BASE = Path(__file__).resolve().parent
DEST = BASE / 'veg_scratch/RCX-Grass'
TRACKS = [f'{name}{track}' for name in ('arctic','kenya','manx','scottish','usa','welsh')
          for track in range(1,5)]
POINT = Struct('<fffI')
LIMIT = 400000


@lru_cache(maxsize=1)
def turf():
    # Subset of the material review. Avoid rock walls, mixed roadside gravel,
    # painted crops and wheel tracks even when their dominant colour is green.
    ids = """65-70 145 148 194-220 222-226 234-235 238-246 265-268 271
             281-282 305 309 313 344-352 359-361 380-381 386 388-389 394-395
             501-502 577-578 584-591 618-627 660-667 695-705 734-743 767-770
             858 925-929 960-961 970 972-973 975 1007 1011-1012 1016
             1073-1075 1092 1120-1121 1126 1397-1398 1404 1410 1422
             1472-1474 1526 1533-1543 1668-1670"""
    names = [row.split('\t')[1] for row in (BASE/'texinfo/review.tsv').read_text(encoding='utf8').splitlines()]
    if sha256(''.join(names).encode()).hexdigest() != '1c35bd972b54cbb6474ba91bc271e4a48a8ca896bdecfde5240beb3fe8cc373f':
        raise ValueError('Unrecognized source texture set')
    return {names[i] for s in ids.split() for r in [s.split('-')] for i in range(int(r[0]),int(r[-1])+1)}


@lru_cache(maxsize=128)
def colour_map(key):
    # Sample the original filtered BC1 mip nearest to a clump's footprint.
    raw = (BASE/'texture_work/input'/key).read_bytes()
    w,h,fmt,levels = unpack_from('<4I',raw,8)
    if fmt != 0x31545844:
        raise ValueError(f'Unexpected turf format in {key}')
    off = 24
    while levels>1 and max(w,h)>32 and min(w,h)>4:
        off += w*h//2
        w //= 2
        h //= 2
        levels -= 1
    pixels = [None]*(w*h)
    for y in range(0,h,4):
        for x in range(0,w,4):
            a,b,bits = unpack_from('<HHI',raw,off)
            off += 8
            p,q = [(round((c>>11)*255/31),round((c>>5&63)*255/63),round((c&31)*255/31)) for c in (a,b)]
            if a>b:
                palette = p,q,tuple((2*i+j)//3 for i,j in zip(p,q)),tuple((i+2*j)//3 for i,j in zip(p,q))
            else:
                palette = p,q,tuple((i+j)//2 for i,j in zip(p,q)),None
            for n in range(16):
                pixels[(y+n//4)*w+x+n%4] = palette[bits&3]
                bits >>= 2
    return w,h,pixels


def corridor(line):
    # Near the route, concentrate grass where the player can actually see it.
    # A two-metre grid is enough for the soft density falloff behind the verge.
    near = {}
    kernel = [(i,j,hypot(i,j)*2) for i in range(-13,14) for j in range(-13,14) if i*i+j*j<=169]
    samples = set()
    for (x,z),(u,v) in zip(line,line[1:]):
        count = max(1,ceil(hypot(u-x,v-z)/2))
        for i in range(count):
            samples.add((floor((x+(u-x)*i/count)/2),floor((z+(v-z)*i/count)/2)))
    for x,z in samples:
        for i,j,d in kernel:
            cell = x+i,z+j
            if d < near.get(cell,100):
                near[cell]=d
    return {key:min(1,(27-d)*.066) for key,d in near.items()}


def no_grass(mesh, margin=.14):
    # A few shoulders overlap the turf. Leave room for the lateral spread
    # of a clump along all road and water faces, including elevated bridges.
    cells = defaultdict(list)
    for _,_,_,surface,vertices,ids in mesh.groups():
        if surface not in (2,3,5,6,17):
            continue
        for i in range(2,len(ids)):
            a,b,c = vertices[ids[i-2]],vertices[ids[i-1]],vertices[ids[i]]
            if i&1:
                a,b=b,a
            ax,ay,az=a[:3]
            bx,by,bz=b[:3]
            cx,cy,cz=c[:3]
            area=(bx-ax)*(cz-az)-(cx-ax)*(bz-az)
            if area<=.0001:
                continue
            ds=margin*hypot(cx-ax,cz-az)
            dt=margin*hypot(bx-ax,bz-az)
            dr=margin*hypot(cx-bx,cz-bz)
            face=(ax,ay,az,bx-ax,by-ay,bz-az,cx-ax,cy-ay,cz-az,area,ds,dt,dr)
            for u in range(floor((min(ax,bx,cx)-margin)/3),floor((max(ax,bx,cx)+margin)/3)+1):
                for v in range(floor((min(az,bz,cz)-margin)/3),floor((max(az,bz,cz)+margin)/3)+1):
                    cells[u,v].append(face)

    def blocked(x,y,z):
        for ax,ay,az,bx,by,bz,cx,cy,cz,area,ds,dt,dr in cells.get((floor(x/3),floor(z/3)),()):
            s=(x-ax)*cz-(z-az)*cx
            t=bx*(z-az)-bz*(x-ax)
            if s>=-ds and t>=-dt and s+t<=area+dr and abs(y-ay-(s*by+t*cy)/area)<.4:
                return True
        return False
    return blocked


def grow(mesh,number):
    field = corridor(mesh.driving_line)
    blocked = no_grass(mesh)
    random = Random(0x573f23+number)
    rand = random.random
    points = []
    seen = 0
    dry = 5<=number<=8 or 17<=number<=20
    for key,a,b,c in grass_triangles(mesh):
        if key not in turf():
            continue
        ax,ay,az,pa,ua,va = a
        bx,by,bz,pb,ub,vb = b
        cx,cy,cz,pc,uc,vc = c
        bx-=ax; by-=ay; bz-=az
        cx-=ax; cy-=ay; cz-=az
        area = bx*cz-cx*bz
        if hypot(by*cz-cy*bz,bx*cy-cx*by) > .88*area:
            continue
        if min(pa,pb,pc)>>24 > 62:
            continue
        density = max(field.get((floor(x*.5),floor(z*.5)),0) for x,z in
                      ((ax,az),(b[0],b[2]),(c[0],c[2]),(ax+(bx+cx)/3,az+(bz+cz)/3)))
        if density<=0:
            continue
        w,h,pixels = colour_map(key)
        ar,ag,ab = pa>>16&255,pa>>8&255,pa&255
        br,bg,bb = pb>>16&255,pb>>8&255,pb&255
        cr,cg,cb = pc>>16&255,pc>>8&255,pc&255
        for i in range(int(min(area,1800)*density*(1.15 if dry else 1.8)+rand())):
            s,t=rand(),rand()
            if s+t>1:
                s,t=1-s,1-t
            r=1-s-t
            if (pa>>24)*r+(pb>>24)*s+(pc>>24)*t > 62:
                continue
            x=ax+bx*s+cx*t
            z=az+bz*s+cz*t
            weight=field.get((floor(x*.5),floor(z*.5)),0)
            if weight<=0:
                continue
            # Drifts and small gaps run continuously across triangle seams.
            cover=.58+.24*sin(.87*x+.59*z)+.27*sin(1.71*z-.97*x)+.16*sin(2.6*x+2.67*z)
            if rand()*density>weight*cover:
                continue
            y=ay+by*s+cy*t
            if blocked(x,y,z):
                continue
            u=floor((ua*r+ub*s+uc*t)*w)%w
            v=floor((va*r+vb*s+vc*t)*h)%h
            rgb=pixels[v*w+u]
            if rgb is None:
                continue
            red,green,blue=rgb
            if (max(red,green)-blue < 14) or (not dry and green<red*.67):
                continue
            red=round(red*(ar*r+br*s+cr*t)/255)
            green=round(green*(ag*r+bg*s+cg*t)/255)
            blue=round(blue*(ab*r+bb*s+cb*t)/255)
            rec=POINT.pack(x,y,z,0xff000000|(red<<16)|(green<<8)|blue)
            seen+=1
            if seen<=LIMIT:
                points.append(rec)
            else:
                j=random.randrange(seen)
                if j<LIMIT:
                    points[j]=rec
    return points


def build(number, levels=BASE/'RallyHD/Data/Levels', destination=DEST):
    name = TRACKS[number-1]
    points = [] if name.startswith('arctic') else grow(StageMesh(levels/f'{name}.rcx'),number)
    path = destination/f'{number:02d}.bin'
    path.write_bytes(pack('<I',len(points))+b''.join(points))
    if path.stat().st_size != len(points)*POINT.size+4:
        raise IOError(path)
    print(f'{number:02d} {name:10s} {len(points):7d} roots',flush=True)
    return len(points)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage',type=int,nargs='*')
    stages = parser.parse_args().stage or range(1,25)
    if not all(1<=n<=24 for n in stages):
        parser.error('Stage numbers must be 1 through 24')
    DEST.mkdir(parents=True,exist_ok=True)
    with ProcessPoolExecutor(max_workers=5) as pool:
        print(f'{sum(pool.map(build,stages)):,} total roots')
