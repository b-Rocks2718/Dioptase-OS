"""Exercise the delivered pages through the same discovery command as the host
tests. Independent sign and brightness checks guard against plausible-looking
art changes which would teach a different gesture or wash out the lighting.
"""
import json
from pathlib import Path
import unittest

import numpy as np

from .check import check
from .marks import PATHS, sign


# Keep game-facing constraints separate from the brushes and palette builder.
class CatalogueTests(unittest.TestCase):
    # All binary entries must agree with both public catalogues, even at distance.
    def test_pages(self):
        check()

    # Only the deliberately dark horizon, black and additive ray sit outside
    # the material exposure range. Masks are measured over visible pixels.
    def test_exposure(self):
        table = json.loads(Path(__file__).with_name('table.json').read_text())
        for name, record in table.items():
            if name in ('light_ray', 'black') or name.startswith('sky_rain'):
                continue
            mean = sum(record['mean'])/(255*3)
            self.assertTrue(.35 <= mean <= .60, f'{name} has mean {mean:.3f} outside 0.35 to 0.60')

    # Follow each path in image coordinates, where positive Y goes down.
    # The round starting dot must occupy more area than the far end.
    def test_gestures(self):
        expected = dict(light='UR', push='RU', open='URD', fire='URU',
                        wake='DRU', rise='RUL', after='RDLU', hello='U')
        self.assertEqual(set(PATHS), set(expected))
        directions = {(0, -1):'U', (1, 0):'R', (0, 1):'D', (-1, 0):'L'}
        for name, path in PATHS.items():
            steps = np.sign(np.diff(path, axis=0))
            word = ''.join(directions.get(tuple(s), '?') for s in steps)
            self.assertEqual(word, expected[name], f'{name} teaches the wrong stroke order')
            for chalk in (False, True):
                label, _, _, holes = sign(name, path, chalk)
                areas = [np.count_nonzero(~holes[y-6:y+7, x-6:x+7]) for x,y in (path[0], path[-1])]
                self.assertGreater(*areas, msg=f'{label} has no distinct start dot')
