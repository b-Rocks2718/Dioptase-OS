"""Exercise region isolation, water connectivity, map packing and all stamp rotations.
No test writes the installed land. Use the game compiler's development-host shim.
"""
import subprocess
import tempfile
import unittest
from layers import WORK,merge
from build_land import *


class LandTests(unittest.TestCase):
    """Small artificial landscapes expose errors hidden by natural slopes."""

    def test_lake(self):
        """Diagonal contact cannot pass water between cells."""
        w = World((0,0,40,40))
        w.height.fill(10)
        w.height[1:4,1:4] = 3
        w.height[4,4] = 4
        self.assertEqual(w.lake(6,6,8).sum(),9)
        self.assertEqual(w.water[4,4],0)
        self.assertEqual(w.water[2,3],5)

    def test_grade(self):
        """An untouched grade drains until a single new dam blocks it."""
        w = World((0,0,320,320))
        w.height.fill(220)
        path = [(26,162),(294,162)]
        channel(w,path,200,140)
        self.assertEqual(w.falls(path),[])
        self.assertEqual(w.drain(*path[0])[-1],path[1])
        dam(w,[(162,100),(162,200)],180,24)
        self.assertEqual(len(w.falls(path)),1)

    def test_scatter(self):
        """Stones should outline a winding stream without creating a new dam."""
        w = World((0,0,180,180))
        line = [(0,90),(90,90),(90,180)]
        stones(w,90,90,80,120,492,9,avoid=line)
        p,d,_ = pathfield(w,line,100)
        self.assertTrue(np.all(p.height[d<=9]==0),'boulder encroaches on the blade path')
        self.assertTrue(np.any(p.height[d>9]>0),'the open bank should still have stones')

    def test_edge(self):
        """A second author touching cover alone cannot undo earlier heights."""
        w,original = World((0,0,400,400)),World((0,0,400,400))
        a = World((80,80,320,320))
        a.height.fill(20)
        merge(w,original,a,40)
        self.assertLess(w.z(82,100),1)
        b = World(a.bounds)
        b.cover.fill(ROCK)
        merge(w,original,b,40)
        self.assertEqual(w.z(200,200),20)
        self.assertEqual(w.cover[w.at(200,200)],ROCK)

    def test_rivers(self):
        """Both ways must reach the dry moat with one or two cuttable rises.
        A 4 m stair-step through an oblique grade can jitter by a few height units.
        """
        from layers import assemble
        from ways import SOURCES,WAYS,reports
        w = assemble()
        _,_,lift = compose(w)
        w.height += lift/32
        for x,y,level in SOURCES:
            self.assertAlmostEqual(w.z(x,y)+float(w.water[w.at(x,y)]),level,places=3)
        for name,profiles in reports(w):
            sills = [(x,y,d) for x,y,d in profiles if d>.125]
            self.assertIn(len(sills),(1,2),f'{name} has the wrong number of barriers: {sills}')
            self.assertTrue(all(5<=d<=30 for x,y,d in sills),f'{name} has a bad sill: {sills}')
        for branches in WAYS:
            for route in branches:
                x,y,z = route[-1]
                self.assertEqual(round(w.z(x,y)*32),225*32,f'dry moat obstructed at {x,y}')

    def test_colony(self):
        """Check the actual clearances and materials needed by the active missions."""
        from layers import assemble
        from camps import CAMP_RAIL,KIND_TRAIN
        w = assemble()
        self.assertFalse(np.any((w.cover>=CLOTH_A)&(w.cover<=CLOTH_D)),
                         'survey fabric survives the ice pass')
        self.assertEqual(sum(t[0]==THING_CAMP and t[7:9]==(CAMP_RAIL,KIND_TRAIN)
                             for t in w.things),8,'the chase needs eight distinct segments')
        self.assertEqual(w.cover[w.at(6920,3570)],DAMP,'crater rim must stay cuttable')
        self.assertAlmostEqual(w.z(6920,3570),359,places=2,msg='crater rim should stand 7 m above the pool')
        self.assertAlmostEqual(w.z(6950,3600)+float(w.water[w.at(6950,3600)]),352,
                               places=2,msg='lava must reach the inside of the breach')
        self.assertLess(w.z(6860,3520),352,'the breach must drain into the channel')

    def test_stamps(self):
        """Build a tiny catalogue and run the C sampler on its exact file."""
        picture = np.arange(48,dtype='u1').reshape(6,8)
        img = np.stack((picture,picture,picture))
        img[0,0,0] = 255
        stamps = [(124+128*i,124,0,i,0) for i in range(4)]
        g = np.full((4096,1024),200*32,'<u2')
        zero = np.zeros_like(g)
        blob = encode(g,zero,zero.astype('u1'),zero,[img],stamps,range(1,49))
        WORK.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(dir=WORK) as temp:
            root = Path(temp)
            (root/'data').mkdir()
            (root/'data/land.dat').write_bytes(blob)
            exe = root/'stamp_check'
            subprocess.run(['sh','tools/host/build.sh',exe,'tools/world/stamp_check.c',
                            'land.c','land_load.c','stamp.c','fx.c','tools/host/plat_host.c'],
                           cwd=GAME,check=True)
            subprocess.run([exe,root],check=True)


if __name__ == '__main__':
    unittest.main()
