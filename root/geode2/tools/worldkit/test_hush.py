"""Sound distances and travel tests for the finished Hush. Use the actual
bell positions, following each answer until no new bell can hear the call.
"""
from math import dist
import unittest
import numpy as np
from worlds import hush
from . import block
from .survey import Survey


def points(w,name):
    """Locate every cell of a pitched material in builder order."""
    return {tuple(p) for p in np.argwhere(w.type==block(name))[:,[0,2,1]].tolist()}


def answers(w,n,start):
    """The set at one depth in the flood rings in the same half second."""
    remaining=points(w,f"bell{n}")
    if start not in remaining:
        raise ValueError(f"no bell of pitch {n} at {start}")
    wave={start}
    heard=set()
    while wave:
        heard.update(wave)
        remaining-=wave
        wave={q for q in remaining if any(dist(p,q)<=16 for p in wave)}
    return heard


class HushTests(Survey,unittest.TestCase):
    """Exercise the intended room order before and after each wall opens."""

    def test_stair(self):
        """Every cell in each wall must break from the correct side.
        Check the new reach and the way back after each individual call.
        """
        w=hush.build()
        self.survey(w,hush.VIEWS,range(1,10),10)
        self.guidance(w)
        g=self.walk(w)
        self.assertTrue(g.at(78,4,123),"well floor or return ladder blocked")
        for i,x in enumerate(hush.nave.STRIKES):
            h=hush.nave.tread(x)
            self.assertTrue(g.at(x,h,45),f"cannot reach bell {i}")
            behind=hush.nave.WALLS[i]+2
            self.assertFalse(g.at(behind,hush.nave.tread(behind),45),f"bypass at wall {i}")
            struck=answers(w,i,(x,h+2,46))
            wall=points(w,f"brittle{i}")
            self.assertEqual(len(wall),45)
            for a,y,z in wall:
                self.assertTrue(any(dist((a,y,z),p)<=10 for p in struck),
                                f"unbroken crystal at {a,y,z}")
                w.type[a,z,y]=0
            g=self.walk(w)
        self.assertTrue(g.at(150,47,44))
        self.assertFalse(g.at(120,34,140),"open Choir before the three suns")
        # Use one door at a time. The other must not be needed for the return.
        for z in (95,145):
            w.type[115:126,z,34:46]=0
            self.destinations(w,self.walk(w),hush.VIEWS)
            w.type[115:126,z,34:46]=block("gate")

    def test_notes(self):
        """No note starts in range of its sun. Carry two, relay the third."""
        w=hush.build()
        suns={m.params[0]:(int(m.x),int(m.y),int(m.z)) for m in w.marks if m.kind=="sun"}
        self.assertEqual(sorted(suns),[1,2,3])
        for i,n in enumerate((2,5,6),1):
            x,y,z=suns[i]
            self.assertEqual(w.region[x,z],i)
            self.assertEqual(w.type[x,z,y],block("star"))
            below=next(h for h in range(y-2,3,-1) if w.type[x,z,h])
            self.assertEqual(w.type[x,z,below],block("old_carved"),f"no console under sun {i}")
            self.assertGreater(min(dist(suns[i],p) for p in points(w,f"bell{n}")),16)
        for i,n,p,q in ((1,2,(65,36,98),(78,36,123)),(3,6,(120,35,181),(150,35,193))):
            self.assertIn(p,points(w,f"bell{n}"))
            x,y,z=q
            self.assertTrue(w.type[x,z,y-1] and not w.type[x,z,y])
            self.assertLessEqual(dist(q,suns[i]),16)
        for x,b in zip((149,150,151,152),(137,123,109,95)):
            self.assertEqual(w.type[x,41,48],block("bell5"))
            w.type[x,41,48]=0
            y=hush.nave.tread(b)+1
            z=hush.nave.BOARD_Z
            self.assertEqual(w.type[b,z,y-1],block("old_carved"))
            self.assertEqual(w.type[b,z,y],0)
            w.type[b,z,y]=block("bell5")
            reach=min(dist(p,suns[2]) for p in answers(w,5,(151,48,44)))
            self.assertEqual(reach<=16,b==95,f"relay after placing a bell at {b}")

    def test_choir(self):
        """Verify the signal on the bell itself and the order around the ring."""
        w=hush.build()
        signals={m.params[0]:(int(m.x),int(m.y),int(m.z)) for m in w.marks if m.kind=="signal"}
        self.assertEqual(sorted(n for n in signals if n<80),list(range(50,58)))
        # Each sun points at a bell of its own pitch when it is asked.
        for i,pitch in enumerate((2,5,6),81):
            x,y,z=signals[i]
            self.assertEqual(w.type[x,z,y],block(f"bell{pitch}"),f"sun {i-80} points at no bell")
        for i,n in enumerate((3,0,6,1,5,2,7,4)):
            x,y,z=signals[50+i]
            a=i*np.pi/4
            self.assertEqual((x,z),(120+round(9*np.sin(a)),120-round(9*np.cos(a))))
            self.assertEqual(w.type[x,z,y],block(f"bell{n}"))
            self.assertEqual(w.type[x,z,y-1],block("old_carved"))

    def test_listener(self):
        """Sweep an eight-high clearance along connected seven-wide aisles."""
        w=hush.build()
        for x,z,u,v in ((85,55,91,105),(85,54,162,60),(156,54,162,203),
                        (85,81,162,87),(85,150,162,156),(95,171,162,177),
                        (95,197,162,203),(95,171,101,203),(95,184,162,190)):
            lane=w.type[x:u+1,z:v+1]
            self.assertTrue(lane[:,:,33].all(),f"floor missing in aisle at {x,z}")
            self.assertFalse(lane[:,:,34:42].any(),f"blocked aisle at {x,z}")
