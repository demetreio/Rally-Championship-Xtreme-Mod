"""Turtle Lake roadside architecture. Units are metres in the north-up route frame.

Simplified sites from OpenStreetMap contributors (ODbL 1.0, see README).
Dimensions are adjusted for shoulder clearance and the smoothed centreline.
All facade, roof and fence details are modelled here, not taken from imagery.
"""
from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass
from math import ceil, cos, floor, hypot, sin, tau

from . import mesh, road

# Row-major cells in BuildingArt.cs, with extruded eight-pixel borders.
(STONE, RENDER, BOARDS, CEDAR, CLAY, GREEN, GLASS, WINDOW,
 CONCRETE, DOOR, IRON, CREAM, SLATE, PLINTH, PAVING, WHITE) = range(16)


@dataclass
class Lot:
    style: str
    x: float
    y: float
    z: float
    w: float  # half extents along the facade and into the building
    d: float
    c: float  # unit direction along the facade
    s: float
    height: float

    def position(self, u, v, h):
        return self.x+self.c*u-self.s*v, self.y-h, self.z+self.s*u+self.c*v

    def local(self, x, z):
        x,z=x-self.x,z-self.z
        return x*self.c+z*self.s, z*self.c-x*self.s

    def outline(self):
        if self.style=='tower':
            return [(self.w*cos(i*tau/12),self.w*sin(i*tau/12)) for i in range(12)]
        return [(-self.w,-self.d),(self.w,-self.d),(self.w,self.d),(-self.w,self.d)]


# Station, plan centre X/Z, width/depth, facade axis, eaves, base above road.
# The backs of the museum cottages and the round tower are set into terraces.
PLOTS = (
    ('flats',59, -556.4,-343.2, 25,20, .439,.899, 21, .5),
    ('flats',66, -537.6,-319.8, 24.5,14, .555,.832, 18, .5),
    ('flats',72, -532,-292.1, 23,15, .700,.714, 18, .8),
    ('flats',83, -507.3,-244.7, 31,26, .745,.667, 9, 1.5),
    ('flats',132, -332.6,-152, 30,24, -.948,-.317, 12, -.5),
    ('lodge',385, -272.3,183.6, 4.6,3.9, .917,.4, 3.2, .15),
    ('lodge',392, -247.2,195.4, 5,3.3, .89,.455, 3.1, .2),
    ('house',387, -271.1,197.7, 10.1,16.8, .929,.370, 5.9, .55),
    ('cabin',395, -245.7,215.8, 12.5,9.2, .406,-.914, 4.1, .8),
    ('cabin',400, -223.2,219, 5.8,5.3, .89,.455, 3.3, .5),
    ('house',408, -196.7,232.4, 11.2,8.3, .061,.998, 5.8, .8),
    ('cabin',476, -164.6,347.2, 15.1,7.4, -.918,.397, 4.6, 1.0),
    ('house',480, -194.6,376.2, 16,10.8, .041,.999, 5.2, .3),
    ('tower',480, -188.5,383, 5.6,5.6, 0,1, 8.3, .3),
    ('cabin',480, -210.2,378.6, 16.9,14.5, 1,0, 6.6, .7),
    ('pavilion',652, 499.7,520.3, 108,11, .983,-.185, 3.6, -.25),
)

# Breaks between runs are the driveways and the museum forecourt.
FENCES = ((54,63,2.25),(65,76,2.25),(373,383,1.55),(394,405,1.55),(451,471,1.85))


