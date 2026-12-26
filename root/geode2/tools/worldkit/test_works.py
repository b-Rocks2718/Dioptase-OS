"""Check the shipped circuits in place, independently of game timing. Both
repairs and bypasses must work with the actual surrounding metal in place.
"""
from copy import copy
import unittest
import numpy as np
from .checks import DIG
from .terrain import SOLID
from worlds import works
from . import block, brick, routes, lake
from .circuit import Circuit
from .survey import Survey


class WorksTests(Survey,unittest.TestCase):
    """Start each experiment with an untouched copy of the same factory."""

    @classmethod
    def setUpClass(cls):
        """Keep the expensive natural cave shared and read-only."""
        cls.w = works.build()

    def test_yard(self):
        """A visible splice or a detour across the front lip. Gates have return controls."""
        for bypass in (False,True):
            c = Circuit(self.w)
            self.assertFalse(c.step())
            self.assertNotIn((110,31,203),c.on)
            if bypass:
                for x in (113,114,115):
                    self.assertEqual(c.get((x,31,204)),"air")
                    c.put((x,31,204),"wire")
                for p in ((103,31,192),(94,30,180),(99,39,169)):
                    c.toggle(p)
            else:
                c.put((116,31,205),"air")
                c.put((114,31,203),"wire")
                c.put((93,30,185),"crate")
                c.toggle((96,39,171))
            self.assertEqual(c.step(None if bypass else (104,30,196)),{41})
            self.assertIn((110,31,203),c.on)
            for p in ((104,30,193),(93,30,181),(97,39,170)):
                self.assertIn(p,c.open)
            self.assertNotIn((74,39,164),c.open)
            if bypass:
                c.put((80,40,166),"switch_on")
            else:
                for x in (84,89,94):
                    c.put((x,39,166),"wire")
            self.assertEqual(c.step(),{41})
            self.assertIn((74,39,164),c.open)
            self.assertEqual(c.get((74,43,166)),"lamp_on")

    def test_approach(self):
        """A foot previews the shutter. A weight holds it while the player
        crosses. The loose wire must be sufficient for the first dawn.
        """
        c = Circuit(self.w)
        c.step((114,30,214))
        self.assertIn((114,30,210),c.open)
        c.step()
        self.assertNotIn((114,30,210),c.open)
        c.put((114,30,214),"crate")
        self.assertFalse(c.step())
        self.assertIn((114,30,210),c.open)
        self.assertEqual(c.get((116,31,205)),"wire")
        c.put((116,31,205),"air")
        c.put((114,31,203),"wire")
        self.assertEqual(c.step(),{41})
        self.assertEqual(c.get((110,31,203)),"lamp_on")

        self.assertIn((120,30,199),c.open)
        c.put((114,31,203),"air")
        c.step()
        self.assertNotIn((120,30,199),c.open)
        c.toggle((121,32,198))
        c.step()
        self.assertIn((120,30,199),c.open)

    def test_dock(self):
        """Give a miner both shutters, unlimited climbing blocks and every
        removable voxel. Even then a two-high body needs the dawn leaf open.
        """
        w = copy(self.w)
        hard = np.isin(DIG[w.type],("hard","shell"))
        hard[w.type==block("gate")] = False
        for dawn in (False,True):
            if dawn:
                hard[119:122,198,30:33] = False
            # Any connecting path for feet must also be clear at head height.
            w.type = np.where(hard | np.roll(hard,-1,axis=2),block("iron"),0).astype(np.uint8)
            leak = lake(w,(120,30,224),60,(104,196,131,232))
            if dawn:
                self.assertIsNotNone(leak,"no path after the first dawn")
            else:
                self.assertIsNone(leak,f"second pick escapes to {leak}")

    def outside(self,c):
        """Supply the normal dock solution for route tests in other shops."""
        c.put((114,30,214),"crate")
        c.put((114,31,203),"wire")
        self.assertIn(41,c.step())
        w = c.snapshot()
        brick(w,(119,30,198),(121,32,198),"air")
        return w

    def test_structure(self):
        """Even a player who digs from the side, below or over the roof
        needs the third pick. A local switch cannot lift a sun seal.
        """
        t = self.w.type
        for name in ("wire","rust","sootbrick","spark","grating","cable","dial"):
            self.assertIn(DIG[block(name)],("stone","old"),name)
        for name in ("gate","pipes","brass","gearwall","iron","concrete","wired_glass"):
            self.assertEqual(DIG[block(name)],"hard",name)
        self.assertEqual((t[106:130,194:203,29]==block("grating")).sum(),48)
        for x in (113,125):
            for z in (194,195,196,197,198,200,201,202):
                self.assertTrue((t[x:x+3,z,28]==block("lava")).all())
            self.assertTrue((t[x:x+3,199,28]==block("iron")).all())
        hard = np.isin(DIG[t[90:151,90:151,8:47]],("hard","shell"))
        for face in (hard[0],hard[-1],hard[:,0],hard[:,-1],hard[:,:,0]):
            self.assertTrue(face.all(),np.argwhere(~face)[:3].tolist())
        # A single display lamp crosses the roof. Its solid socket below
        # must close even the four horizontal approaches through that cell.
        roof = hard[:,:,-1]
        self.assertEqual(np.argwhere(~roof).tolist(),[[30,39]])
        self.assertTrue(hard[30,39,-2])
        self.assertTrue(hard[29:32,38:41,-2].all())
        c = Circuit(self.w)
        c.put((120,31,151),"switch_on")
        c.step()
        self.assertNotIn((120,31,150),c.open)

    def test_fork(self):
        """Keep the casting route on the near bank. The two shop fronts
        and the signs in the alleys must match their respective bezels.
        """
        posts = {m.params[0]:m for m in self.w.marks if m.kind=="lamp"}
        self.assertEqual(set(filter(None,posts[10].params[1:])),{4,9})
        self.assertEqual([posts[n].params[1] for n in (9,7)],[7,8])
        self.assertGreater(posts[9].z,146)
        self.assertGreater(posts[7].z,126)
        shard = next(m for m in self.w.marks if m.kind=="shard" and m.params[0]==9)
        self.assertGreaterEqual(shard.z-posts[10].z,6)
        for m in self.w.marks:
            if m.kind!="signal" or not 55<=m.params[0]<=59:
                continue
            j = m.params[0]-55
            x,y,z = map(int,(m.x,m.y,m.z))
            bezel = ("gearwall","dial","ember","dial","ember")[j]
            self.assertEqual(self.w.type[x,z,y],block("star_out"))
            self.assertEqual(self.w.type[x,z,y+2],block(bezel))

    def test_cables(self):
        """Every overhead return must reach the corresponding socket intact."""
        for i in range(3):
            line = [(m.x,m.y,m.z) for m in self.w.marks if m.kind=="signal" and m.params[0]==51+i]
            self.assertEqual(line[-1],(114+6*i,43,153))
            for a,b in zip(line,line[1:]):
                self.assertEqual(sum(x!=y for x,y in zip(a,b)),1,(a,b))
                x,y,z = np.linspace(a,b,int(max(abs(x-y) for x,y in zip(a,b)))+1,dtype=int).T
                self.assertTrue((self.w.type[x,z,y]==block("cable")).all(),(a,b))

    def test_clerks(self):
        """The clerks all turn the corners. Only one previews an office door."""
        c = Circuit(self.w)
        self.assertEqual(len(c.clerks),7)
        paths = [set() for _ in c.clerks]
        flashes = 0
        for _ in range(96):
            for path,(p,d) in zip(paths,c.clerks):
                path.add(p)
            c.step()
            on_plate = c.clerks[3][0]==(55,40,110)
            self.assertEqual((55,60,99) in c.open,on_plate)
            self.assertNotIn((50,60,99),c.open)
            self.assertNotIn((60,60,99),c.open)
            flashes += on_plate
            c.advance()
        self.assertEqual([len(path) for path in paths],[80,84,80,32,80,84,16])
        self.assertEqual(flashes,3)
        c = Circuit(self.w)
        c.put((33,30,102),"crate")
        c.advance()
        self.assertEqual(c.clerks[0][0],(33,30,100))

    def test_office(self):
        """Check all eight combinations, including the initially loaded
        inverter. Ordinary stone or timber must work as well as a crate.
        """
        for mask in range(8):
            c = Circuit(self.w)
            for i,weight in enumerate(("stone","planks","air")):
                if mask & (1<<i):
                    c.put((50+5*i,30+10*i,110),weight)
            for _ in range(3):
                self.assertNotIn(42,c.step())
            for i in range(3):
                x = 50+5*i
                on = bool(mask & (1<<i))
                self.assertEqual((x,61,100) in c.on,on)
                for z in range(90,100):
                    self.assertEqual((x,60,z) in c.open,on,(mask,x,z))
            self.assertEqual((60,49,109) in c.on,not bool(mask & 4))
            if mask in (3,5,6,7):
                g = self.walk(self.outside(c))
                self.assertEqual(g.at(74,60,95),mask==7,f"office access with mask {mask}")
        self.assertEqual(c.get((70,61,96)),"wire")
        c.put((70,61,96),"air")
        c.put((68,61,94),"wire")
        self.assertEqual(c.step(),{41,42})
        self.assertEqual(c.get((64,61,94)),"lamp_on")

    def test_drops(self):
        """No grille, glass or crystal can intercept the falling light."""
        for x,z,top,bottom in ((110,203,37,31),(55,118,73,29),(187,113,52,35)):
            self.assertFalse(self.w.type[x,z,bottom+1:top].any())
            self.assertNotEqual(self.w.type[x,z,bottom],0)

    def test_channel(self):
        """Both banks must offer a dry one-step landing, even by the drill.
        Flush crossings cannot leave a head trap below the grating.
        """
        t = self.w.type
        for x,z in np.argwhere(t[:,:,29]==block("lava")):
            if not (167<=x<=188 and 78<=z<=148):
                continue
            self.assertTrue(SOLID[t[x,z,28]],(x,z))
            # Follow the short axis of this reach to each of its banks.
            dx,dz = (1,0) if 181<=x<=185 else (0,1)
            for side in (-1,1):
                for distance in range(1,6):
                    a,b = x+dx*side*distance,z+dz*side*distance
                    if t[a,b,29]!=block("lava"):
                        break
                self.assertTrue(SOLID[t[a,b,29]],(x,z,a,b))
                self.assertFalse(SOLID[t[a,b,30:32]].any(),(x,z,a,b))

    def test_brake(self):
        """The high switch must be able to park the repaired clock for reload."""
        c = Circuit(self.w)
        brake = (173,36,113)
        c.toggle(brake)
        c.put((175,35,113),"wire")
        for _ in range(45):
            c.step()
            self.assertEqual(c.get((178,35,113)),"stone")
        c.toggle(brake)
        for _ in range(30):
            c.step()
            if ("push",(177,35,113)) in c.events:
                break
        self.assertIn(("push",(177,35,113)),c.events)
        c.toggle(brake)
        for _ in range(45):
            c.step()
            self.assertEqual(c.get((178,35,113)),"air")

    def test_foundry(self):
        """Use a repaired clock or hand pulses. Walk the result before
        installing the last wire, then check the side channel's stopper.
        """
        for manual in (False,True):
            c = Circuit(self.w)
            gap = (175,35,113)
            c.put(gap,"switch" if manual else "wire")
            c.step()
            self.assertNotIn(("push",(177,35,113)),c.events)
            for i in range(4):
                if i:
                    c.put((178,35,113),"stone")
                if manual:
                    c.toggle(gap)
                else:
                    # Wait for the first falling transition, then demand
                    # 29 clear ticks and one stroke per three seconds.
                    for _ in range(15 if not i else 28):
                        c.step()
                        self.assertNotIn(("push",(177,35,113)),c.events)
                        self.assertEqual(c.get((178,35,113)),"stone")
                c.step()
                self.assertIn(("push",(177,35,113)),c.events)
                if manual:
                    c.toggle(gap)
                c.step()
                self.assertEqual(c.get((178,35,113)),"air")
            self.assertTrue(routes(self.outside(c)).at(184,36,113))
            c.put(c.contacts[43],"wire")
            self.assertEqual(c.step(),{41,43})
            if manual:
                c.put((186,31,90),"air")
            else:
                c.toggle((186,32,96))
                for _ in range(10):
                    c.step()
                self.assertIn(("dig",(186,31,90)),c.events)
            self.assertEqual(c.get((186,31,90)),"air")

    def test_rail(self):
        """Six marked runs must cover the rail once, in three nearly equal
        sectors. A branch starts at the cap of its own cage and never jumps.
        """
        top = set()
        for i,(x,z) in enumerate(((100,104),(140,104),(120,144))):
            sector = set()
            for j in (60+2*i,61+2*i):
                route = [(m.x,m.y,m.z) for m in self.w.marks
                         if m.kind=="signal" and m.params[0]==j]
                self.assertEqual(route[0],(x,24,z))
                cells = []
                for a,b in zip(route,route[1:]):
                    self.assertEqual(sum(u!=v for u,v in zip(a,b)),1,(a,b))
                    n = int(max(abs(u-v) for u,v in zip(a,b)))
                    cells.extend(np.linspace(a,b,n+1,dtype=int)[:-1])
                cells.append(route[-1])
                self.assertLessEqual(len(cells),64,"hand cannot store this branch")
                for u,h,v in cells:
                    u,h,v = int(u),int(h),int(v)
                    self.assertEqual(self.w.type[u,v,h],block("cable_on"),(j,u,h,v))
                    if h==42:
                        sector.add((u,v))
            self.assertIn(len(sector),(53,54),i)
            self.assertTrue(top.isdisjoint(sector),"two cages feed the same rail cell")
            top.update(sector)
        self.assertEqual(top,{(x,z) for x in range(100,141) for z in range(100,141)
                              if x in (100,140) or z in (100,140)})

    def test_hall(self):
        """The tower repeats one score in viewing order on all four sides.
        The south pane and floor must match the automatic opening.
        """
        t = self.w.type
        marks = [(m.params[0],int(m.x),int(m.y),int(m.z)) for m in self.w.marks
                 if m.kind=="signal"]
        self.assertIn((81,114,31,203),marks)
        self.assertIn((82,68,61,94),marks)
        self.assertIn((43,187,36,113),marks)
        for n,x,y,z in marks:
            if n in (81,82,43):
                self.assertFalse(t[x,z,y],f"sun hint {n} misses the empty socket")
        for i in range(3):
            u,v = 114+6*i,125-6*i
            for x,z in ((u,129),(v,110),(110,u),(129,v)):
                self.assertIn((66+i,x,27,z),marks)
                for a,b in ((0,0),(0,1),(0,-1),(1,0),(-1,0)):
                    dx,dz = (0,a) if x in (110,129) else (a,0)
                    self.assertEqual(t[x+dx,z+dz,27+b],block("star_out"),(i,x,z,a,b))
        for face in (118,122):
            self.assertTrue((t[119:122,face,10:14]==block("glass")).all())
            self.assertTrue((t[face,119:122,10:14]==block("glass")).all())
        self.assertTrue((t[119:122,121:124,9]==block("old_tile")).all())
        self.assertTrue(SOLID[t[136:139,103:112,20]].all(),"inside edge of east bend")
        self.assertFalse(SOLID[t[136:139,103:112,21:23]].any(),"east bend headroom")

    def test_receiving(self):
        """The case starts under a clear hook and fits the single gap in
        the top row. The lanterns may flank a ladder but never cap its exit.
        """
        t = self.w.type
        self.assertEqual(t[120,145,30],block("crate"))
        self.assertFalse(t[120,145,31:38].any())
        self.assertTrue((t[123:126,145,30:32]==block("crate")).all())
        self.assertEqual(t[123:126,145,32].tolist(),[block("crate"),0,block("crate")])
        self.assertFalse(t[120:125,145,33:38].any())
        for x in (105,135):
            for z,front in ((106,107),(134,133)):
                self.assertEqual(t[x,front,11],block("old_window"),(x,front))
                self.assertFalse(t[x,front,12:20].any(),(x,front))
                self.assertTrue((t[x,z,12:22]==block("ropework")).all())
                self.assertFalse(t[x,z,22:25].any())
        self.assertTrue((t[149,116,12:30]==block("ropework")).all())
        self.assertFalse(t[148,116,12:32].any(),"east return rope blocked")
        self.assertFalse(t[195,115,30:70].any(),"no exit at the crane head")

    def test_factory(self):
        """Check the closed rooms, three engine entrances and all landings."""
        self.survey(self.w,works.VIEWS,range(1,11),10)
        self.guidance(self.w)
        c = Circuit(self.w)
        for i in range(32):
            self.assertEqual(c.get((120,38+2*i,129)),"lamp")
        for p in c.contacts.values():
            self.assertEqual(c.get(p),"wire" if p in (c.contacts[41],c.contacts[42]) else "air")
        g = self.walk(self.w)
        for p in ((74,60,95),(203,30,137),(120,12,129)):
            self.assertFalse(g.at(*p),f"premature access at {p}")
        for m in self.w.marks:
            x,y,z = map(int,(m.x,m.y,m.z))
            if m.kind=="sun":
                self.assertEqual(self.w.region[x,z],m.params[0])
                self.assertEqual(c.get((x,y,z)),"star")
            if m.kind=="signal" and 44<=m.params[0]<=49:
                self.assertEqual(c.get((x,y,z)),"spark" if m.params[0]<47 else "old_seal")
        w = self.outside(c)
        w.type[w.type==block("gate")] = 0
        for m in self.w.marks:
            if m.kind=="signal" and 47<=m.params[0]<=49:
                x,y,z = map(int,(m.x,m.y,m.z))
                a,b = (2,0) if m.params[0]==47 else (0,2)
                brick(w,(x-a,y,z-b),(x+a,y+5,z+b),"air")
        brick(w,(205,30,136),(206,34,138),"air")
        self.destinations(w,self.walk(w),works.VIEWS)
