"""Check the authored routes in stages. Only temporary copies receive roots
and an open shutter, so walking tests cannot accidentally change the map.
"""
from copy import copy
import unittest

import numpy as np

from worlds.underwood import build
from worlds.underwood.caps import EAST, KING, WEST
from worlds.underwood.places import VIEWS
from . import block, brick, routes
from .checks import CLEAR, DIG
from .terrain import ALL, SOLID, shift


class UnderwoodTests(unittest.TestCase):
    """Keep the three climbs, the hidden paths and their return routes playable."""

    @classmethod
    def setUpClass(cls):
        """Share the static survey between the different stages of the walk."""
        cls.world = build()

    def walk(self, w):
        """A drop on any accessible side path must have a way back."""
        g = routes(w)
        trapped = g.positions[g.reachable & ~g.returns]
        self.assertEqual(len(trapped), 0, f"no return from {trapped[:5]}")
        return g

    def test_feeders(self):
        """One, two and four lengths of twelve must make face contact with
        a hanging strand near the corresponding sun, with no premature contact.
        """
        w = self.world
        suns = {m.params[0]: m for m in w.marks if m.kind == "sun"}
        self.assertEqual(set(suns), {1, 2, 3})
        for region, bottom, lengths in [(1,51,1), (2,65,2), (3,45,4)]:
            m = suns[region]
            x, y, z = map(int, (m.x, m.y, m.z))
            self.assertEqual(w.region[x,z], region)
            self.assertEqual(w.type[x,z,y], block("star"))
            self.assertEqual(w.type[x,z,bottom-1], block("loam"))
            self.assertEqual((w.type[x-1:x+2,z-1:z+2,bottom-1] == block("deadwood")).sum(), 8, f"no stump under {m.label}")
            beside = w.type[[x-1,x+1,x,x], [z,z,z-1,z+1], bottom]
            self.assertFalse(beside.any(), f"a wall beside the earth under {m.label} would turn the shoot")
            self.assertFalse(w.type[x,z,bottom:y].any(), f"obstruction under {m.label}")
            cells = w.type[[x-1,x+1,x,x], [z,z,z-1,z+1], bottom:y]
            contact = np.isin(cells, [block("deadwood"), block("crystal_green"), block("star")])
            heights = np.flatnonzero(contact.any(axis=0)) + bottom
            heights = heights[(heights-y)**2 + 1 <= 8**2]
            self.assertTrue(len(heights), f"nothing to touch beside {m.label}")
            self.assertEqual((heights[0]-bottom)//12+1, lengths, m.label)

    def cross(self, w, chain):
        """Plant each span between the last block of its spur and the next lip."""
        for a,b in zip(chain, chain[1:]+[KING]):
            x,z,y,r,_ = a
            dx,dz = np.sign([b[0]-x,b[1]-z])
            self.assertEqual(abs(dx)+abs(dz), 1)
            self.assertIn(b[2]-y, range(1,8))
            distance = abs(b[0]-x)+abs(b[1]-z)
            steps = np.arange(r+1,distance-b[3])
            self.assertIn(len(steps), range(6,12))
            self.assertTrue(SOLID[w.type[x+dx*r,z+dz*r,y]], f"missing spur at {a}")
            self.assertFalse(w.type[x+dx*steps,z+dz*steps,y].any(), f"blocked span from {a}")
            w.type[x+dx*steps,z+dz*steps,y] = block("root")
        self.assertTrue(self.walk(w).at(62,65,60), f"no climb from {chain[0]}")

    def test_walk(self):
        """First the gap, then the wall, then either canopy climb and the shaft."""
        w = copy(self.world)
        w.type = w.type.copy()
        seeds = [(m.x,m.y,m.z,m.params[0]) for m in w.marks if m.kind == "seed"]
        self.assertEqual(seeds, [(54,57,189,0)])
        self.assertEqual(w.type[54,189,57], block("seed"))
        self.assertFalse(w.type[55:64,189,50:58].any())
        self.assertTrue(SOLID[w.type[55:64,189,49]].all())
        self.assertFalse(self.walk(w).at(66,58,189))
        brick(w,(55,57,189),(63,57,189),"root")
        g = self.walk(w)
        self.assertTrue(g.at(66,58,189))
        self.assertFalse(g.at(90,50,168))
        brick(w,(74,58,180),(74,70,180),"root")
        g = self.walk(w)
        lamps = [m for m in w.marks if m.kind == "lamp"]
        self.assertEqual([m.params[0] for m in lamps if g.at(m.x,m.y,m.z)], [1,2,3,4,5,7,8,9,10])
        for step in ((64,27,68),(65,28,65),(59,32,64),(57,36,58),
                     (62,40,55),(67,46,61),(63,50,66),(58,53,64),
                     (57,56,60),(62,61,55),(65,65,60)):
            self.assertTrue(g.at(*step), f"missing bracket landing at {step}")
        # Interrupt the spiral on the test copy. Otherwise both old bridge
        # checks can succeed even if neither span leads to the summit.
        bend = w.type[54:71,52:70,42:48]
        bend[np.isin(bend, [block("cap_pale"),block("cap_blue"),block("glowcap")])] = 0
        self.assertFalse(self.walk(w).at(62,65,60), "an unplanted span reaches the crown")
        garden = w.type.copy()
        self.cross(w, WEST)
        w.type = garden
        self.cross(w, EAST)
        self.assertTrue((w.type[119:122,125,28:33] == block("old_carved")).all())
        brick(w,(119,28,125),(121,32,125),"air")
        for x,h,end in [(121,28,40),(119,37,49),(121,46,58),(119,55,67),(121,64,71)]:
            self.assertFalse(w.type[x,120,h:end+1].any(), f"obstruction at lift {x,h}")
            brick(w,(x,h,120),(x,end,120),"root")
        g = self.walk(w)
        # The eleventh mote is behind glass seen on the first landing.
        # Until pick three even a tunnel behind the case meets hard metal.
        self.assertFalse(g.at(50,58,196))
        box = DIG[w.type[48:54,193:199,57:63]]
        for side in (box[0],box[-1],box[:,0],box[:,-1],box[:,:,0],box[:,:,-1]):
            self.assertTrue((side=="hard").all(),"soft spot in the iron case")
        self.assertEqual(w.type[50,193,59],block("wired_glass"))
        brick(w,(50,58,193),(50,59,193),"air")
        g = self.walk(w)
        for kind, count in (("lamp",11), ("mote",11), ("flower",7)):
            marks = [m for m in w.marks if m.kind == kind]
            self.assertEqual(sorted(m.params[0] for m in marks), list(range(1,count+1)))
            for m in marks:
                self.assertTrue(g.at(m.x,m.y,m.z), m.label)
        for m in lamps:
            x,y,z = map(int, (m.x,m.y,m.z))
            self.assertFalse(w.type[x,z,y:y+3].any(), f"post intersects scenery at {m.label}")
        for x,y,z,_,_ in VIEWS:
            self.assertTrue(g.at(x,y,z), f"invalid camera at {x,y,z}")

    def test_spiral(self):
        """Keep a fruit on every third lip, space for eight renewing pods,
        and clear air at the light sources under the four breaks in the roof.
        """
        w = self.world
        t = w.type
        fans = t[54:71,52:70]
        for h in range(27,64,3):
            cap = fans[:,:,h] == block("cap_pale")
            self.assertTrue((cap & (fans[:,:,h+1] == block("glowcap"))).any(),
                            f"no glowcap on bracket at height {h}")
        signals = [m for m in w.marks if m.kind == "signal"]
        self.assertTrue(any(m.params[0] == 20 and (m.x,m.y,m.z) == (62,50,69)
                            for m in signals), "bracket has no renewing seed tray")
        self.assertTrue((t[61:65,68:70,49] == block("cap_blue")).all())
        self.assertFalse(t[61:65,68:70,50:53].any(), "obstructed pod bed")
        gaps = [m for m in signals if m.params[0] == 24]
        self.assertEqual(len(gaps), 4)
        for m in gaps:
            x,y,z = map(int, (m.x,m.y,m.z))
            self.assertFalse(t[x,z,y:y+6].any(), f"buried light shaft at {x,y,z}")

    def test_return(self):
        """Lifting only the bars must join the yard to the stair without
        a planted root. The old catch bed was two blocks short of the sill.
        """
        w = copy(self.world)
        w.type = w.type.copy()
        brick(w,(55,57,189),(63,57,189),"root")
        self.assertTrue((w.type[80:87,176,58:63] == block("grating")).all())
        self.assertTrue(SOLID[w.type[80:82,171:179,57]].all(),"gap under return bridge")
        brick(w,(80,58,176),(86,62,176),"air")
        self.assertFalse(SOLID[w.type[80:82,171:179,58:61]].any(),"blocked return")
        g = self.walk(w)
        self.assertTrue(g.at(80,58,169),"cannot step onto the traverse from the yard")
        self.assertTrue(g.at(90,50,168),"no return to the glasshouse")

    def test_landings(self):
        """A climb needs headroom all the way through a cap or roof. Check
        the entry side directly since the walk graph can find other routes.
        """
        t = self.world.type
        for x,z,foot,lip in ((52,110,26,35),(69,114,26,35),(80,157,50,63)):
            self.assertFalse(t[x,z,foot:lip+2].any(), f"blocked climb at {x,z}")
        for x in (74,86):
            self.assertTrue((t[x,203,32:69] == block("oldroot")).all())
            self.assertFalse(t[x,204,32:71].any(), f"blocked handhold at {x,204}")
            self.assertFalse(t[x,204:207,32:34].any(), f"closed gallery at {x,204}")
            self.assertTrue(SOLID[t[x,200,67:71]].all(), f"unprotected shed roof at {x,200}")
        for z in (158,168):
            self.assertFalse(t[103,z-1:z+2,50:52].any(), f"narrow east landing at {103,z}")
        for x in (93,101):
            self.assertFalse(t[x-1:x+2,176,50:52].any(), f"narrow south landing at {x,176}")

    def test_silo(self):
        """Try both approaches, then the breach and the planted shaft in turn."""
        w = copy(self.world)
        w.type = w.type.copy()
        brick(w,(55,57,189),(63,57,189),"root")
        brick(w,(74,58,180),(74,70,180),"root")
        g = self.walk(w)
        for x in (176,190):
            self.assertTrue(g.at(x,44,126), f"blocked approach at x={x}")
        self.assertTrue(g.at(183,84,131), "no exterior climb")
        self.assertFalse(g.at(183,45,126), "can enter before the breach")
        for x in (177,188):
            self.assertTrue((w.type[x:x+2,126,45] == block("old_brick")).all())
            brick(w,(x,44,125),(x+1,47,127),"air")
        self.assertTrue(self.walk(w).at(183,45,126), "breach misses the plinth")
        brick(w,(183,45,126),(183,92,126),"root")
        g = self.walk(w)
        for y,z in ((56,128),(67,124),(78,128)):
            self.assertTrue(g.at(183,y,z), f"ledge out of reach at y={y}")

    def test_support(self):
        """Every solid must be joined by faces to the rind above or below."""
        t = self.world.type
        solid = SOLID[t]
        clear = CLEAR[t] & (t != 0)
        for mask in (solid, clear, ~clear & (t != 0)):
            runs = (mask & ~shift(mask, 2, 1)).sum(axis=2)
            self.assertLessEqual(runs.max(), 7, f"overfull columns at {np.argwhere(runs > 7)[:4]}")
        # Start at both ends of every column, then trace only the overhangs.
        fixed = np.logical_and.accumulate(solid,axis=2)
        fixed |= np.logical_and.accumulate(solid[:,:,::-1],axis=2)[:,:,::-1]
        fixed, solid = np.pad(fixed,1), np.pad(solid,1)
        near = np.zeros_like(fixed)
        for axis,step in ALL:
            near |= shift(fixed,axis,step)
        front = np.flatnonzero(near & solid & ~fixed)
        # The guard band is empty. Offsets in a flat bool array stay in bounds.
        offsets = np.array([step*fixed.strides[axis] for axis,step in ALL])
        while front.size:
            fixed.ravel()[front] = True
            candidates = (front[:,None]+offsets).ravel()
            front = np.unique(candidates[solid.ravel()[candidates] & ~fixed.ravel()[candidates]])
        loose = np.argwhere(solid & ~fixed)-1
        self.assertEqual(len(loose), 0, f"detached scenery at x,z,y {loose[:5]}")
