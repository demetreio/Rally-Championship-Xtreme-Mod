"""Bake trees and roadside scenery from the stock terrain.

Each NN.woods contains a little-endian uint32 count then <6fII for each item:
world position (Y down), width, height, yaw, opaque lighting colour and kind.
For log piles, width means length and height means diameter.
"""
import argparse
from bisect import bisect
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
import json
from math import atan2, cos, floor, hypot, isfinite, pi, sin
from random import Random
from struct import Struct, pack, unpack_from

from grass_points import BASE, TRACKS
from shoreline import Shore, water_surface
import farmland
from texinfo.stage_mesh import StageMesh
from texinfo.rcx import Archive

SOURCE = BASE / "distance_scratch/Levels"
DEST = BASE / "leaves_scratch/RCX-Grass"
AUDIT = BASE / "leaves_scratch/geometry"
RECORD = Struct("<6fII")
# Estimate separate trees by connected foliage meshes. For multi-part trees
# (e.g. Kenyan acacias), count the trunk rather than each leaf cluster.
TREES = (1081,762,987,1712, 352,574,384,218, 1117,3099,157,1568,
         1315,1760,227,1487, 402,1475,419,974, 1330,783,682,1697)
SHRUBS = (0,0,0,0, 1745,1952,1637,864, 182,5,460,0,
          0,78,401,127, 0,0,246,0, 432,13,1443,33)
SIZE = 10
WATER = ("water", "river", "lake", "sea ", "ocean", "foam", "pond", "pools")
ROAD = ("road", "tarmac", "asphalt", "track", "bridge", "car floor")
GREEN = {"dirt", "grass", "snow", "sand"}


@lru_cache(maxsize=1)
def labels():
    assets = json.loads((BASE/"texture_work/entries.json").read_text())
    classes = json.loads((BASE/"texinfo/materials_plus.json").read_text())
    classes.update(json.loads((BASE/"texinfo/vegetation.json").read_text()))
    return {path.lower().split("/")[-1]: {n.lower(): classes.get(k) for _,n,k,*_ in rows}
            for path,rows in assets.items() if path.startswith("Levels/")}


def insert(grid, item, x0, z0, x1, z1, padding=0):
    for i in range(floor((x0-padding)/SIZE), floor((x1+padding)/SIZE)+1):
        for j in range(floor((z0-padding)/SIZE), floor((z1+padding)/SIZE)+1):
            grid[i,j].append(item)


def segment(a, b):
    x,z = a
    u,v = b[0]-x, b[1]-z
    return x,z,u,v,1/max(1e-20, u*u+v*v)


def distance(x, z, line):
    a,b,u,v,inv = line
    x -= a
    z -= b
    t = min(1.,max(0.,(x*u+z*v)*inv))
    return hypot(x-t*u, z-t*v)


