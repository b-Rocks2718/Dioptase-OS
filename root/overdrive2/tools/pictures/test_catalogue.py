"""Check the delivered file as the game sees it. The shape of a dash, the
masks and the lighthouse lantern matter even when page offsets are right.
"""
from pathlib import Path
import struct
import unittest
import numpy as np
from .check import check


# Return coverage and light from the full-resolution image in each DTEX entry.
def inspect_pages():
    blob = (Path(__file__).resolve().parents[2]/'data/pictures.tex').read_bytes()
    pages = {}
    for k in range(struct.unpack_from('<I', blob, 8)[0]):
        pos, log, _, _, at = struct.unpack_from('<5I', blob, 16+32*k)
        name = blob[pos:blob.index(b'\0',pos)].decode()
        palette = np.frombuffer(blob, '<u4', 256, at)
        side = 1 << log
        indices = np.frombuffer(blob,'B',side**2,at+(8192 if log == 7 else 4096))
        indices = indices.reshape(side,side)
        pages[name] = indices != 0, (palette[indices] >> 6) & 31
    return pages


# Check geometry and lighting independently of the source brushes.
class CatalogueTests(unittest.TestCase):
    # Read one snapshot for all landmark and road checks.
    @classmethod
    def setUpClass(cls):
        cls.pages = inspect_pages()

    # Match all four copies, palette words and public identifiers.
    def test_pages(self):
        check()

    # Two metres of glimmer, followed by two metres of asphalt, should
    # meet the same paint at the transition to three lanes in one face.
    def test_lane_phase(self):
        for name in ('asphalt','wet','snow','concrete','ring','causeway'):
            with self.subTest(name=name):
                lane = self.pages[name+'_lane'][1]
                edge = self.pages[name+'_edge'][1]
                far = self.pages[name+'_far'][1]
                self.assertTrue((lane[:,:120] == 0).all(), 'dash escaped right edge')
                self.assertEqual(np.flatnonzero(lane.any(axis=1)).tolist(), list(range(32,96)))
                self.assertTrue(edge.any(axis=1).all(), 'broken outer stripe')
                self.assertFalse(self.pages[name+'_plain'][1].any(), 'paint on a widening')
                phase = np.tile(lane.any(axis=1)[::4],4)
                for x in (41,84):
                    np.testing.assert_array_equal(far[:,x] != 0, phase,
                                                  err_msg='distant dashes out of step')

    # The steel occupies the top half of the page. Its supports are
    # separate boxes. A reversed mask leaves a black bar in the sky.
    def test_rail(self):
        solid, light = self.pages['rail']
        self.assertTrue(solid[:64].all() and not solid[64:].any())
        self.assertTrue(light[:64].any(), 'unlit guardrail reflector')

    # Sky sampling assumes eight contiguous pieces per panorama and
    # two 64-row layers. The beacon should be above the near headland.
    def test_horizon(self):
        for kind in ('sea','city','harbour','flats','peaks','tide','ring'):
            names = [f'ring_{kind}_{i}' for i in range(8)]
            start = list(self.pages).index(names[0])
            self.assertEqual(list(self.pages)[start:start+8], names)
            solid = np.hstack([self.pages[n][0] for n in names])
            self.assertEqual(solid.shape, (128,1024))
            self.assertFalse(solid[[0,64]].any(), 'sky clipped at the top of a layer')
        _, light = self.pages['ring_sea_2']
        self.assertGreaterEqual(light[64+17,353-256],16, 'lantern missing from the NW headland')

    # Each hanging sign should show sky through the cutout and have
    # actual luminous lettering, even if its entire wall is unlit.
    def test_signs(self):
        for suffix in 'abcdefghijkl':
            solid, light = self.pages['sign_'+suffix]
            self.assertTrue((~solid).any() and (light >= 16).any(), f'sign_{suffix} mask or light')

    # A forecourt drawn with the dark materials must emit no light
    # anywhere, even inside a tube or on the lettering.
    def test_station(self):
        for part in ('roof','edge','sign','window'):
            name = 'station_'+part
            self.assertGreaterEqual(self.pages[name][1].max(),16,name)
            self.assertFalse(self.pages[name+'_off'][1].any(),name)

    # The alternate surfaces have the same road markings, but a nonzero
    # light floor even on the bare paving.
    def test_old_lanes(self):
        for suffix in ('lane','edge','plain','far'):
            glow = self.pages['old_'+suffix][1]
            self.assertTrue((glow>=12).all(),suffix)
            np.testing.assert_array_equal(glow>12,self.pages['asphalt_'+suffix][1]>0,
                                          err_msg=f'old_{suffix} paint out of phase')

    # The sky reads the panels by index, with longitude wrapping at
    # the eastern edge. Empty margins let the upper sky show through.
    def test_night_panels(self):
        names = [f'milky_{k}' for k in range(4)]
        first = list(self.pages).index(names[0])
        self.assertEqual(list(self.pages)[first:first+4], names)
        for name in names:
            solid, light = self.pages[name]
            self.assertFalse(solid[[0,-1]].any(), f'{name} clips a star at the border')
            self.assertTrue((light[solid] == 31).all(), f'{name} has dim star pixels')
        self.assertTrue((self.pages['city_below'][1] == 31).all(), 'valley lights need full emission')

    # The standing crowd and tubes have open sky between strokes.
    # Unlike the starting signal the hanging flags receive ordinary light.
    def test_terraces(self):
        for name in ('old_crowd','old_arch','quay_lamp'):
            solid, light = self.pages[name]
            self.assertTrue((~solid).any() and light.max() >= 20, name)
        self.assertFalse(self.pages['ring_flag'][1].any(), 'cloth should not emit light')
        self.assertTrue(self.pages['old_start'][0].all(), 'holes in start signal backing')
