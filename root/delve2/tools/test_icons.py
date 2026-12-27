"""Read the shipped half words as the flat renderer does. The font ranges and
book grid are addressed by arithmetic in game code, so a plausible proof
can still hide a misplaced slot, clipped glyph or overlapping thumbnail.
"""
from pathlib import Path
import struct
import unittest

import numpy as np

ROOT = Path(__file__).resolve().parents[1]


# Check the consumer contract directly, independently of the icon generator.
class IconTests(unittest.TestCase):
    # Recover names from the C interface and offsets from the binary itself.
    @classmethod
    def setUpClass(cls):
        """Load ICON_* macro IDs from icons.h and the binary icon archive data/icons.dat once for all tests."""
        lines = (ROOT/'icons.h').read_text().splitlines()
        cls.ids = {s.split()[1][5:]:int(s.split()[2]) for s in lines if s.startswith('#define ICON_')}
        cls.blob = (ROOT/'data/icons.dat').read_bytes()

    # Interpret each directory record as three little-endian words.
    def read(self,number):
        size,offset,hot = struct.unpack_from('<III',self.blob,8+12*number)
        w,h = size & 65535,size >> 16
        pixels = np.frombuffer(self.blob,'<u2',w*h,offset).reshape(h,w)
        return pixels,offset,(hot & 65535,hot >> 16)

    # Repeated offsets are legal only for the intentionally empty glyphs.
    def test_directory(self):
        magic,count = struct.unpack_from('<II',self.blob)
        self.assertEqual(magic,0x4E434944,'flat.c will reject this icon file')
        self.assertEqual(count,self.ids['COUNT'],'directory length differs from icons.h')
        pos = 8+12*count
        for i in range(count):
            p,offset,hot = self.read(i)
            self.assertEqual(offset,pos,f'icon {i} starts outside its assigned range')
            self.assertTrue(((p < 4096) | (p == 0xf000)).all(),f'icon {i} uses reserved colour bits')
            pos += p.nbytes
        self.assertEqual(pos,len(self.blob),'icon payload length disagrees with directory')

    # Both faces of type start at the left end of their respective baselines.
    def test_lettering(self):
        for c in range(33,127):
            n = self.ids['FONT']+c-33
            self.assertEqual(n,self.ids[f'FONT_{c}'])
            p,_,hot = self.read(n)
            if chr(c).isalnum() or chr(c) in ".,-'!?:/()":
                self.assertTrue((p != 0xf000).any(),f'no pixels for {chr(c)!r}')
                self.assertEqual(hot,(0,10))
        for n in range(26):
            i = self.ids['BIG']+n
            self.assertEqual(i,self.ids['BIG_'+chr(65+n)])
            p,_,hot = self.read(i)
            self.assertEqual(hot,(0,18))
            self.assertTrue((p != 0xf000).any(),f'blank place-name glyph {n}')

    # Offsetting a glow from its source causes a visible double image.
    def test_title(self):
        for name in ('TITLE','TITLE_LIGHT'):
            p,_,hot = self.read(self.ids[name])
            self.assertEqual((p.shape,hot),((74,280),(140,37)))
            if name == 'TITLE_LIGHT':
                self.assertTrue((p < 4096).all(),'additive title needs black outside the inlay')
                self.assertGreater(np.max(p),0,'title light is entirely black')

    # The 56-pixel canvases overlap. Only their transparent margins may do so.
    def test_book(self):
        for kind,count,size in (('FOUND',12,56),('MYTH',10,40)):
            for i in range(count):
                p,_,hot = self.read(self.ids[kind]+i)
                self.assertEqual((p.shape,hot),((size,size),(size//2,size//2)))
                y,x = np.nonzero(p != 0xf000)
                self.assertTrue(len(x),f'empty book thumbnail {kind} {i+1}')
                self.assertTrue(((x >= hot[0]-24) & (x < hot[0]+24) &
                                 (y >= hot[1]-26) & (y < hot[1]+26)).all(),
                                f'{kind} {i+1} intrudes into an adjacent book cell')
