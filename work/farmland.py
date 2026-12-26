"""Keep new trees off cultivated ground and out of the stock stages' farmyards."""
from collections import defaultdict
from math import floor

# These materials were checked against the stock stage meshes. UK terrain
# reuses meadow grass in woodland, so grass alone cannot identify a field.
CROPS = {"farm grass.tex", "tea tileable.tex", "crop1.tex", "crop2.tex",
         "crop3.tex", "crop4.tex"}
LIVESTOCK = {"cow.tex", "sheep.tex", "hay bail.tex", "tractor.tex"}
BUILDINGS = {"kenyan_barn.tex", "tex20005.tex", "tex20032.tex", "tex20035.tex",
             "tex20039.tex", "tex20040.tex", "tex20044.tex", "tex20046.tex",
             "tex20062.tex", "tex20132.tex", "tex20265.tex", "tex21106.tex",
             "tex21107.tex", "tex21122.tex", "tex21179.tex", "tex21181.tex",
             "tex21183.tex"}
FENCES = {"tex01600.tex", "tex03377.tex", "farmfence.tex", "fencerails.tex",
          "woodfencerails.tex", "fenceposts.tex"}


class _Markers:
    """Spatial index of rounded mesh points. All coordinates are in metres."""
    CELL = 48

    def __init__(self):
        self.cells = defaultdict(set)

    def add(self, vertices):
        for x,y,z,*_ in vertices:
            x,y,z = round(x),round(y),round(z)
            self.cells[x//self.CELL,z//self.CELL].add((x,y,z))

    def near(self, x, y, z, radius, elevation):
        if not self.cells:
            return False
        for i in range(floor((x-radius)/self.CELL),floor((x+radius)/self.CELL)+1):
            for j in range(floor((z-radius)/self.CELL),floor((z+radius)/self.CELL)+1):
                for a,b,c in self.cells.get((i,j),()):
                    if abs(y-b)<=elevation and (x-a)**2+(z-c)**2<=radius**2:
                        return True
        return False


class Fields:
    def __init__(self):
        self.pasture = _Markers()
        self.yards = _Markers()
        self.fences = _Markers()
        self.woods = _Markers()

    def observe(self, texture, surface, vertices, layer):
        if texture in LIVESTOCK or texture in CROPS or texture=="tex04033.tex":
            self.pasture.add(vertices)
        elif texture in BUILDINGS:
            self.yards.add(vertices)
        elif texture in FENCES:
            self.fences.add(vertices)
        elif layer in ("tree", "trunk", "forest"):
            self.woods.add(vertices)

    def clear_tree(self, stage, x, y, z, layer, surface, texture, slope):
        if texture in CROPS:
            return True
        if self.yards.near(x,y,z,18,8) or self.pasture.near(x,y,z,35,9):
            return True
        # A nearby barn or farm fence alone is insufficient on a steep hill
        # or on the leaf litter of an established stand.
        if slope > .32 or layer!="grass" or surface==21:
            return False
        if not (self.yards.near(x,y,z,75,15) or self.pasture.near(x,y,z,95,16)
                or self.fences.near(x,y,z,95,16)):
            return False
        # Leave a fringe around native treelines. This also keeps mature
        # hedgerows between neighbouring paddocks.
        return not self.woods.near(x,y,z,14,16)