class Forecourt:
    """Bridge the curved shoulder to a straight frontage with a graded apron."""
    def __init__(self,points,lot):
        self.lot=lot
        self.edge=[]
        for i in range(635,666):
            x,y,z=points[i]
            a,b=road.normal(points,i)
            u,v=lot.local(x-4.6*a,z-4.6*b)
            self.edge.append((u,v,y+.065))
        self.us=[p[0] for p in self.edge]
        self.end=-lot.d-1.6

    def inside(self,x,z,pad=0):
        u,v=self.lot.local(x,z)
        if not self.us[0]-pad<=u<=self.us[-1]+pad or v>self.end+pad:
            return False
        i=min(len(self.us)-1,max(1,bisect_right(self.us,u)))
        a,b,_=self.edge[i-1]
        c,d,_=self.edge[i]
        return v>=b+(d-b)*(u-a)/(c-a)-pad

    def samples(self):
        for u,v,y in self.edge:
            # The last five metres are level for the parking bays.
            n=max(1,round((self.end-5-v)/4))
            for j in range(1,n+1):
                yield self.lot.position(u,v+(self.end-5-v)*j/n,(self.lot.y-y)*(1-j/n))
            yield self.lot.position(u,self.end,0)


class Settlement:
    def __init__(self, points):
        self.plots=[]
        self.fences=[]
        self.fence_rings=[]
        self.cells=defaultdict(list)
        for style,k,x,z,w,d,c,s,height,rise in PLOTS:
            length=hypot(c,s)
            self.plots.append(Lot(style,x,points[k][1]-rise,z,w/2,d/2,c/length,s/length,height))
        self.court=Forecourt(points,next(lot for lot in self.plots if lot.style=='pavilion'))
        for start,end,height in FENCES:
            def post(i):
                x,y,z=points[i]
                a,b=road.normal(points,i)
                return x-6.65*a,y,z-6.65*b
            posts=[post(i) for i in range(start,end+1)]
            panels=[]
            for (x,y,z),(a,b,c) in zip(posts,posts[1:]):
                length=hypot(a-x,c-z)
                lot=Lot('fence',(a+x)/2,(b+y)/2,(c+z)/2,length/2,.14,
                        (a-x)/length,(c-z)/length,height)
                self.fences.append((lot,y-b))
                panels.append(lot)
            # Intersect adjoining panel edges at each post. Each run has just
            # two end caps, leaving the driveways open and no internal walls.
            front,back=[],[]
            for i,(x,y,z) in enumerate(posts):
                p,q=panels[max(0,i-1)],panels[min(i,len(panels)-1)]
                scale=p.d/(1+p.c*q.c+p.s*q.s)
                dx,dz=-(p.s+q.s)*scale,(p.c+q.c)*scale
                front.append((x+dx,y,z+dz))
                back.append((x-dx,y,z-dz))
            self.fence_rings.append((front+back[::-1],height))
        for lot in self.plots+[piece for piece,_ in self.fences]:
            r=hypot(lot.w,lot.d)+(7 if lot.style=='fence' else 36)
            for i in range(floor((lot.x-r)/32),floor((lot.x+r)/32)+1):
                for j in range(floor((lot.z-r)/32),floor((lot.z+r)/32)+1):
                    self.cells[i,j].append(lot)

    def nearby(self,x,z):
        return self.cells.get((floor(x/32),floor(z/32)),())

    def reserved(self,x,z,tree):
        # Remove roots in foundations and leave a viewing corridor across
        # forecourts. Keep the wooded banking on the rest of the climb.
        if x>400 and self.court.inside(x,z,1.4):
            return True
        for lot in self.nearby(x,z):
            u,v=lot.local(x,z)
            pad=4.8 if tree else .95
            front=pad if lot.style=='fence' else (26 if tree else 2.5)
            if abs(u)<lot.w+pad and -lot.d-front<v<lot.d+pad:
                return True
        return False

    def grade(self,field,count,nearest):
        """Feather each pad into the hillside before triangulation."""
        out=field[:count]
        for x,y,z in field[count:]:
            if x>400 and self.court.inside(x,z,.35):
                continue
            best=6
            level=y
            for lot in self.nearby(x,z):
                if lot.style=='fence':
                    continue
                u,v=lot.local(x,z)
                edge=max(abs(u)-lot.w,abs(v)-lot.d)
                if edge<best:
                    best,level=edge,lot.y
            weight=max(0,min(1,(6-best)/5))
            out.append((x,y+(level-y)*weight,z))
        # Sample each perimeter so long terrain edges cannot cut through a
        # door or span a steep grade behind the lakeside retaining wall.
        for lot in self.plots:
            nx,nz=ceil(2*lot.w/4),ceil(2*lot.d/4)
            for i in range(nx+1):
                for j in range(nz+1):
                    if i not in (0,nx) and j not in (0,nz):
                        continue
                    p=lot.position((lot.w+.55)*(2*i/nx-1),(lot.d+.55)*(2*j/nz-1),0)
                    if nearest(p[0],p[2])[0]>7.2:
                        out.append(p)
        out.extend(self.court.samples())
        return out

    def paving(self,tri):
        # Use the same physical triangles for the pavers as for the bank.
        # All three corners must be inside so the shoulder stays intact.
        if not all(x>400 and self.court.inside(x,z,.001) for x,_,z in tri):
            return None
        uv=[self.court.lot.local(x,z) for x,_,z in tri]
        u0,v0=map(min,zip(*uv))
        def vertex(p,u,v):
            return (*p,mesh.diffuse(p[0],p[2],.87),
                    (512*(PAVING%4)+8.5+495*min(1,(u-u0)/6))/2048,
                    (512*(PAVING//4)+8.5+495*min(1,(v-v0)/6))/2048)
        return tuple(vertex(p,*st) for p,st in zip(tri,uv))

    def geometry(self):
        faces=[]
        for lot in self.plots:
            model=Model(lot,faces)
            if lot.style=='flats':
                model.flats()
            elif lot.style=='tower':
                model.tower()
            elif lot.style=='pavilion':
                model.pavilion()
            else:
                model.cottage()
        for lot,rise in self.fences:
            Model(lot,faces).fence(rise)
        return faces

    def solids(self):
        """Outward-facing hidden walls in RCX coordinates. Keep each pair
        together in the same collision leaf by sharing the last vertex.
        """
        faces=[]
        def perimeter(ring,foot,top):
            # X reflection reverses plan winding. Heights follow the grade.
            corners=[((-x,y-foot,z,0,0.,0.),(-x,y-top,z,0,0.,0.)) for x,y,z in ring]
            for i,(b,c) in enumerate(corners):
                a,d=corners[i-1]
                faces.extend(((mesh.TRUNK,a,b,c),(mesh.TRUNK,d,a,c)))
        for lot in self.plots:
            perimeter([lot.position(u,v,0) for u,v in reversed(lot.outline())],-3,lot.height)
        for ring,height in self.fence_rings:
            perimeter(ring,-1.85,height+.08)
        return faces


class Model:
    """Local U runs along the street, V into the lot and H upwards."""
    def __init__(self,lot,faces):
        self.lot,self.faces=lot,faces

    def vertex(self,p,tile,light,u,v):
        tint=round(255*min(1,light))*0x010101
        return (*self.lot.position(*p),tint,
                (512*(tile%4)+8.5+495*u)/2048,(512*(tile//4)+8.5+495*v)/2048)

    def quad(self,tile,a,b,c,d,light=1):
        # Bottom edge first for a counterclockwise walk around a footprint.
        a,b,c,d=(self.vertex(p,tile,light,u,v)
                 for p,(u,v) in zip((a,b,c,d),((0,1),(1,1),(1,0),(0,0))))
        self.faces.extend(((mesh.BUILDING,a,b,c),(mesh.BUILDING,a,c,d)))

    def triangle(self,tile,a,b,c,light):
        self.faces.append((mesh.BUILDING,self.vertex(a,tile,light,0,1),
                           self.vertex(b,tile,light,1,1),self.vertex(c,tile,light,.5,0)))

    def wall(self,tile,a,b,base,top,light=1):
        self.quad(tile,(*a,base),(*b,base),(*b,top),(*a,top),light)

    def slab(self,tile,x0,x1,z0,z1,h,light=1):
        self.quad(tile,(x0,z0,h),(x1,z0,h),(x1,z1,h),(x0,z1,h),light)

    def box(self,tile,x0,x1,z0,z1,base,top,light=1):
        self.wall(tile,(x0,z0),(x1,z0),base,top,light)
        self.wall(tile,(x1,z0),(x1,z1),base,top,.68*light)
        self.wall(tile,(x1,z1),(x0,z1),base,top,.78*light)
        self.wall(tile,(x0,z1),(x0,z0),base,top,.85*light)
        self.slab(tile,x0,x1,z0,z1,top,light)
        if base>0:
            self.quad(tile,(x0,z1,base),(x1,z1,base),(x1,z0,base),(x0,z0,base),.54*light)

    def roof(self,tile,pitch):
        """Gabled tile or metal roof with projecting eaves and a ridge cap."""
        w,d,h=self.lot.w,self.lot.d,self.lot.height
        r=h+d*pitch
        self.triangle(BOARDS,(w,-d,h),(w,d,h),(w,0,r),.72)
        self.triangle(BOARDS,(-w,d,h),(-w,-d,h),(-w,0,r),.87)
        w+=.55
        d+=.58
        e=r-pitch*d
        bays=ceil(w/2.5)
        for i in range(bays):
            a,b=w*(2*i/bays-1),w*(2*(i+1)/bays-1)
            self.quad(tile,(a,-d,e),(b,-d,e),(b,0,r),(a,0,r),1)
            self.quad(tile,(b,d,e),(a,d,e),(a,0,r),(b,0,r),.81)
        self.box(tile,-w,w,-.105,.105,r-.085,r+.08)
        for side in (-1,1):
            self.box(IRON,-w,w,side*d-.06,side*d+.06,e-.16,e)
            x=side*w
            self.quad(IRON,(x,-side*d,e-.15),(x,0,r-.15),(x,0,r),(x,-side*d,e))
            self.quad(IRON,(x,0,r-.15),(x,side*d,e-.15),(x,side*d,e),(x,0,r))

    def flats(self):
        w,d,h=self.lot.w,self.lot.d,self.lot.height
        self.box(PLINTH,-w,w,-d,d,-3,.32,.88)
        self.box(CEDAR,-w,w,-d,d,.32,h,.76)
        bays=round(2*w/3.65)
        for i in range(round(h/3)):
            y=i*3
            # Recessed windows, wraparound pale balcony edges, dark balustrades.
            self.box(CREAM,-w-.16,w+.16,-d-1.6,-d+.15,y+.18,y+.8)
            self.box(IRON,-w,w,-d-1.56,-d-1.45,y+1.23,y+1.32)
            for k in range(bays):
                a=w*(2*k/bays-1)
                b=a+2*w/bays
                door=i==0 and k==bays//2
                t=DOOR if door else WINDOW if (k+i)%3 else GLASS
                self.wall(t,(a+.24,-d-.035),(b-.24,-d-.035),y+.54,y+2.86,.92)
                self.wall(IRON,(a,-d-1.55),(a+.07,-d-1.55),y+.8,y+1.26)
            for side in (-1,1):
                x=side*(w+.04)
                n=round(d/2)
                for k in range(n):
                    z=d*((2*k+1)/n-1)
                    self.wall(WINDOW,(x,z-side*1.04),(x,z+side*1.04),y+.88,y+2.65,.83)
                self.wall(CREAM,(x,-side*d),(x,side*d),y+.23,y+.65,.86)
        for k in (0,bays//3,2*bays//3,bays):
            a=w*(2*k/bays-1)
            self.box(BOARDS,a-.17,a+.17,-d-1.77,-d-1.31,-2,h+.65,.93)
        self.box(CREAM,-w-.3,w+.3,-d-1.76,d+.3,h,h+.42)
        self.box(SLATE,-w-.46,w+.46,-d-1.84,d+.46,h+.42,h+.63)
        self.box(CONCRETE,-w*.45,w*.22,-.45*d,.44*d,h+.63,h+1.85)

    def cottage(self):
        w,d,h=self.lot.w,self.lot.d,self.lot.height
        booth=self.lot.style=='lodge'
        timber=self.lot.style=='cabin'
        self.box(PLINTH,-w,w,-d,d,-2.5,.36)
        # Keep individual courses of stone and timber at a consistent scale.
        material=CEDAR if timber else STONE
        corners=self.lot.outline()
        rows=ceil((h-.36)/3.3)
        for i,b in enumerate(corners):
            a=corners[i-1]
            n=ceil(hypot(a[0]-b[0],a[1]-b[1])/4.6)
            for k in range(n):
                left=tuple(p+(q-p)*k/n for p,q in zip(a,b))
                right=tuple(p+(q-p)*(k+1)/n for p,q in zip(a,b))
                for j in range(rows):
                    self.wall(material,left,right,.36+(h-.36)*j/rows,
                              .36+(h-.36)*(j+1)/rows,(.83,.96,.68,.77)[i])
        self.roof(SLATE if timber else CLAY,.45 if booth else .33)
        floors=1 if h<5 else 2
        n=3 if booth else 2*int(w/3)+1
        for i in range(floors):
            y=i*h/floors
            for k in range(n):
                x=w*((2*k+1)/n-1)
                door=k==n//2 and not i
                size=.56 if door else min(.92,w/n*.74)
                low,high=(.14,2.52) if door else (y+.84,y+2.27)
                self.wall(DOOR if door else WINDOW,(x-size,-d-.05),(x+size,-d-.05),low,high)
                if not door:
                    self.box(CREAM,x-size-.09,x+size+.09,-d-.21,-d,low-.11,low)
            for side in (-1,1):
                for k in range(ceil(d/2)):
                    x=side*(w+.05)
                    z=d*((2*k+1)/ceil(d/2)-1)
                    self.wall(WINDOW,(x,z-.81*side),(x,z+.81*side),y+.83,y+2.25,.84)
        self.box(PAVING,-w-.2,w+.2,-d-1.4,-d,-1,.105)
        if floors==2:
            y=h/2
            self.box(CEDAR,-w,w,-d-1.27,-d,y-.13,y+.09)
            self.box(BOARDS,-w,w,-d-1.28,-d-1.16,y+.92,y+1.02)
            for i in range(17):
                x=w*(i/8-1)
                self.box(BOARDS,x-.055,x+.055,-d-1.27,-d-1.18,y+.09,y+.92)
        self.box(STONE,-.95,.95,-d-.58,-d,.105,.23)
        if booth:
            # Projecting cedar trim and a shallow lintel over the ticket window.
            for x in (-w+.09,w-.09):
                self.box(BOARDS,x-.1,x+.1,-d-.16,-d+.12,0,h-.08)
            self.box(CEDAR,-w-.38,w+.38,-d-.4,-d-.04,h-.51,h-.29)
        else:
            self.box(STONE,w*.52,w*.52+.76,.2,.96,h-.5,h+d*.33+1.05)
            self.box(SLATE,w*.52-.08,w*.52+.84,.12,1.04,h+d*.33+1.05,h+d*.33+1.23)
            # Timber canopy above the entrance, supported clear of the door.
            self.quad(CLAY,(-1.6,-d-1.5,2.55),(1.6,-d-1.5,2.55),
                      (1.6,-d,2.98),(-1.6,-d,2.98))
            for x in (-1.35,1.35):
                self.box(BOARDS,x-.09,x+.09,-d-1.36,-d-1.18,0,2.68)

    def tower(self):
        ring=self.lot.outline()
        h=self.lot.height
        for i,b in enumerate(ring):
            a=ring[i-1]
            light=.82-.14*(a[1]+b[1])/(2*self.lot.w)
            def scale(p,r):
                return p[0]*r,p[1]*r
            for j in range(5):
                self.wall(STONE,a,b,-2+(h+2)*j/5,-2+(h+2)*(j+1)/5,light)
            self.wall(PLINTH,scale(a,1.045),scale(b,1.045),-2,.85,light)
            self.wall(CREAM,scale(a,1.08),scale(b,1.08),h-.54,h,light)
            for y in (2.65,5.64):
                left=tuple(.62*u+.40*v for u,v in zip(a,b))
                right=tuple(.40*u+.62*v for u,v in zip(a,b))
                self.wall(IRON,left,right,y,y+1.12,.48)
            a,b=scale(a,1.17),scale(b,1.17)
            self.wall(IRON,a,b,h-.08,h+.17,light)
            self.triangle(SLATE,(*a,h+.17),(*b,h+.17),(0,0,h+1.44),light)

    def pavilion(self):
        w,d,h=self.lot.w,self.lot.d,self.lot.height
        self.roof(GREEN,.27)
        self.box(PAVING,-w-.6,w+.6,-d-1.6,d+.25,-3,.12)
        for k in range(-19,20):
            if k%10:
                self.slab(WHITE,2.7*k-.055,2.7*k+.055,-d-6.28,-d-1.73,.024,.84)
        bays=round(w/2)
        for k in range(bays):
            a,b=w*(2*k/bays-1),w*(2*(k+1)/bays-1)
            self.wall(GLASS,(a,-d),(b,-d),.12,h,.87+.04*(k%3))
            self.wall(GLASS,(b,d),(a,d),.12,h,.68)
            if k%6!=2:
                self.box(CREAM,a,b,-d-.56,-d-.02,.11,.82)
                self.slab(PLINTH,a,b,-d-.52,-d-.07,.84,.65)
            else:
                self.wall(DOOR,(a+1.4,-d-.06),(b-1.4,-d-.06),.12,2.63)
            self.box(IRON,a-.105,a+.105,-d-.18,-d+.16,.12,h)
        self.box(IRON,w-.105,w+.105,-d-.18,-d+.16,.12,h)
        for side in (-1,1):
            x=side*w
            for i in range(3):
                self.wall(GLASS,(x,side*d*(2*i/3-1)),(x,side*d*(2*(i+1)/3-1)),.12,h,.85)
        self.box(CREAM,-w-.56,w+.56,-d-.56,-d-.37,h-.49,h-.2)
        for k in (-2,-1,0,1,2):
            x=22*k
            self.box(IRON,x-.38,x+.38,-d-.4,-d+.35,h-.3,h+1.16)
            self.box(SLATE,x-.5,x+.5,-d-.49,-d+.46,h+1.16,h+1.28)

    def fence(self,rise):
        w,d,h=self.lot.w,self.lot.d,self.lot.height
        # Follow the road grade even where a panel spans a steep driveway.
        def edge(u,v,y):
            return u,v,y+rise*u/(2*w)
        base=.69 if h>2 else .46
        for tile,lo,hi in ((PLINTH,-1.85,base),(BOARDS,base,h),(IRON,h,h+.08)):
            self.quad(tile,edge(-w,-d,lo),edge(w,-d,lo),edge(w,-d,hi),edge(-w,-d,hi),.9)
            self.quad(tile,edge(w,d,lo),edge(-w,d,lo),edge(-w,d,hi),edge(w,d,hi),.77)
        self.quad(IRON,edge(-w,-d,h+.08),edge(w,-d,h+.08),edge(w,d,h+.08),edge(-w,d,h+.08))
        self.box(IRON,-w-.07,-w+.07,-d-.035,d+.035,-1.65,h-rise/2+.18)
