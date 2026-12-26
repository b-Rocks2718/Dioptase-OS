"""What is to be touched in the worlds must be seen, so none of it may stand
inside of a block.
"""
import importlib
import unittest
from .terrain import SOLID

WORLDS = ("island","underwood","still_sea","drift","works","hush","ember","nursery","obsidian","rind")
# So many cells over its mark each of them needs for itself.
TALL = {"lamp": 3, "shard": 2, "mote": 1, "keepsake": 1, "flower": 1}


class OpenTests(unittest.TestCase):
    """Holds for every world, whoever has made it."""

    def test_nothing_is_walled_in(self):
        """A lamp of the Drift had stood in the foot of an arch of bone."""
        for name in WORLDS:
            w = importlib.import_module("worlds."+name).build()
            for m in w.marks:
                if m.kind in TALL:
                    x,y,z = int(m.x),int(m.y),int(m.z)
                    self.assertFalse(SOLID[w.type[x,z,y:y+TALL[m.kind]]].any(),f"{name}: {m.label} at {x,y,z}")


if __name__ == "__main__":
    unittest.main()
