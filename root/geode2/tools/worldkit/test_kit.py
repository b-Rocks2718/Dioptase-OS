"""Check the builder's contracts directly, independently of game code. Run
from GEODE 2 with python -m unittest discover -s tools.
"""
import struct
import unittest
import numpy as np
from . import World, block
from .canvas import runs
from .marks import RECORD


class FileTests(unittest.TestCase):
    """Read fixture bytes as a consumer that knows only the file brief."""

    def test_rows(self):
        """A new row always starts a run, even on constant backgrounds."""
        self.assertEqual(runs(np.zeros((2, 240), np.uint8)), bytes([0, 240, 0, 240]))
        self.assertEqual(runs(np.zeros((2, 128), np.uint8)), bytes([0, 128, 0, 128]))

    def test_marks(self):
        """Check fixed point, degrees, six parameters, spare and padding."""
        w = World("test")
        w.mark("lamp", 3.5, 5, 9, -90, flags=4, number=1, next=2, next5=3)
        self.assertEqual(RECORD.size, 40)
        self.assertEqual(struct.unpack("<HH3i8HII", w.marks[0].pack()),
                         (1, 0, 229376, 327680, 589824, 3072, 4, 1, 2, 0, 0, 0, 3, 0, 0))

    def test_mark_validation(self):
        """An unknown zone or lost exit destination should identify the bad mark."""
        w = World("test")
        with self.assertRaisesRegex(ValueError, "world name"):
            w.mark("exit", 1, 2, 3)
        with self.assertRaisesRegex(ValueError, "zone at"):
            w.mark("zone", 1, 2, 3, kind="mist")
        with self.assertRaisesRegex(ValueError, "dir in"):
            w.mark("seed", 1, 2, 3, dir=6)
        w.mark("exit", 1, 2, 3, world="underwood", mark=9)
        self.assertEqual(RECORD.unpack(w.marks[0].pack())[1], 1)
        w.mark("creature", 5, 2, 3, kind=2)
        self.assertEqual(w.marks[1].params[:2], (2, 1))

    def test_order(self):
        """Decode both RLE streams and compare all voxels, including the corners."""
        from unittest.mock import patch
        w = World("test")
        w.type[1, 0, 3] = block("dirt")
        w.type[-1, -1, -1] = block("stone")
        w.region[2, 17] = 3
        w.mark("start", 1, 4, 0)
        with patch("pathlib.Path.write_bytes") as write:
            w.write("test.geo")
        data, = write.call_args.args
        magic, version, n, c, r = struct.unpack_from("<5I", data)
        self.assertEqual((magic, version, n), (0x324F4547, 1, 1))
        self.assertEqual(data[20:64], bytes(44))
        self.assertEqual(len(data), 64+c+r+40)
        for chunk, expected in ((data[64:64+c], w.type.swapaxes(0, 1)), (data[64+c:64+c+r], w.region.T)):
            ids, counts = np.frombuffer(chunk, np.uint8).reshape(-1, 2).T
            self.assertTrue(counts.min() >= 1 and counts.max() <= expected.shape[-1])
            np.testing.assert_array_equal(np.repeat(ids, counts), expected.ravel())


class TerrainTests(unittest.TestCase):
    """Exercise field seams, clipping and surface operations used by builders."""

    def test_fields(self):
        """A local query must reproduce exactly the same voxels as a bulk query."""
        from . import noise, worley, domain
        x, z = np.ogrid[-7:14, :20]
        u, v = domain(x, z, seed=17)
        for f in (noise, worley):
            for a, b in zip(np.asarray(f(u, v, 2)).reshape(-1, *u.shape),
                            np.asarray(f(u[3:], v[3:], 2)).reshape(-1, *u[3:].shape)):
                np.testing.assert_allclose(a[3:], b)
        self.assertFalse(np.array_equal(noise(x, z), noise(x, z, seed=42)))

    def test_clipping(self):
        """Edge cuts never wrap to the other side, even at a negative corner."""
        from . import box, shell, subtract, ellipsoid
        w = World("test")
        w.fill(shell(box((-1, -1, -1), (2, 3, 4))), "slate")
        self.assertEqual(np.count_nonzero(w.type), 3*4*5-2*3*4)
        w.carve(subtract(box((-4, -4, -4), (9, 9, 9)), ellipsoid((2, 3, 4), .5)))
        self.assertEqual(np.count_nonzero(w.type), 1)
        self.assertEqual(w.type[2, 4, 3], block("slate"))

    def test_hollow(self):
        """Check minimum rind and grades on a deliberately steep floor."""
        from . import smooth_floor, cavern, heightmap, top_faces, paint
        w = World("test")
        h = smooth_floor(heightmap(relief=22, scale=9))
        for axis in (0, 1):
            self.assertLessEqual(np.abs(np.diff(h, axis=axis)).max(), 1)
        cavern(w, floor=h)
        for axis in range(3):
            self.assertTrue(np.all(np.take(w.type, [0, 1, 2, -1, -2, -3], axis=axis) == block("rind_black")))
        paint(w, top_faces(w) & (w.type == block("mudstone")), "moss", 2)
        self.assertEqual(w.type[120, 120, h[120, 120]-1], block("moss"))


