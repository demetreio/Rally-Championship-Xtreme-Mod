"""Turtle Lake shoreline and finish overlook in the local RCX coordinate frame."""
from math import hypot, ceil, sin, cos

# Simplified OSM way 28043570, © OpenStreetMap contributors (ODbL 1.0).
# https://www.openstreetmap.org/way/28043570
SHORE = ((494,553),(581,536),(646,546),(668,560),(704,583),(718,619),
         (648,666),(612,674),(548,686),(513,683),(492,677),(467,705),
         (426,709),(377,718),(354,689),(357,642),(372,599),(400,583),
         (439,569),(452,564))
WATER = 610-686.7
EDGES = tuple(zip(SHORE, SHORE[1:]+SHORE[:1]))


def distance(x,z):
    """Signed distance to the water's edge. Negative in the lake."""
    inside=False
    nearest=1e6
    for (a,b),(c,d) in EDGES:
        u,v=c-a,d-b
        if (b>z)!=(d>z) and x<a+(z-b)*u/v:
            inside=not inside
        t=max(0,min(1,((x-a)*u+(z-b)*v)/(u*u+v*v)))
        nearest=min(nearest,(x-a-u*t)**2+(z-b-v*t)**2)
    return (-1 if inside else 1)*nearest**.5


def beach(x,y,z):
    return 320<x<755 and z>520 and abs(y-WATER)<=2.5 and distance(x,z)<10


def overlook(x,z):
    # Break the canopy on the final approach to allow views of the north shore.
    return 345<x<640 and 470<z<575 and z>478+.055*(x-350)


def fit(field, count):
    """Add shore samples before triangulation. Keep all road boundaries fixed."""
    land=field[:count]
    for x,y,z in field[count:]:
        if 308<x<765 and 465<z<767:
            d=distance(x,z)
            if d<3:
                continue
            # Roll the bank down to the shore. Keep the road surface and
            # approach level with the sampled elevation above the water.
            alpha=min(1.,d/44)
            y=min(y,WATER-.3)*alpha+(WATER-.09*d)*(1-alpha)
        land.append((x,y,z))
    for (a,b),(c,d) in EDGES:
        n=ceil(hypot(a-c,b-d)/6)
        for i in range(n):
            land.append((a+(c-a)*i/n,WATER,b+(d-b)*i/n))
    for x in range(354,720,8):
        for z in range(536,720,6):
            if distance(x,z)<-3:
                land.append((x,WATER,z))
    return land


def surface(tri):
    """Tint a small white area of the board atlas, above the physical plane."""
    def vertex(x,y,z):
        depth=min(1.,abs(distance(x,z))/26)
        k=sin(z*1.41+x*.054)*6+cos(x*.19+z*.37)*5+sin(.044*x-.17*z)*9
        r,g,b=round(67-23*depth+k),round(125-19*depth+k),round(118+8*depth+k)
        return x,y-.06,z,r<<16|g<<8|b,310/512,474/512
    return (6,*(vertex(*pt) for pt in tri))
