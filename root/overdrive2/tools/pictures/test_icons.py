"""Read the delivered icon directory and public names independently.
Check the layouts that the dashboard and glove compartment depend on.
"""
import re
import struct
from pathlib import Path
import unittest
import numpy as np


# Read actual DICN words rather than the painter's intermediate RGBA images.
class IconTests(unittest.TestCase):
    # Join the two generated files by index so stale C names fail the same tests.
    @classmethod
    def setUpClass(cls):
        root = Path(__file__).resolve().parents[2]
        cls.blob = (root/'data/icons.dat').read_bytes()
        cls.names = {n:int(i) for n,i in re.findall(r'#define ICON_(\w+) (\d+)',(root/'icons.h').read_text())}
        cls.rows = list(struct.iter_unpack('<HHIHH',cls.blob[8:8+cls.names['COUNT']*12]))

    # Only the top four bits set together can indicate transparency.
    def test_directory(self):
        self.assertEqual(struct.unpack_from('<II',self.blob),(0x4e434944,self.names['COUNT']))
        pos = 8+len(self.rows)*12
        for i,(w,h,at,x,y) in enumerate(self.rows):
            self.assertEqual(pos,at,f'bad offset for icon {i}')
            self.assertTrue(0<=x<w and 0<=y<h,f'hot point outside icon {i}')
            words = np.frombuffer(self.blob,'<u2',w*h,at)
            self.assertTrue(((words<4096)|(words==0xf000)).all(),f'invalid colour on icon {i}')
            pos += w*h*2
        self.assertEqual(pos,len(self.blob),'unused data after last icon')

    # The radio uses fixed cells. Other text advances by the stored width.
    def test_fonts(self):
        for font,height in [('LED',9),('HAND',9),('MENU',11)]:
            for code in range(32,127):
                name = f'{font}_{code}'
                i = self.names[name]
                self.assertEqual(i,self.names[font]+code-32,name)
                w,h,at,x,y = self.rows[i]
                self.assertEqual((h,x,y),(height,0,0),name)
                if font=='LED':
                    self.assertEqual(w,6,name)
                words = np.frombuffer(self.blob,'<u2',w*h,at)
                self.assertEqual(bool((words!=0xf000).any()),code!=32,name)

    # A moving arrow rotates about its location. Only its drawing changes.
    def test_anchors(self):
        for k in range(16):
            i = self.names['MAP_ARROW_'+str(k)]
            self.assertEqual(i,self.names['MAP_ARROW_0']+k)
            w,h,_,x,y = self.rows[i]
            self.assertEqual((w,h,x,y),(19,19,9,9))
        w,h,at,x,y = self.rows[self.names['MIRROR']]
        self.assertEqual((w,h,x,y),(112,30,0,0))
        words = np.frombuffer(self.blob,'<u2',w*h,at).reshape(h,w)
        self.assertTrue((words[4:-4,4:-4]==0xf000).all(),'rear view obscured by frame')
        self.assertFalse((words[3,4:-4]==0xf000).any(),'top border missing')

    # The HUD adds the music number minus one to the first tape label.
    def test_cassette_order(self):
        header = (Path(__file__).resolve().parents[2]/'audio.h').read_text()
        music = dict(re.findall(r'#define MUSIC_(\w+) (\d+)',header))
        labels = {n[6:]:i for n,i in self.names.items() if n.startswith('LABEL_')}
        self.assertEqual(len(labels),int(music['CASSETTE_COUNT']))
        numbers = {int(music[name]) for name in labels}
        self.assertEqual(numbers,set(range(1,15)))
        for name,i in labels.items():
            self.assertEqual(i,self.names['LABEL_COAST']+int(music[name])-1,name)
            self.assertEqual(self.rows[i][:2],(56,14),name)

    # Both album sizes must reveal the entire exposure, including all four edges.
    def test_prints(self):
        for name,w,h,b in [('PHOTO_FRAME',80,59,4),('PHOTO_LARGE',160,118,8),('PHOTO_EMPTY',80,59,4)]:
            width,height,at,x,y = self.rows[self.names[name]]
            self.assertEqual((width,height,x,y),(w+2*b,h+3*b,0,0),name)
            words = np.frombuffer(self.blob,'<u2',width*height,at).reshape(height,width)
            self.assertTrue(((words[b:b+h,b:b+w]==0xf000)==(name!='PHOTO_EMPTY')).all(),name)
            self.assertFalse((words[[b-1,b+h],b:b+w]==0xf000).any(),name)
            self.assertFalse((words[b:b+h,[b-1,b+w]]==0xf000).any(),name)