class Land:
    def __init__(self, path, number, names=None):
        self.ground = defaultdict(list)
        self.hazards = defaultdict(list)
        self.lines = defaultdict(list)
        self.points = defaultdict(list)
        self.occupied = defaultdict(list)
        self.water_meshes = 0
        self.shore = Shore()
        self.farm = farmland.Fields()
        self.length = 0.
        self.pieces = []
        self.stations = []
        mesh = StageMesh(path)
        for a,b in zip(mesh.driving_line,mesh.driving_line[1:]):
            line = segment(a,b)
            x,z,u,v,_ = line
            length = hypot(u,v)
            if length < .001:
                continue
            self.pieces.append((x,z,u/length,v/length,self.length))
            self.length += length
            self.stations.append(self.length)
            insert(self.lines, line, min(x,b[0]), min(z,b[1]),
                   max(x,b[0]), max(z,b[1]), 20)
        self.props(Archive(path))
        if names is None:
            names = labels()[path.name.lower()]
        for t,r,flags,s,verts,ids in mesh.groups():
            layer = names.get(t)
            self.farm.observe(t,s,verts,layer)
            if layer in ("tree", "trunk", "shrub", "tuft"):
                # Keep clear of the vertical spine of original foliage fans.
                for x,y,z,_,u,v,*_ in verts:
                    if v > .6 and abs(u % 1 - .5) < .02:
                        self.points[floor(x/SIZE),floor(z/SIZE)].append((x,z,1.1))
                continue
            if layer == "forest":
                continue
            if s == 6 or any(k in t for k in WATER) or t.endswith(".tan"):
                category = "water"
            elif s in (2,3,4,5,10,17) or layer == "asphalt" or any(k in t for k in ROAD):
                category = "road"
            elif s in (7,8,9,12,13,15,16,18,21) and layer in GREEN | {"rock"}:
                category = "ground"
            elif s in (14,19,20,22,23):
                category = "structure"
            else:
                continue
            secondary = names.get(r) if r else None
            if r and (any(k in r for k in WATER+ROAD) or secondary in ("ice","asphalt")):
                secondary = "avoid"
            for i in range(2,len(ids)):
                a,b,c = verts[ids[i-2]],verts[ids[i-1]],verts[ids[i]]
                if a == b or a == c or b == c:
                    continue
                if i & 1:
                    a,b = b,a
                if category == "ground":
                    self.add_ground(a,b,c,layer,secondary,t,r,s)
                else:
                    self.exclude(a,b,c,category)
                    if category == "water" and water_surface(t,s):
                        self.shore.add(a,b,c)

    def props(self, archive):
        config = archive.read(next(e for e in archive.files if e.name.lower()=="config.cfg"))
        items = {e.path.split("/")[1]:e for e in archive.files
                 if e.path.count("/") == 2 and e.name.lower().endswith(".qto")}
        pos = 12
        self.instances = 0
        while pos < len(config):
            tag,size = unpack_from("<4sI",config,pos)
            pos += 8
            if tag == b"INSU":
                if size % 588:
                    raise ValueError("Malformed stage instance table")
                for off in range(pos,pos+size,588):
                    self.instances += 1
                    key = config[off+260:off+520].partition(b"\0")[0].decode("cp1252")
                    matrix = unpack_from("<16f",config,off+520)
                    x,z = matrix[12],matrix[14]
                    code, = unpack_from("<I",config,off+584)
                    entry = items.get(key)
                    name = entry.name.lower() if entry else ""
                    if any(w in name for w in WATER) and "wheel" not in name:
                        self.add_water(archive.read(entry),matrix)
                    else:
                        radius = 7.0 if code in (3,8) or "sign" in name else 2.8
                        self.points[floor(x/SIZE),floor(z/SIZE)].append((x,z,radius))
            elif tag in (b"STRT",b"CHKP"):
                for off in range(pos,pos+size,324 if tag==b"STRT" else 284):
                    x,z = unpack_from("<f4xf",config,off+(308 if tag==b"STRT" else 260))
                    self.points[floor(x/SIZE),floor(z/SIZE)].append((x,z,8.))
            pos += size

    def add_water(self, data, m):
        # Animated water has a separate local-space QTO vertex and index list.
        nv,ni,ns = unpack_from("<III",data,16)
        p = len(data) - (ni+ns)*2 - nv*64
        if p < 32 or ni % 3:
            raise ValueError("Invalid water mesh")
        vertices = []
        for i in range(nv):
            x,y,z = unpack_from("<3f",data,p+64*i)
            vertices.append((m[0]*x+m[4]*y+m[8]*z+m[12],
                             m[1]*x+m[5]*y+m[9]*z+m[13],
                             m[2]*x+m[6]*y+m[10]*z+m[14]))
        for i in range(ni//3):
            a,b,c = unpack_from("<3H",data,p+nv*64+6*i)
            self.exclude(vertices[a],vertices[b],vertices[c],"water")
            self.shore.add(vertices[a],vertices[b],vertices[c])
        self.water_meshes += 1

    def exclude(self, a, b, c, category):
        ax,az = a[0],a[2]
        bx,bz = b[0],b[2]
        cx,cz = c[0],c[2]
        x0,z0,x1,z1 = min(ax,bx,cx),min(az,bz,cz),max(ax,bx,cx),max(az,bz,cz)
        edge = ((ax,az),(bx,bz),(cx,cz))
        edges = tuple(segment(edge[i-1],edge[i]) for i in range(3))
        area = (bx-ax)*(cz-az) - (bz-az)*(cx-ax)
        info = (x0,z0,x1,z1,category,edges,area)
        insert(self.hazards,info,x0,z0,x1,z1,5.)

    def add_ground(self, a,b,c,layer,second,primary,secondary,surface):
        x,y,z = a[:3]
        u,v,w = b[0]-x,b[1]-y,b[2]-z
        p,q,r = c[0]-x,c[1]-y,c[2]-z
        det = u*r-w*p
        if det <= .001:
            return
        sx,sz = (v*r-w*q)/det,(u*q-v*p)/det
        slope = hypot(sx,sz)
        if slope > .8:
            return
        col = a[3],b[3],c[3]
        cell = x,y,z,r/det,-p/det,-w/det,u/det,sx,sz,slope,col,layer,second,primary,secondary,surface
        insert(self.ground,cell,min(x,b[0],c[0]),min(z,b[2],c[2]),
               max(x,b[0],c[0]),max(z,b[2],c[2]))

    def locate(self, cell, x, z):
        for ax,ay,az,u,v,w,t,sx,sz,slope,colors,layer,second,primary,secondary,surface in self.ground.get(cell,()):
            dx,dz = x-ax,z-az
            b,c = dx*u+dz*v,dx*w+dz*t
            if b<0 or c<0 or b+c>1:
                continue
            a = 1-b-c
            ca,cb,cc = colors
            if secondary:
                blend = ((ca>>24)*a+(cb>>24)*b+(cc>>24)*c)/255.
                if (second=="avoid" and blend>.12) or (not second and blend>.35):
                    continue
                if blend>.5:
                    layer,primary = second,secondary
            if layer not in GREEN and layer!="rock":
                continue
            return ay+dx*sx+dz*sz,sx,sz,slope,layer,surface,colors,(a,b,c),primary

    def clear(self, cell, x, z, radius):
        for x0,z0,x1,z1,category,edges,area in self.hazards.get(cell,()):
            gap = radius + (1.7 if category=="road" else .85)
            if x < x0-gap or x > x1+gap or z < z0-gap or z > z1+gap:
                continue
            inside = abs(area) > 1e-7
            for side in edges:
                if distance(x,z,side) < gap:
                    return False
                ax,az,u,v,_ = side
                if (u*(z-az)-v*(x-ax))*area < 0:
                    inside = False
            if inside:
                return False
        return True

    def separated(self, cell, x, z, pad):
        u,v = cell
        for i in range(u-1,u+2):
            for j in range(v-1,v+2):
                for a,b,r in self.points.get((i,j),()):
                    if (x-a)**2+(z-b)**2 < (r+min(2.,pad))**2:
                        return False
                for a,b,r in self.occupied.get((i,j),()):
                    if (x-a)**2+(z-b)**2 < (r+pad)**2:
                        return False
        return True


def lighting(colors, weights, shade):
    rgb = 0xff000000
    for shift in (0,8,16):
        light = sum(((c>>shift)&255)*w for c,w in zip(colors,weights))
        rgb |= min(255,max(148,round((150+light*.43)*shade))) << shift
    return rgb


def plant(rng, n, tree, local, slope, layer):
    dry = n in (5,6,7,8,17,19)
    if tree:
        if n <= 4:
            kind = 5
        elif dry:
            kind = 4
        elif n <= 12:
            kind = rng.choice((0,2,2,3,3))
        elif n in (13,14,18,20):
            kind = rng.choice((0,0,1,1,1,2))
        else:
            kind = rng.choice((0,1,1,2,2,3))
        height = rng.uniform(.64,1.28)*(11.,13.,10.,10.5,6.,10.)[kind]
        if n == 14:
            height *= 1.28
        if local < 12:
            height *= .72
        width = min(9.,height*rng.uniform(.82,1.12)*(.40,.44,.61,.73,1.16,.41)[kind])
    else:
        if n <= 4:
            kind = rng.choice((9,9,9,9,10))
        elif dry:
            kind = rng.choice((7,7,7,7,7,9,9,9,10))
        else:
            kind = rng.choice((6,6,6,6,8,8,8,8,9,9,10))
        if layer=="rock" or (kind==10 and slope>.26):
            kind = 9
        width = rng.uniform(.62,1.45)*(1.3,1.1,.86,.92,2.7)[kind-6]
        height = width*rng.uniform(.76,1.22)*(.65,.62,.48,.64,.14)[kind-6]
    return kind,width,height


def build(n, levels=SOURCE, destination=DEST, audit=AUDIT):
    name = TRACKS[n-1]
    land = Land(levels/f"{name}.rcx",n)
    rng = Random(0x5EEDBBC0+n)
    counts = Counter()
    result = bytearray()
    stats = dict(stage=name, estimated_trees=TREES[n-1], source_props=land.instances,
                 water_meshes=land.water_meshes, line_m=round(land.length))
    for tree in (True,False):
        target = 9*TREES[n-1] if tree else max(9*max(SHRUBS[n-1],land.instances),round(land.length*.48))
        accepted = tries = nearby = cleared = farm = 0
        closest,max_slope = 1e6,0.
        while accepted < target and tries < target*90:
            tries += 1
            along = rng.random()*land.length
            ax,az,u,v,start = land.pieces[bisect(land.stations,along)]
            across = (7.5+86*rng.random()**1.5 if tree else 4.7+24*rng.random()**1.8)
            if tries > target*20:
                across *= 1.45
            if rng.random() < .5:
                across = -across
            x = ax+u*(along-start)-v*across
            z = az+v*(along-start)+u*across
            cell = floor(x/SIZE),floor(z/SIZE)
            face = land.locate(cell,x,z)
            if not face:
                continue
            y,sx,sz,slope,layer,surface,colors,weights,texture = face
            if tree and (slope>.72 or layer=="rock"):
                continue
            if not tree and slope>.58:
                continue
            # Keep irregular glades between stands. Reduce the bias once a
            # sparse course runs out of suitable near-road areas.
            if tries < target*10 and surface != 21:
                density = .61+.21*sin(.081*x+.049*z)+.27*cos(.044*z-.131*x)+.19*sin(.23*z)
                if rng.random() > density:
                    continue
            near = min((distance(x,z,line) for line in land.lines.get(cell,())),default=1e6)
            if near < (7.5 if tree else 4.7):
                continue
            kind,width,height = plant(rng,n,tree,near,slope,layer)
            pad = max(1.35,width*.30) if tree else width*.47+.10
            radius = min(width*.5,3.2) if tree else width*.5
            if near < (5.5 if tree else 4.)+radius:
                continue
            if not land.separated(cell,x,z,pad) or not land.clear(cell,x,z,radius):
                continue
            yaw = atan2(sx,-sz) if kind==10 else rng.random()*2*pi
            color = lighting(colors,weights,rng.uniform(.89,1.06))
            # Keep the original RNG sequence and spacing, including rejected
            # roots. A shoreline change must never reshuffle inland scenery.
            land.occupied[cell].append((x,z,pad))
            accepted += 1
            if tree and land.shore.clear_tree(name,x,y,z,layer,surface,texture):
                cleared += 1
                continue
            if tree and land.farm.clear_tree(name,x,y,z,layer,surface,texture,slope):
                farm += 1
                continue
            result.extend(RECORD.pack(x,y,z,width,height,yaw,color,kind))
            counts[kind] += 1
            nearby += near < 20
            closest = min(closest,near)
            max_slope = max(max_slope,slope)
        stats["trees" if tree else "roadside"] = dict(
            target=target,count=accepted-cleared-farm,shore_removed=cleared,farm_removed=farm,under20m=nearby,
            min_route_m=round(closest,3),max_slope=round(max_slope,3),attempts=tries)
    stats["kinds"] = dict(sorted(counts.items()))
    total = sum(counts.values())
    raw = pack("<I",total)+result
    path = destination/f"{n:02d}.woods"
    path.write_bytes(raw)
    if path.read_bytes()!=raw or len(raw)!=4+32*total:
        raise IOError(path)
    for *fields,color,kind in RECORD.iter_unpack(result):
        if not (all(map(isfinite,fields)) and color>>24==255 and 0<=kind<=10 and min(fields[3:5])>0):
            raise ValueError(f"Bad object in {path}")
    (audit/f"{n:02d}.woods.json").write_text(json.dumps(stats,indent=2))
    print(name,stats["trees"],stats["roadside"],flush=True)
    return stats


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage",type=int,nargs="*")
    numbers = parser.parse_args().stage or list(range(1,25))
    if len(set(numbers))!=len(numbers) or not all(1<=n<=24 for n in numbers):
        parser.error("Use unique stage numbers from 1 to 24.")
    DEST.mkdir(parents=True,exist_ok=True)
    AUDIT.mkdir(parents=True,exist_ok=True)
    with ProcessPoolExecutor(max_workers=5) as pool:
        summary = list(pool.map(build,numbers))
    for section in ("trees","roadside"):
        print(section,sum(r[section]["count"] for r in summary),"of",
              sum(r[section]["target"] for r in summary))
    if len(numbers)==24:
        (AUDIT/"woods.json").write_text(json.dumps(summary,indent=2))