class DetailTests(unittest.TestCase):
    """Exercise block orientation, placement and the boundary between still and live water."""

    def test_stamp(self):
        """Clockwise in plan takes a pair running east into one running south."""
        from . import stamp
        w = World("test")
        stamp(w, (1, 2, 3), [["ab"]], {"a": "moss", "b": "slate"}, turn=1)
        self.assertEqual(w.type[1, 3, 2], block("moss"))
        self.assertEqual(w.type[1, 4, 2], block("slate"))

    def test_ruin(self):
        """Every collapsed fragment landing on an empty plaza has support."""
        from . import wall
        w = World("test")
        w.type[:, :, 0] = block("stone")
        wall(w, (15, 1, 15), (30, 1, 15), ruin=1)
        self.assertGreater(np.count_nonzero(w.type[:, :, 1]), 0)
        self.assertFalse(np.any((w.type[:, :, 1:] != 0) & (w.type[:, :, :-1] == 0)))

    def test_collapse(self):
        """A connected lintel survives while a detached pair lands in order."""
        from . import brick, collapse
        w = World("test")
        brick(w, (0, 1, 0), (9, 1, 9), "stone")
        brick(w, (1, 2, 1), (1, 8, 1), "old_pillar")
        brick(w, (1, 8, 1), (5, 8, 1), "old_slab")
        brick(w, (7, 7, 1), (7, 7, 1), "old_tile")
        brick(w, (7, 8, 1), (7, 8, 1), "old_roof")
        self.assertEqual(collapse(w, (0, 1, 0), (9, 9, 9)), 2)
        self.assertEqual(w.type[5, 1, 8], block("old_slab"))
        self.assertEqual(w.type[7, 1, 2], block("old_tile"))
        self.assertEqual(w.type[7, 1, 3], block("old_roof"))

    def test_leak(self):
        """A breached basin returns coordinates and leaves no partial water."""
        from . import lake, brick
        w = World("test")
        brick(w, (2, 0, 2), (10, 6, 10))
        brick(w, (3, 1, 3), (9, 6, 9), "air")
        self.assertIsNone(lake(w, (5, 3, 5), 4))
        self.assertEqual(np.count_nonzero(w.type == block("water")), 7*7*4)
        w.type[2, 6, 5] = 0
        self.assertIsNotNone(lake(w, (5, 3, 5), 5))
        self.assertEqual(w.type[5, 5, 5], 0)

    def test_suspended_water(self):
        """Authored drops fall into a basin before generating lateral flow."""
        from . import settle
        w = World("test")
        w.type[:, :, 2] = block("stone")
        w.type[12, 12, 40] = block("water")
        w.type[13, 12, :3] = 0
        settle(w)
        self.assertEqual(w.type[12, 12, 40], 0)
        self.assertEqual(w.type[12, 12, 3], block("water"))
        self.assertEqual(w.type[13, 12, 1], block("fall"))
        self.assertEqual(w.type[5, 12, 3], block("water"))
        self.assertEqual(w.type[4, 12, 3], 0)
        before = w.type.copy()
        settle(w)
        np.testing.assert_array_equal(before, w.type)

    def test_flow(self):
        """A spring descends, runs seven blocks and dries up after removal."""
        from . import settle
        w = World("test")
        w.type[:, :, 0] = block("stone")
        w.type[20, 20, 6] = block("spring")
        n = settle(w)
        self.assertEqual(w.type[20, 20, 3], block("fall"))
        self.assertEqual(w.type[27, 20, 1], block("water"))
        self.assertEqual(w.type[28, 20, 1], 0)
        self.assertEqual(settle(w), n)
        w.type[20, 20, 6] = 0
        self.assertEqual(settle(w), 0)


