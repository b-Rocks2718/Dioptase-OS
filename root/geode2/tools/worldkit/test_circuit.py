"""Small independent fixtures for electrical propagation, delays and devices.
All inputs are block positions, in the same order as builder coordinates.
"""
import unittest
from . import World, brick
from .circuit import Circuit


class DeviceTests(unittest.TestCase):
    """Exercise the ten-hertz reference without any particular level."""

    def test_gate(self):
        """A single tick spans a long run and the entire connected gate."""
        w = World("wire")
        brick(w,(1,2,4),(40,2,4),"wire")
        brick(w,(41,2,4),(43,5,4),"gate")
        c = Circuit(w)
        c.put((0,2,4),"switch")
        c.put((42,6,5),"gate")
        c.toggle((0,2,4))
        c.step()
        self.assertEqual(len(c.open),12)
        self.assertEqual(c.snapshot().type[41,4,2],0)
        c.toggle((0,2,4))
        c.step()
        self.assertFalse(c.open)
        self.assertEqual(c.get((40,2,4)),"wire")

    def test_feedback(self):
        """The lower face is an input. Only a return path can cause flashing."""
        c = Circuit(World("oscillator"))
        c.put((9,3,9),"inverter")
        c.put((9,2,9),"wire")
        c.put((9,4,9),"lamp")
        c.step()
        self.assertEqual(c.get((9,3,9)),"inverter_on")
        self.assertEqual(c.get((9,4,9)),"lamp","cold inverter drove a lamp before sampling")
        for _ in range(3):
            c.step()
            self.assertEqual(c.get((9,4,9)),"lamp_on")
            self.assertEqual(c.get((9,2,9)),"wire")
        c.put((8,2,9),"wire")
        c.put((8,3,9),"wire")
        for _ in range(3):
            c.step()
            self.assertEqual(c.get((9,4,9)),"lamp_on")
            c.step()
            self.assertEqual(c.get((9,4,9)),"lamp")

    def test_sensors(self):
        """Check the three light radii, plate occupancy and moving water."""
        w = World("sensors")
        w.mark("lamp",20,1,20,number=3)
        c = Circuit(w)
        p = (12,1,20)
        c.put(p,"eye")
        c.step((7,1,20),light=False)
        self.assertNotIn(p,c.on)
        c.step((7,1,20))
        self.assertIn(p,c.on)
        c.step((6,1,20))
        self.assertNotIn(p,c.on)
        c.lit.add(3)
        c.step()
        self.assertIn(p,c.on)
        c.lit.clear()
        c.put((12,1,26),"lamp")
        c.put((12,1,27),"spark")
        c.step()
        c.step()
        self.assertIn(p,c.on)
        c.put(p,"plate")
        c.step((12,2,20))
        self.assertIn(p,c.on)
        c.put((12,2,20),"crate")
        c.step()
        self.assertIn(p,c.on)
        c.put(p,"wheel")
        c.put((12,2,20),"water")
        c.step()
        self.assertNotIn(p,c.on)
        c.put((12,2,20),"fall")
        c.step()
        self.assertIn(p,c.on)

    def test_limit(self):
        """Six blocks move one step. A seventh blocks the whole stroke."""
        for length in (6,7):
            w = World("mover")
            brick(w,(8,9,3),(8,9,2+length),"stone")
            c = Circuit(w)
            c.put((8,9,2),"mover",2)
            c.put((8,9,1),"switch_on")
            c.step()
            self.assertEqual(c.get((8,9,3)),"mover_head" if length==6 else "stone")
            c.toggle((8,9,1))
            c.step()
            self.assertEqual(c.get((8,9,3)),"air" if length==6 else "stone")
            self.assertEqual(c.get((8,9,9)),"stone")

    def test_foundations(self):
        """Borrowing the drill or mover must not bypass a hard foundation."""
        for device in ("mover","drill"):
            c = Circuit(World("footing"))
            c.put((1,5,2),"spark")
            c.put((2,5,2),device,0)
            c.put((3,5,2),"concrete")
            for _ in range(10):
                c.step()
            self.assertEqual(c.get((3,5,2)),"concrete",device)
            self.assertEqual(c.get((4,5,2)),"air",device)

    def test_displace_water(self):
        """Liquid is empty space at the end of a stroke, even for a full row."""
        c = Circuit(World("canal"))
        c.put((2,2,2),"mover",0)
        c.put((1,2,2),"spark")
        for x in range(3,9):
            c.put((x,2,2),"stone")
        c.put((9,2,2),"water")
        c.step()
        self.assertEqual(c.get((9,2,2)),"stone")

    def test_receivers(self):
        """A drill takes ten ticks. A bell and blast trigger only on onset."""
        c = Circuit(World("load"))
        c.put((7,7,7),"spark")
        c.put((8,7,7),"drill",0)
        c.put((9,7,7),"stone")
        c.put((6,7,7),"fan",1)
        c.put((7,7,8),"bell4")
        c.put((7,7,6),"blast")
        c.step()
        self.assertEqual({name for name,p in c.events},{"fan","blast","bell4"})
        for _ in range(8):
            c.step()
            self.assertEqual(c.events,[("fan",(6,7,7))])
        self.assertEqual(c.get((9,7,7)),"stone")
        c.step()
        self.assertEqual(c.get((9,7,7)),"air")
