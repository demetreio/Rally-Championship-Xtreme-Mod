"""Shore setbacks for the stock stages. Horizontal coordinates and Y are metres."""
from collections import defaultdict
from math import floor

# Animated conveyors, dry riverbeds, bridges and ice are not open water.
# Some lakes use a road/terrain surface ID rather than the water ID.
def water_surface(name, surface):
    return ((surface == 6 and name != "temproadb.tex")
            or name.startswith(("lake000", "arc_sea 01.", "arc_river 0")))


class Shore:
    CELL = 36
    LIMIT = 35

    def __init__(self):
        self.edges = defaultdict(list)

    def add(self, a, b, c):
        # Land.clear already excludes roots inside a water triangle. Its
        # nearest point must therefore be on one of the three segments.
        for p,q in ((a,b),(b,c),(c,a)):
            x,y,z = p[:3]
            u,v,w = q[0]-x,q[1]-y,q[2]-z
            length2 = u*u+w*w
            if length2 < 1e-10:
                continue
            edge = (x,y,z,u,v,w,1/length2)
            for i in range(floor(min(x,q[0])/self.CELL), floor(max(x,q[0])/self.CELL)+1):
                for j in range(floor(min(z,q[2])/self.CELL), floor(max(z,q[2])/self.CELL)+1):
                    self.edges[i,j].append(edge)

    def nearest(self, x, y, z):
        best = self.LIMIT**2
        rise = None
        ix,iz = floor(x/self.CELL),floor(z/self.CELL)
        for i in range(ix-1,ix+2):
            for j in range(iz-1,iz+2):
                for ax,ay,az,u,v,w,inv in self.edges.get((i,j),()):
                    dx,dz = x-ax,z-az
                    t = min(1.,max(0.,(dx*u+dz*w)*inv))
                    d2 = (dx-t*u)**2+(dz-t*w)**2
                    if d2 < best:
                        best = d2
                        rise = ay+t*v-y  # RCX uses negative Y for up
        return best**.5, rise

    def clear_tree(self, stage, x, y, z, layer, surface, texture):
        """Keep inland sand, snowy banks and forested cliffs above the water."""
        if not self.edges or layer == "snow":
            return False
        # These broad beaches extend well past the normal setback. Restrict
        # to their dominant material and elevation, not the inland copies.
        if stage == "manx3" and surface == 7 and texture.startswith("tex022") and abs(y-.1) <= 9:
            return True
        if stage == "welsh2" and surface == 7 and texture == "tex01333.tex" and abs(y-1.34) <= 4:
            return True
        dist,rise = self.nearest(x,y,z)
        if rise is None:
            return False
        # Welsh 3's yellow beach is catalogued as grass.
        if layer == "sand" or (stage == "welsh3" and texture == "tex01588.tex"):
            return abs(rise) <= 6
        if layer == "dirt" and dist <= 25:
            return abs(rise) <= 3.5
        return dist <= 12 and abs(rise) <= 2.5