class RouteTests(unittest.TestCase):
    """Check ledges, voids, climbable solids, swim sites and two-high passages."""

    def test_jump_and_fall(self):
        """A four-block jump succeeds and a longer drop has no reverse edge."""
        from . import routes
        w = World("test")
        w.type[10, 8, 8] = w.type[14, 8, 8] = w.type[19, 8, 8] = block("stone")
        w.type[15, 8, 1] = block("stone")
        w.mark("start", 10.5, 9, 8.5)
        g = routes(w)
        self.assertTrue(g.at(14, 9, 8))
        self.assertFalse(g.at(19, 9, 8))
        self.assertTrue(g.at(15, 2, 8))
        self.assertFalse(g.returns[g.index[15, 8, 2]])
        self.assertFalse(g.at(12, 1, 8))
        w.type[12, 8, 12] = block("stone")
        self.assertFalse(routes(w).at(14, 9, 8))

    def test_climb_swim(self):
        """Reach a high ledge via a ladder, then descend and swim up a waterfall."""
        from . import routes, ladder
        w = World("test")
        w.type[20:23, 20, 1] = block("stone")
        w.mark("start", 20, 2, 20)
        ladder(w, (20, 2, 21), 10)
        w.type[21, 20, 11] = block("stone")
        w.type[22, 20, 2:22] = block("fall")
        g = routes(w)
        self.assertTrue(g.at(20, 11, 20))
        self.assertTrue(g.at(21, 12, 20))
        self.assertTrue(g.at(22, 21, 20))

    def test_diagonal_jump(self):
        """Clear an oblique gap but reject a corner that clips the player's shoulder."""
        from . import routes
        w = World("test")
        w.type[10, 10, 5] = w.type[13, 12, 5] = block("stone")
        w.mark("start", 10.5, 6, 10.5)
        self.assertTrue(routes(w).at(13, 6, 12))
        w.type[11, 10, 7] = block("stone")
        self.assertFalse(routes(w).at(13, 6, 12))

    def test_survey(self):
        """Glass and stone make two separate run lists even in a solid wall.
        A terminal post must never imply a return link to the first one.
        """
        from contextlib import redirect_stdout
        from io import StringIO
        w = World("test")
        w.type[2:6,2,0] = block("stone")
        w.type[7,2,:18:2] = block("stone")
        w.type[7,2,1:18:2] = block("glass")
        w.mark("start",2,1,2)
        w.mark("lamp",3,1,2,number=1,next=2)
        w.mark("lamp",4,1,2,number=2)
        w.mark("heart",5,1,2)
        out = StringIO()
        with redirect_stdout(out):
            w.check()
        report = out.getvalue()
        self.assertIn("lamp 1 -> 2", report)
        self.assertNotIn("lamp 2 ->", report)
        self.assertNotIn("unassigned region", report)
        self.assertIn("opaque columns have 9 runs", report)
        self.assertIn("see-through columns have 9 runs", report)

    def test_clearance(self):
        """A one-high crawlspace cannot be entered from a two-high corridor."""
        from . import routes
        w = World("test")
        w.type[10:30, 0, 0] = block("stone")
        w.type[10:30, 0, 3] = block("stone")
        w.type[15, 0, 2] = block("stone")
        w.mark("start", 10.5, 1, .5)
        g = routes(w)
        self.assertTrue(g.at(14, 1, 0))
        self.assertFalse(g.at(16, 1, 0))
        self.assertFalse(g.at(10, 1, 239))


class SamplerTests(unittest.TestCase):
    """Protect the sampler's published route as the kit evolves."""

    def test_round_trip(self):
        """Reach all posts, the tower, both galleries and the bottom of the
        gorge, with a way back from every site the player can enter.
        """
        from worlds.sampler import build
        from . import routes
        from .terrain import SOLID, shift
        w = build()
        graph = routes(w)
        from . import collapse
        self.assertEqual(collapse(w, (134, 34, 90), (202, 72, 151)), 0,
                         "detached masonry above the street")
        lamps = [m for m in w.marks if m.kind == "lamp"]
        self.assertEqual(sorted(m.params[0] for m in lamps), list(range(1, 13)))
        for m in lamps:
            self.assertTrue(graph.at(m.x, m.y, m.z), f"{m.label} has no route")
            self.assertFalse(w.type[int(m.x), int(m.z), int(m.y):int(m.y)+3].any(),
                             f"{m.label} needs three blocks clear for its post")
        for p in ((168, 64, 97), (141, 56, 19), (223, 35, 137), (163, 47, 176)):
            self.assertTrue(graph.at(*p), f"no route to landmark at {p}")
        self.assertTrue(np.any(graph.reachable & (graph.positions[:, 1] < 16)))
        trapped = graph.positions[graph.reachable & ~graph.returns]
        self.assertEqual(len(trapped), 0, f"no return from {trapped[:5]}")
        solid = SOLID[w.type]
        self.assertLessEqual((solid & ~shift(solid, 2, 1)).sum(axis=2).max(), 7)
