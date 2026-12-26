"""Regression walks for the two coasts. Simulate only the geometry of changes
made during play. Keep access through unopened gates a separate assertion.
"""
from copy import copy
import unittest
import numpy as np
from worlds import island, still_sea
from . import brick, block, settle, lake
from .checks import DIG
from .survey import Survey
from .terrain import SOLID


class CoastTests(Survey,unittest.TestCase):
    """Test progression, travel landings and clearance against the authored maps."""

    def test_island(self):
        """Only the wood is open on arrival. The three shafts and two doors
        can then be tested without cutting away their surrounding walls.
        """
        w = island.build()
        self.survey(w,island.VIEWS,[1,*range(20,32)],6)
        self.assertFalse(w.region.any())
        self.assertFalse(w.type[:,:,-1].any())
        g = self.walk(w)
        for m in w.marks:
            if m.kind in ("lamp","exit","mote"):
                self.assertEqual(g.at(m.x,m.y,m.z),m.kind!="exit" or m.name=="underwood",m.label)
        # Check the sightline from the house over the dry channel to the wood.
        x,y,z = np.linspace((120.5,39.62,143.5),(89.5,40.35,104.5),240).astype(int).T
        self.assertFalse(SOLID[w.type[x,z,y]].any(),"garden hides the clearing")
        self.assertFalse(g.at(120,52,112))
        for x,z in ((59,165),(166,66)):
            brick(w,(x-2,31,z-2),(x+2,31,z+2),"air")
        brick(w,(180,34,119),(181,37,121),"air")
        brick(w,(117,40,43),(119,44,43),"air")
        brick(w,(119,52,120),(121,56,120),"air")
        brick(w,(120,52,121),(120,52,121),"air")
        g = self.walk(w)
        self.assertTrue(g.at(118,75,113),"the room under the roof cannot be reached")
        rind, = (m for m in w.marks if m.kind=="exit" and m.name=="rind")
        self.assertEqual(w.type[120,112,74],block("loam"))
        self.assertFalse(w.type[120,112,75:88].any(),"something blocks the shoot")
        self.assertEqual(w.type[124,112,76],block("seed"))
        self.assertTrue(g.at(122,75,112),"cannot reach the pods in the window")
        # island_prepare adds the hanging ladder after the Hush. The stump under the roof
        # still needs a seed and all twelve blocks of root.
        for root, rope in ((True,False),(False,True),(True,True)):
            staged = copy(w)
            staged.type = w.type.copy()
            if root:
                brick(staged,(120,75,112),(120,75,112),"seed")
                brick(staged,(120,76,112),(120,87,112),"root")
            if rope:
                brick(staged,(120,88,112),(120,125,112),"ropework")
                for x in (119,121):
                    brick(staged,(x,89,112),(x,125,112),"beam")
                brick(staged,(121,88,112),(121,88,112),"lantern")
                brick(staged,(118,126,110),(122,126,114),"old_carved")
                brick(staged,(120,126,112),(120,126,112),"air")
            g = self.walk(staged)
            self.assertEqual(g.at(rind.x,rind.y,rind.z),root and rope,
                             f"wrong access to rind with root={root}, rope={rope}")
            if root and rope:
                self.destinations(staged,g,island.VIEWS)

    def test_little_tree(self):
        """What the garden asks for can be done: earth under the bud, room
        for a root between them, a pot by the way, and both in reach.
        """
        w = island.build()
        self.assertEqual(w.type[125,133,38],block("loam"))
        self.assertFalse(w.type[125,133,39:45].any(),"something is in the way of the root")
        self.assertEqual(w.type[125,133,45],block("star_out"))
        self.assertTrue(SOLID[w.type[122,136,38]])
        self.assertEqual(w.type[122,136,39],0,"no room for the pod")
        g = self.walk(w)
        self.assertTrue(g.at(121,38,137) and g.at(123,39,133),"the tree cannot be reached from the door")

    def test_runnel(self):
        """A source on the rock should reach the tide without escaping into
        the valley. Treat the static sea as a boundary of the preview.
        """
        w = island.build()
        sea = w.type == block("water")
        w.type[sea] = block("stone")
        w.type[111,124,39] = block("spring")
        settle(w)
        self.assertTrue((w._flow[:,:,30] & sea[:,:,29]).any(), "dry bed stops before the tide")
        self.assertFalse(w._flow[:,:123].any(), "water escapes north over the bank")
        self.assertTrue(w._flow[108:111,140,35].any(), "water misses the garden")

    def test_sea(self):
        """Try each spillway independently. The temporary curtains model the
        available swimming space, without predicting player placement or timing.
        """
        w = still_sea.build()
        self.survey(w,still_sea.VIEWS,range(1,11),11)
        self.guidance(w)
        # The stair and lamp share an enclosure. Neither the raft nor a
        # climbable rail should offer a way to leave with the dam whole.
        closed = self.walk(w)
        self.assertTrue(closed.at(124,46,197),"lamp arrival outside the rail")
        self.assertTrue(closed.at(120,46,194),"cannot approach the chalk")
        self.assertFalse(closed.at(120,45,187),"can leave without opening the dam")
        self.assertFalse(closed.at(78,45,181),"can swim round the stop")
        brick(w,(118,46,193),(122,48,193),"air")
        w.type[[118,122],193,45] = block("water")
        g = self.walk(w)
        for m in w.marks:
            if m.kind=="exit":
                self.assertEqual(g.at(m.x,m.y,m.z),m.name=="island",m.label)
            if m.kind=="lamp":
                self.assertEqual(g.at(m.x,m.y,m.z),m.params[0] not in (8,9),m.label)
        # The abutments used to bury the middle treads while the whole
        # staircase still looked connected to a search from either end.
        for side in (-1,1):
            for i in range(7):
                z = 130+side*(5+i)
                self.assertTrue(SOLID[w.type[183:187,z,44+i]].all(),(side,i))
                self.assertFalse(w.type[183:187,z,45+i:48+i].any(),(side,i))
                self.assertTrue(g.at(184,45+i,z),(side,i))
                self.assertTrue(SOLID[w.type[187:189,z,45:47+i]].all(),"gap behind stairs")
            end = 130+14*side
            self.assertTrue(SOLID[w.type[181:187,end,51:53]].all(),"missing end rail")
            self.assertTrue(SOLID[w.type[181:189,end+4*side,44:52]].all(),"pocket below stair")
            self.assertTrue(g.at(184,51,end-side),"blocked landing")
            self.assertTrue((w.type[182,130+9*side,51:57]==block("ropework")).all(),side)
            self.assertTrue(g.at(182,57,130+8*side),side)
            z = 130+9*side
            self.assertFalse(SOLID[w.type[183,z,51:57]].any(),"rope faces a lintel")
            self.assertTrue(g.at(184,57,z),"no step off the net")
        self.assertTrue(SOLID[w.type[187:205,132,98]].all(),"slot next to the channel")
        self.assertTrue((w.type[[120,124],129,37]==block("old_window")).all())
        self.assertTrue((w.type[122,129,6:38]==block("ropework")).all())
        self.assertFalse(SOLID[w.type[120:124,128:130,38:41]].any(),"rope exit obstructed")
        self.assertFalse(g.at(120,40,132),"the unpowered sluice admits swimmers")
        self.assertFalse(g.at(60,45,121),"the wheel cache starts open")
        self.assertTrue((w.type[179:181,121:123,101]==block("spring")).all())
        self.assertFalse(w.type[179:181,138:140,101].any())
        for z in (121,138):
            staged = copy(w)
            staged.type = w.type.copy()
            lane = staged.type[179:181,z:z+2,45:101]
            self.assertFalse(lane.any(),f"blocked spill face at z={z}")
            lane[:] = block("fall")
            brick(staged,(52,56,197),(56,60,198),"air")
            brick(staged,(192,8,171),(194,11,171),"water")
            brick(staged,(118,38,135),(122,42,135),"water")
            brick(staged,(60,45,124),(60,46,124),"air")
            g = self.walk(staged)
            # No exit into the two blind shelves of the last rise.
            self.assertTrue((staged.type[181,z:z+2,85:98]==block("wired_glass")).all())
            for h in (87,93):
                self.assertTrue(g.at(180,h,z),"upper water lift interrupted")
                self.assertFalse(g.at(181,h,z) or g.at(181,h,z+1),"false summit")
            for h in (*range(45,85,6),99):
                self.assertTrue(g.at(181,h,z) or g.at(181,h,z+1),f"missing landing at {h,z}")
            self.assertTrue(g.at(184,100,123 if z==121 else 137),"no path up to pool")
            self.assertEqual(w.type[184,z,99],block("spring"))
            self.destinations(staged,g,still_sea.VIEWS)
        # Look up through the central notch to the crystal and dry channel.
        for end in ((199.5,92.5,130.5),(194.5,97.9,130.5)):
            x,y,z = np.linspace((187.5,70.62,130.5),end,200).astype(int).T
            self.assertTrue(np.isin(w.type[x,z,y],(0,block("crystal_blue"))).all(),end)

    def test_street(self):
        """Every procession starts at its source and stays just submerged.
        The runtime walks consecutive marks until the number changes.
        """
        w = still_sea.build()
        # From a level stroke at pick range both first lights and the
        # socket on the tower must clear the dam and the end of the deck.
        for end in ((117.5,44.13,177.5),(123.5,44.13,177.5),(114.5,55.5,134.1),(120.5,86,121)):
            x,y,z = np.linspace((120.5,47.62,198.5),end,600).astype(int).T
            ray = w.type[x,z,y]
            self.assertFalse((SOLID[ray] & (z>=186) & (ray!=block("chalk"))).any(),end)
        for n,start,end in ((21,(117,177),(117,54)),(22,(133,47),(174,124))):
            ids = [i for i,m in enumerate(w.marks) if m.kind=="signal" and m.params[0]==n]
            self.assertEqual(ids,list(range(ids[0],ids[-1]+1)),n)
            posts = [(int(w.marks[i].x),int(w.marks[i].z)) for i in ids]
            self.assertEqual((posts[0],posts[-1]),(start,end))
            self.assertEqual(len(set(posts)),len(posts),"road doubles back on itself")
            for x,z in posts:
                self.assertEqual(w.type[x,z,41],block("old_carved"),(x,z))
                self.assertTrue((w.type[x,z,42:44]==block("water")).all(),(x,z))
                self.assertFalse(w.type[x,z,44],(x,z))

    def test_quays(self):
        """Check the actual central tread from the water up on each side,
        including the tower dock. There must be room for a standing player.
        """
        t = still_sea.build().type
        stairs = [(104,44,126,-1,0),(112,44,138,0,1)]
        for side in (-1,1):
            stairs.extend([(120+side*4,45,188,side,0),(120+side*6,45,200,side,0)])
        for x,h,z,dx,dz in stairs:
            for y in range(h,40,-1):
                self.assertEqual(t[x,z,y],block("planks"),(x,y,z))
                self.assertFalse(SOLID[t[x,z,y+1:y+3]].any(),(x,y,z))
                x,z = x+dx,z+dz
        self.assertFalse((t[125:132,195:198,44:47]==block("float")).any())
        self.assertTrue((t[128:132,195,44]==block("log")).all())
        self.assertTrue(SOLID[t[181:189,129:132,56]].all(),"a hole by the root on the shelf")
        self.assertFalse((t[201:205,124:136,69]==block("spring")).any(),"false gallery spout")

    def test_crossing(self):
        """Both approaches from the sea have a rising tread. Each arrival
        faces the same crack and either side can open it with one cut.
        """
        from worlds import underwood
        sea = still_sea.build()
        for side in (-1,1):
            for j in range(2,7):
                z = 193+side*j
                y = 49-j
                self.assertTrue(SOLID[sea.type[62,z,y]],(z,y))
                self.assertFalse(SOLID[sea.type[62,z,y+1:y+4]].any(),(z,y))
        for w,name,x,y,z,yaw in ((sea,"underwood",54,56,197,-90),
                                 (underwood.build(),"still_sea",69,49,28,90)):
            door, = (m for m in w.marks if m.kind=="exit" and m.name==name)
            self.assertEqual(door.yaw,yaw,door.label)
            outside = z + (1 if yaw>0 else -1)
            lane = w.type[x,min(int(door.z),outside):max(int(door.z),outside)+1,y:y+3]
            self.assertFalse(SOLID[lane[:,1]].any(),door.label)
            for height in (0,2):
                self.assertEqual(w.type[x,z,y+height],block("planks"))
                self.assertEqual(SOLID[lane[:,height]].sum(),1,door.label)

    def test_nets(self):
        """Every surface approach must meet a climbable face, even off centre."""
        w = still_sea.build()
        for x,z in ((57,151),(64,139),(75,202)):
            porch = w.type[x:x+3,z-4:z-1,47:51]
            self.assertFalse(porch.any(),f"north net traps a climber under the eaves at {x,z}")
            rim = w.type[x-5:x+6,z-5:z+7,42:47]
            for face in (rim[0],rim[-1],rim[:,0],rim[:,-1]):
                self.assertTrue((face==block("ropework")).all(),(x,z))
        self.assertTrue(SOLID[w.type[117:120,136:141,44]].all(),"unsafe walk beside the skylight")
        self.assertFalse(w.type[120:122,136:138,44].any(),"the dive should stay open")
        dive, = (m for m in w.marks if m.kind=="signal" and m.params[0]==84)
        self.assertEqual((dive.x,dive.y+1,dive.z),(120.5,40.5,136.5))
        self.assertTrue((w.type[120,136,40:44]==block("water")).all(),"guide stops above the inlet")
        self.assertTrue((w.type[119:122,122,10]==block("old_window")).all(),"missing drain panes")

    def test_well(self):
        """Dig out every removable material, even below the foundation.
        An escape by one cell is already a breach, without needing headroom.
        """
        w = still_sea.build()
        shell = np.isin(DIG[w.type[93:148,93:148,:46]],("hard","shell"))
        # Turn the rest of the pick's reach into air. Let lake report
        # the first point where a tunnel could penetrate the lining.
        w.type.fill(0)
        w.type[93:148,93:148,:46][shell] = block("iron")
        self.assertIsNone(lake(w,(120,10,120),46,(93,93,147,147)),
                          "the second pick opens a tunnel into the well")
        brick(w,(118,38,135),(122,42,135),"air")
        self.assertIsNotNone(lake(w,(120,10,120),46,(93,93,147,147)),
                             "opening the lock still leaves an inner wall")

    def test_waterworks(self):
        """Isolate the high channels from standing sea water. A blocked or
        broken channel must not work. A repaired one must wet the star.
        """
        w = still_sea.build()
        for m in w.marks:
            x,y,z = map(int,(m.x,m.y,m.z))
            if m.kind=="sun":
                self.assertEqual(w.region[x,z],m.params[0],m.label)
                self.assertEqual(w.type[x,z,y],block("star"))
            if m.kind=="signal" and 11<=m.params[0]<=13:
                plug = w.type[x-1:x+2,z-1:z+2]
                self.assertTrue((plug[:,:,y]==block("chalk")).all(),m.label)
                self.assertFalse(plug[:,:,y-1].any(),m.label)
        self.assertEqual(w.type[120,45,35],block("chalk"))
        self.assertEqual(w.type[120,44,34],block("brass"))
        self.assertTrue((w.type[[119,121],45,34]==block("tidestone")).all())
        self.assertTrue((w.type[[118,122],45,34]==block("glass")).all())
        self.assertEqual(w.type[120,45,36],block("water"))
        self.assertFalse(w.type[120,45,29:35].any(),"central spout is blocked")
        w.type[:,:,:45] = block("slate")
        for z in (121,138):
            w.type[179:181,z:z+2,101] = block("spring")
        settle(w)
        self.assertEqual(w.type[193,130,99],block("water"))
        self.assertEqual(w.type[194,130,99],block("chalk"))
        self.assertFalse(w.type[195:200,130,99].any(),"water passes the cliff stop")
        self.assertEqual(w.type[200,130,95],0)
        w.type[86,120,58] = block("spring")
        w.type[194,130,99] = 0
        settle(w)
        self.assertEqual(w.type[60,120,51],0)
        self.assertTrue((w.type[118:123,193,46:49]==block("chalk")).all())
        self.assertTrue((w.type[[118,122],193,45]==block("chalk")).all())
        self.assertTrue((w.type[[117,123],193,45]==block("spring")).all())
        self.assertFalse(w.type[[118,122],189:193,45].any(),"water reaches the star early")
        self.assertFalse(w.type[[118,122],194:196,45].any(),"spray gutter starts full")
        brick(w,(118,46,193),(122,48,193),"air")
        w.type[[118,122],193,45] = 0
        self.assertIn(w.type[200,130,95],(block("water"),block("fall")))
        w.type[71,119:121,55] = 0
        settle(w)
        self.assertEqual(w.type[60,120,51],0)
        self.assertTrue((w.type[[118,122],189:196,45]==block("water")).all())
        self.assertFalse(w.type[119:122,189:198,46:48].any(),"water crosses the walk")
        self.assertTrue((w.type[119:122,189:198,45]==block("planks")).all())
        w.type[63:66,118:122,53] = block("tidestone")
        settle(w)
        self.assertIn(w.type[60,120,51],(block("water"),block("fall")))

    def test_air_and_dives(self):
        """Retain a four-wide flooded gate and cellar and a breathable space
        above every opening in the upper floor of a house.
        """
        w = still_sea.build()
        for passage in (w.type[90:96,185:189,40:43],w.type[112:116,51:61,17:21],
                        w.type[112:116,51:54,17:24],w.type[109:113,136:149,19:23]):
            self.assertTrue((passage==block("water")).all(),"obstruction across a dive")
        for x,z in ((94,83),(93,66),(96,48),(133,81),(134,67),(148,56),(149,39),(151,78)):
            self.assertFalse(w.type[x-2:x+1,z+1:z+4,31:33].any(),f"lost air pocket at {x,z}")
            self.assertTrue((w.type[x-2:x+1,z+1:z+4,28:31]==block("water")).all())
