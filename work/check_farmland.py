"""Run with python work/check_farmland.py [path/to/Data]."""
from pathlib import Path
import sys
import unittest

from farmland import Fields
from woods import RECORD


class FarmTests(unittest.TestCase):
    def setUp(self):
        self.farm = Fields()
        self.farm.observe("tex01600.tex",19,[(-52,10,75)],None)

    def test_pasture_and_woodland(self):
        root = ("scottish1",-15,13,72,"grass",8,"tex01969.tex")
        self.assertTrue(self.farm.clear_tree(*root,.07))
        self.assertFalse(self.farm.clear_tree(*root,.60))
        self.assertFalse(self.farm.clear_tree("scottish1",-15,-38,72,"grass",8,"tex01969.tex",.07))
        self.assertFalse(self.farm.clear_tree("scottish1",-15,13,72,"grass",21,"tex01969.tex",.07))
        self.farm.observe("tree_a.tex",14,[(-7,12,70)],"tree")
        self.assertFalse(self.farm.clear_tree(*root,.07))

    def test_field_and_building(self):
        self.assertTrue(self.farm.clear_tree("kenya2",420,2,350,"grass",8,"tea tileable.tex",.1))
        root = ("manx1",405,2,350,"dirt",7,"tex01977.tex",.15)
        self.assertFalse(self.farm.clear_tree(*root))
        self.farm.observe("tex20035.tex",14,[(400,1,349)],None)
        self.assertTrue(self.farm.clear_tree(*root))

    def test_stock_and_unrelated_rail(self):
        root = ("manx2",52,0,-13,"grass",8,"tex04325.tex",.12)
        self.farm.observe("tex02368.tex",19,[(60,1,-20)],None)
        self.assertFalse(self.farm.clear_tree(*root))
        self.farm.observe("cow.tex",14,[(60,1,-20)],None)
        self.assertTrue(self.farm.clear_tree(*root))


def check_data(folder):
    # Pre-filter tree coordinates on the original course meshes. Test both a
    # cleared planting site and a retained one to catch accidental deforestation.
    probes = {
        6: ((1459.379,902.615),(-1389.798,421.801)),       # Kenyan tea
        8: ((-479.797,-428.315),(1061.677,-598.242)),      # crop field
        10: ((-2832.462,1477.0),(-1971.401,653.403)),      # livestock
        13: ((-799.111,57.999),(-516.364,-1668.782)),
        14: ((191.413,213.558),(-118.416,-1684.307)),
        15: ((-359.698,253.479),(-330.83,-440.471)),
        16: ((-63.363,-352.591),(-331.444,139.72)),
        22: ((-771.559,160.122),(-693.548,201.181)),
    }
    for n,(clear,keep) in probes.items():
        raw = (folder/f"{n:02d}.woods").read_bytes()
        trees = {(round(x,3),round(z,3)) for x,y,z,*_,k in RECORD.iter_unpack(raw[4:]) if k<6}
        if clear in trees or keep not in trees:
            raise ValueError(f"Unexpected farm or woodland placement on course {n}")
    print("Farm and woodland placement checks passed.")


if __name__ == "__main__":
    if len(sys.argv)==2:
        check_data(Path(sys.argv.pop())/"RCX-Grass")
    unittest.main()
