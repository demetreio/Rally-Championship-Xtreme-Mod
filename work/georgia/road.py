"""Georgian Rally. Track and surrounding terrain in RCX metres, -Y up."""
from bisect import bisect_right
from collections import defaultdict
from json import loads
from math import cos, sin, hypot, radians, floor, dist
from pathlib import Path
from random import Random


def centreline(course="sabaduri"):
    """Local WGS84 tangent plane and cubic Hermite interpolation in chainage."""
    geo = loads(Path(__file__).with_name(course+'.geojson').read_text(encoding='utf-8'))
    meta = geo['properties']
    llh = geo['geometry']['coordinates']
    stations = meta['chainage_m']
    lon0,lat0,alt = meta.get('origin',(44.914,41.91,1360))
    phi = radians(lat0)
    q = 1 - 0.00669438*sin(phi)**2
    sx, sz = radians(6378137*cos(phi)/q**.5), radians(6335439.33/q**1.5)
    keys = [((lon-lon0)*sx, alt-height, (lat0-lat)*sz) for lon,lat,height in llh]
    tangents = []
    for i,pt in enumerate(keys):
        a,b = max(0,i-1),min(len(keys)-1,i+1)
        v = tuple((keys[b][j]-keys[a][j])/(stations[b]-stations[a]) for j in range(3))
        if a<i<b:
            v = tuple(.5*((pt[j]-keys[a][j])/(stations[i]-stations[a])+
                          (keys[b][j]-pt[j])/(stations[b]-stations[i])) for j in range(3))
        tangents.append(v)

    def at(s):
        i = min(len(keys)-2,max(0,bisect_right(stations,s)-1))
        step = stations[i+1]-stations[i]
        t = (s-stations[i])/step
        return tuple((1-t)**2*((1+2*t)*keys[i][j]+step*t*tangents[i][j])+
                     t*t*((3-2*t)*keys[i+1][j]-step*(1-t)*tangents[i+1][j]) for j in range(3))
    n = round(meta['distance_m']/4)
    # Light smoothing keeps the insides of tight turns from folding.
    pts = []
    for i in range(-20,n+21):
        s = meta['distance_m']*i/n
        row = [at(s+k) for k in (-6,-3,0,3,6)]
        pts.append(tuple(sum(p[j]*wt for p,wt in zip(row,(1,4,6,4,1)))/16 for j in range(3)))
    if any(not 2.8<dist(a,b)<5.2 for a,b in zip(pts,pts[1:])):
        raise ValueError('Check road sample spacing')
    return pts


def normal(pts,i):
    a,b = pts[max(0,i-1)],pts[min(i+1,len(pts)-1)]
    dx,dz = b[0]-a[0],b[2]-a[2]
    length = hypot(dx,dz)
    return dz/length, -dx/length


def area(a,b,c):
    return (b[0]-a[0])*(c[2]-a[2])-(b[2]-a[2])*(c[0]-a[0])


def delaunay(vertices):
    """X-sweep Bowyer-Watson. Retire a circumcircle as soon as the sweep passes it."""
    def circle(a,b,c):
        x,z = v[a]
        u,w = v[b][0]-x,v[b][1]-z
        j,k = v[c][0]-x,v[c][1]-z
        d = 2*(u*k-w*j)
        if abs(d)<1e-8:
            return
        ox = ((u*u+w*w)*k-(j*j+k*k)*w)/d
        oz = ((j*j+k*k)*u-(u*u+w*w)*j)/d
        r = ox*ox+oz*oz
        active.append((x+ox+r**.5,x+ox,z+oz,r,a,b,c))

    v = [(x,z) for x,y,z in vertices]+[(-30000,-25000),(30000,-25000),(0,30000)]
    n = len(vertices)
    active = []
    circle(n,n+1,n+2)
    for i in sorted(range(n),key=v.__getitem__):
        x,z = v[i]
        borders = {}
        keep = []
        for record in active:
            stop,cx,cz,r,a,b,c = record
            if stop<x-1e-7:
                if max(a,b,c)<n:
                    yield a,b,c
            elif (x-cx)*(x-cx)+(z-cz)*(z-cz)<=r+1e-8:
                for p,q in ((a,b),(b,c),(c,a)):
                    if (q,p) in borders:
                        del borders[q,p]
                    else:
                        borders[p,q] = 1
            else:
                keep.append(record)
        active = keep
        for a,b in borders:
            circle(a,b,i)
    for *_,a,b,c in active:
        if max(a,b,c)<n:
            yield a,b,c


