"""Run with python work/check_shoreline.py [path/to/Data]."""
from pathlib import Path
import sys
import unittest

from georgia import lake
from shoreline import Shore, water_surface
from woods import RECORD


class ShoreTests(unittest.TestCase):
    def setUp(self):
        self.shore = Shore()
        # A sloping river crosses several cells, with Y=2 at x=0.
        self.shore.add((-80,0,0), (80,4,0), (0,2,-20))

    def test_water_materials(self):
        for name,surface in (("convayor1.tan",14), ("riverbed.tex",7),
                             ("temproadb.tex",6), ("arc_sea ice 02.tex",1)):
            self.assertFalse(water_surface(name,surface))
        for name,surface in (("lake0005.tan",6), ("lake0000.tex",15),
                             ("lake0000.tan",18), ("usa_wateranim a 01.tex",6)):
            self.assertTrue(water_surface(name,surface))

    def test_height_and_distance(self):
        self.assertEqual(self.shore.nearest(0,-1,8), (8,3))
        self.assertEqual(self.shore.nearest(-40,0,9), (9,1))
        clear = self.shore.clear_tree
        self.assertTrue(clear("kenya3",0,-1,28,"sand",9,"sand.tex"))
        self.assertFalse(clear("kenya3",0,-1,55,"sand",9,"sand.tex"))
        self.assertFalse(clear("usa3",0,-60,8,"sand",7,"tex08535.tex"))
        self.assertFalse(clear("arctic2",0,1,7,"snow",12,"snow.tex"))
        self.assertFalse(Shore().clear_tree("kenya1",0,0,1,"sand",9,"sand.tex"))

    def test_mixed_beach_materials(self):
        clear = self.shore.clear_tree
        self.assertTrue(clear("welsh3",0,1,27,"grass",15,"tex01588.tex"))
        self.assertFalse(clear("welsh3",0,1,27,"grass",15,"tex01570.tex"))
        self.assertTrue(clear("welsh2",0,1,93,"dirt",7,"tex01333.tex"))
        self.assertTrue(clear("manx3",0,-8,310,"dirt",7,"tex02288.tex"))
        self.assertFalse(clear("manx3",0,-63,310,"dirt",7,"tex02288.tex"))


def check_data(folder):
    # Known tree roots on the old beaches, including the wide ends of the
    # Manx and Welsh shores. Keep this independent of the generator's labels.
    probes = {7:(515.994,-459.057), 11:(535.997,-1356.940), 19:(-150.988,-860.621),
              22:(-464.701,-1419.826), 23:(88.573,-1999.077)}
    for stage,(px,pz) in probes.items():
        raw = (folder/f"{stage:02d}.woods").read_bytes()
        if any(k<6 and (x-px)**2+(z-pz)**2<1 for x,y,z,*_,k in RECORD.iter_unpack(raw[4:])):
            raise ValueError(f"Tree returned to shoreline on stage {stage}")
    if (folder/"26.woods").exists():
        for x,y,z,*_,k in RECORD.iter_unpack((folder/"26.woods").read_bytes()[4:]):
            if k<6 and lake.beach(-x,y,z):
                raise ValueError("Tree on the Turtle Lake beach")
    print("Shoreline placement probes passed.")


if __name__ == "__main__":
    if len(sys.argv)==2:
        check_data(Path(sys.argv.pop())/"RCX-Grass")
    unittest.main()