def landscape(pts,course="sabaduri",sites=None):
    """Build a conforming mesh around the two shoulder edges, including hairpins."""
    rng = Random(10730)
    normals = [normal(pts,i) for i in range(len(pts))]
    def offset(i,t):
        x,y,z = pts[i]
        a,b = normals[i]
        return (x+t*a,y+.065,z+t*b)
    left = [offset(i,4.6) for i in range(len(pts))]
    right = [offset(i,-4.6) for i in range(len(pts))]
    # Keep both ends of the road strip closed with the same cross-section.
    edge_loop = left+[offset(len(pts)-1,t) for t in (3.2,0,-3.2)]+right[::-1]+[offset(0,t) for t in (-3.2,0,3.2)]
    count = len(edge_loop)
    # Vertices of the three internal end points must match the road's elevation.
    for i in (len(pts),len(pts)+1,len(pts)+2,count-3,count-2,count-1):
        x,y,z = edge_loop[i]
        edge_loop[i]=(x,y-.065,z)
    altitude=loads(Path(__file__).with_name(course+'.geojson').read_text(encoding='utf-8'))['properties'].get('origin',(44.914,41.91,1360))[2]
    dem = [list(map(int,line.split(','))) for line in
           Path(__file__).with_name('terrain.csv' if course=='sabaduri' else course+'.csv').read_text().splitlines()]
    def elevation(x,z):
        u,v = x/40+65,z/40+65
        i,j = int(u),int(v)
        f,g = u-i,v-j
        return altitude-((1-g)*((1-f)*dem[j][i]+f*dem[j][i+1])+
                     g*((1-f)*dem[j+1][i]+f*dem[j+1][i+1]))
    field = list(edge_loop)
    nearby = defaultdict(list)
    for i,(x,y,z) in enumerate(pts):
        nearby[floor(x/32),floor(z/32)].append(i)
    def nearest(x,z):
        gx,gz = floor(x/32),floor(z/32)
        best,idx = 150*150,None
        for a in range(6):
            for ix in range(gx-a,gx+a+1):
                for iz in range(gz-a,gz+a+1):
                    if a and max(abs(ix-gx),abs(iz-gz))!=a:
                        continue
                    for i in nearby.get((ix,iz),()):
                        px,_,pz = pts[i]
                        dd=(x-px)**2+(z-pz)**2
                        if dd<best:
                            best,idx=dd,i
            if best<(32*a)**2:
                break
        return best**.5,idx

    grid = set()
    for x,y,z in pts[::4]:
        gx,gz = floor(x/10),floor(z/10)
        grid.update((gx+i,gz+j) for i in range(-13,14) for j in range(-13,14)
                    if i*i+j*j<=155)
    def ground(x,z,limit):
        d,i=nearest(x,z)
        if d<limit or d>121 or i is None:
            return
        px,y,pz=pts[i]
        bank=sin(x*.012+z*.007)+.52*cos(z*.017-x*.014)
        undulation=sin(.092*x+.064*z)+.4*sin(.21*z-.19*x)
        side=1 if (x-px)*normals[i][0]+(z-pz)*normals[i][1]>0 else -1
        grade=side*.29*bank-.13+.055*undulation
        actual = elevation(x,z)
        influence = min(1.,(d-6)/58)**1.4
        close = y+.24+min(27,d-5)*grade
        height = close*(1-influence)+actual*influence
        field.append((x,height,z))
    for ix,iz in sorted(grid):
        ground((ix+rng.uniform(.16,.84))*10,(iz+rng.uniform(.16,.84))*10,9.3)
    for side in (-1,1):
        for i in range(0,len(pts),2):
            x,_,z = offset(i,side*rng.uniform(7.7,8.7))
            ground(x,z,7.3)
    # Take the hills out to the horizon. Keep the distant mesh clear of the
    # driving corridor. Terrain samples span 5.2 km, every 40 m.
    for ix in range(-63,64):
        for iz in range(-63,64):
            x,z = ix*40+rng.uniform(-2,2),iz*40+rng.uniform(-2,2)
            if nearest(x,z)[0]>132:
                field.append((x,elevation(x,z),z))
    if course=='turtle':
        from . import lake
        field=lake.fit(field,count)
        if sites:
            field=sites.grade(field,count,nearest)
    # Check every boundary segment, then discard the component inside the road.
    # Delaunay edges are undirected here. Two neighbours share an exact edge.
    boundary = {tuple(sorted((i,(i+1)%count))) for i in range(count)}
    found=set()
    faces=[]
    for a,b,c in delaunay(field):
        for i,j in ((a,b),(b,c),(c,a)):
            if i<count and j<count:
                found.add(tuple(sorted((i,j))))
        if max(a,b,c)<count:
            x,y,z = (sum(field[i][k] for i in (a,b,c))/3 for k in range(3))
            _,i = nearest(x,z)
            if i is not None and min(
                segment_distance(x,z,pts[j],pts[j+1]) for j in range(max(0,i-2),min(len(pts)-1,i+2))
            )<4.6:
                continue
        tri = (field[a],field[b],field[c])
        if max(dist(tri[k],tri[k-1]) for k in range(3))>125:
            continue
        if area(*tri)<0:
            tri = tri[0],tri[2],tri[1]
        faces.append(tri)
    if boundary-found:
        raise ValueError(f'Interrupted shoulder edges: {sorted(boundary-found)[:10]}')
    return left,right,faces


def segment_distance(x,z,a,b):
    dx,dz=b[0]-a[0],b[2]-a[2]
    u=max(0,min(1,((x-a[0])*dx+(z-a[2])*dz)/(dx*dx+dz*dz)))
    return hypot(x-a[0]-u*dx,z-a[2]-u*dz)
