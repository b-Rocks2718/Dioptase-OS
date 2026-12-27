"""Regression checks for the builder-facing geometry before compilation.
The C fixture checks the binary separately. Here both meshes, lamp styles,
junctions and blocks can still be compared to the author's metre values.
"""
import unittest

import numpy as np

from .build import Land, house, lamps, pipe, rail, sea, surface
from .street import barrier, board, film_wall, gantry, row, scatter, station
from .world import BOTH, CLEAR, FAR, FILM, NEAR, ROAD, World


def cost(w):
    """Count faces submitted for each mesh before the compiler cuts or joins them."""
    layers = [q[2] for group in w.faces.values() for q in group]
    return (len(layers)-layers.count(FAR), len(layers)-layers.count(NEAR))


class KitTest(unittest.TestCase):
    """Use an upright road heading north so X and Y agree with across and along."""

    def setUp(self):
        """Keep enough empty road for two junctions or a full pipe."""
        self.w = World("check")
        self.r = self.w.road("main", [(0,0,5),(0,288,5)], bank=0)

    def test_ranges(self):
        """A world can request an earlier detail switch without shortening sightlines."""
        self.assertNotIn("\nvisibility ", self.w.write(None))
        self.assertEqual(self.w.rich, 180)
        self.assertIn("\nrich 180\n", self.w.write(None))
        w = World("mist", visibility=270, rich=150)
        w.road("main", [(0,0,0),(0,100,0)])
        self.assertIn("\nvisibility 270\nrich 150\n", w.write(None))
        w.visibility = None
        self.assertNotIn("\nvisibility ", w.write(None))
        self.assertIn("\nrich 150\n", w.write(None))
        w.rich = None
        self.assertNotIn("\nrich ", w.write(None))
        for bad in (-1, 0, True, 3.5, 1201):
            w.rich = bad
            with self.assertRaisesRegex(ValueError, "mist: rich"):
                w.write(None)

    def test_markings(self):
        """The middle lane needs two dashes, and windows repeat at three metres."""
        surface(self.w,self.r,0,4)
        faces = next(iter(self.w.faces.values()))
        # The inner lane is split at its centre. Both halves sample the
        # outer half of the lane texture, meeting at texel 64.
        self.assertEqual([q[0] for q in faces[:4]], [0,1,1,0])
        self.assertEqual([(q[4][0,0],q[4][3,0]) for q in faces[:4]],
                         [(128,0),(128,64),(64,128),(0,128)])
        house(self.w,(20,50,5),(8,12),floors=3,base=0,tag="front")
        uv = self.w.faces["front",0][0][4]
        np.testing.assert_allclose(np.ptp(uv,axis=0),[256,384])

    def test_pipe_transition(self):
        """Both lips meet at the roof and a distant straight retains one strip."""
        tube = self.w.road("tube",[(100,0,10),(100,360,10)],width=16*np.pi,lanes=1)
        pipe(self.w,tube,128,224,8)
        surface(self.w,tube,0,128,kind="steel_deck")
        np.testing.assert_allclose(tube.place(160,-tube.half),tube.place(160,tube.half),atol=1e-8)
        np.testing.assert_allclose(tube.place(160,tube.half,1),[100,160,25])
        np.testing.assert_allclose(tube.curvature([104,116,128,224,236,248]),[0,1/16,1/8,1/8,1/16,0])
        self.assertEqual(len(self.w.faces[("road","tube",0),0]),15)
        self.assertIn("edge tube.1 16 ",self.w.write(None))

    def test_fork_light(self):
        """Underlap both twelve-metre roads but leave a row of exposed sky samples on each side."""
        from .terrain import gores
        self.w.road("branch",[self.r.at(48).out(16),(16,170,5)],bank=0)
        faces = []
        gores(self.w,faces)
        across = {x for face,*_ in faces for x,y,z in face}
        self.assertLess(min(across),6,"the fork must tuck under the main road")
        self.assertGreater(max(across),10,"the fork must tuck under the branch")
        self.assertTrue(any(6 < x < 8 for x in across),"left verge has no sky sample")
        self.assertTrue(any(8 < x < 10 for x in across),"right verge has no sky sample")

    def test_hill_seam(self):
        """A short pair of edges must meet the chord on a neighbouring coarse tile."""
        from .terrain import hills
        land = Land(self.w, lambda x,y: (y-72)**2/48)
        land.gather()
        land.covered = np.zeros((len(land.roads),2))
        faces = []
        hills(land,faces,0,96,48,170)
        seam = {y:z for points,*_ in faces for x,y,z in points if x==96}
        self.assertAlmostEqual(seam[72],(seam[48]+seam[96])/2,
                               msg="the fine hillside opens a crack beside its coarse neighbour")

    def test_soil(self):
        """A tree takes root on the topmost triangle, including at a cell seam."""
        from .terrain import Ground
        soil = Ground()
        face = np.array([[20,0,0],[20,8,8],[28,8,0],[28,0,0]],float)
        soil.add(face)
        soil.add(face-[0,0,4])
        self.assertEqual(soil.at(24,6),2, "wrong diagonal on a folded bank")
        self.assertEqual(soil.at(24,2),0, "roots sank to the buried surface")
        self.assertIsNone(soil.at(19,6), "a tree could take root over empty space")

    def test_raised_bank(self):
        """Both detail levels must clear the paving beneath an adjacent shoulder."""
        from .terrain import fit_verges
        surface(self.w, self.r, 0, 48)
        patch = np.array([[-2.,8,6],[-2,16,6],[2,16,6],[2,8,6]])
        for layer in (NEAR, FAR):
            self.w.face(patch.copy(), patch[:,:2], "snow_field", 0, layer, ("road", "bank", 0))
        self.w.face(patch.copy(), patch[:,:2], "snow_field", 0, NEAR, ("roof", 0))
        fit_verges(self.w, ("snow_field",))
        for _,_,_,corners,_ in self.w.faces[(("road","bank",0),0)]:
            self.assertLess(corners[:,2].max(),5,"the adjacent bank still crosses the paving")
        roof = self.w.faces[(("roof",0),0)][0]
        self.assertEqual(roof[3][0,2],6,"grading the verge moved an unrelated roof")

    def test_terrain(self):
        """Two parallel roads split the verge at their bisector, leaving a span free."""
        other = self.w.road("other",[(36,0,5),(36,288,5)])
        self.r.free.append((72,144,"bridge"))
        for r in (self.r,other):
            surface(self.w,r)
        land = Land(self.w,lambda x,y: x*0)
        land.lay(lambda x,y,z,steep: "grass",far_reach=60)
        groups = [faces for (tag,_),faces in self.w.faces.items() if tag[:3]==("bank","main",1)]
        self.assertTrue(groups)
        for group in groups:
            self.assertEqual([sum(face[2]==k for face in group) for k in (NEAR,FAR)], [12,2])
            for _,_,_,p,_ in group:
                self.assertLessEqual(p[:,0].max(),18.001)
                self.assertFalse(72<p[:,1].mean()<144,"ribbon crossed a bridge")

    def test_paper(self):
        """A raised pond must stop at the bank. Roofs take precedence over land."""
        self.assertNotIn("\nmap ", self.w.write(None), "an empty road needs no raster")
        self.r.free.append((0,self.r.length,"bridge"))
        land = Land(self.w,lambda x,y: np.where(x<0,3,18))
        land.lay(lambda x,y,z,steep: "grass",far_reach=60)
        sea(self.w,5,-112,64,112,160,cell=48,tex="river")
        house(self.w,(72,232,18),(16,16))
        rows = self.w.write(None).splitlines()
        i = next(i for i,r in enumerate(rows) if r.startswith("map "))
        width,height,step,x0,y0 = map(int,rows[i].split()[1:])
        grid = [row.split()[1] for row in rows[i+1:]]
        self.assertEqual((len(grid),len(grid[0]),step),(height,width,16))

        def at(x,y):
            """Read a ground location using the southwest origin in the raw file."""
            return int(grid[(y-y0)//step][(x-x0)//step])

        self.assertEqual(at(-56,104),1)
        self.assertEqual(at(8,104),2)
        self.assertEqual(at(72,104),6)
        self.assertEqual(at(72,232),7)
        self.assertEqual(at(-56,232),3)

    def test_station(self):
        """The style must bind the bulbs, roof and nearby pavement in either build order."""
        self.w.style = 17
        style = station(self.w,self.r,120,2,-1,True)
        self.assertEqual(self.w.style,17)
        self.assertEqual(cost(self.w),(44,19))
        self.assertFalse(any(name.endswith("_off") for name in self.w.tex),
                         "a dark station uses the same pictures as a lit one")
        self.assertEqual(len(self.w.lights[("station","station_2"),style]),7)
        self.assertEqual(self.w.things[0][-1][:5],(2,1,1200,600,130))
        self.w.style = 0
        surface(self.w,self.r)
        styles = {k[1] for k,group in self.w.illuminated_faces().items() for face in group if face[1]&ROAD}
        self.assertEqual(styles,{0,130})
        self.assertEqual(self.w.write(None),self.w.write(None))

    def test_posts(self):
        """Thin supports retain their light and collision after simplification."""
        lamps(self.w,self.r,1,s0=1,s1=40)
        self.assertEqual(cost(self.w),(4,0))
        self.assertEqual(len(self.w.blocks),1)
        self.assertEqual(sum(map(len,self.w.lights.values())),1)
        rail(self.w,self.r,-1,0,16)
        self.assertEqual(cost(self.w),(12,1))

    def test_gate(self):
        """The removable face and block must point to the same gate thing."""
        barrier(self.w,self.r,120,"net","mesh")
        barrier(self.w,self.r,160,"timber","boards",x=2,wide=8)
        self.assertIsNone(self.w.group)
        self.assertEqual(self.w.faces["net",][0][1],BOTH|CLEAR)
        self.assertEqual([b[-2:] for b in self.w.blocks],[(2,"net"),(1,"timber")])
        self.assertEqual(self.w.blocks[1][3:5],(2,4))
        self.assertEqual([t[-1][:2] for t in self.w.things],[(4,2),(4,3)])
        self.assertIn("group net",self.w.write(None))

    def test_street(self):
        """The far skyline keeps each block, omitting its shop and neon."""
        row(self.w,self.r,1,20,54,["a"],[4],10,1,True,["l"],7)
        self.assertEqual(cost(self.w),(14,10))
        self.assertEqual(len(self.w.lights),2)
        gantry(self.w,self.r,100,"board_city",arrow="right")
        board(self.w,self.r,150,-1,"board_port")
        self.assertEqual(cost(self.w),(25,17))
        self.w.group = "show"
        film_wall(self.w,[0,240,10],[0,1,0])
        self.assertEqual(self.w.group,"show")
        screen = self.w.tex["screen_white"]
        self.assertEqual(self.w.faces["show",][0][0],screen)
        back = [q for k,group in self.w.faces.items() if len(k)==2 for q in group if q[0]==screen]
        self.assertEqual(len(back),1,"the slats must survive hiding the film group")
        self.assertTrue(np.all(back[0][3][:,1]>240))
        self.assertFalse(back[0][1]&FILM)
        film = [q for group in self.w.faces.values() for q in group if q[1]&FILM]
        self.assertEqual(len(film),1)
        self.assertTrue(np.all(back[0][3][:,1]-film[0][3][:,1] > .7),
                        "the slats and film must occupy different depth counts at 150 m")
        np.testing.assert_array_equal(film[0][4],[[0,72],[0,0],[128,0],[128,72]])
        before = cost(self.w)
        film_wall(self.w,[0,240,10],[0,-1,0],backing=False)
        self.assertEqual(cost(self.w),tuple(n+1 for n in before),"floating films have no backing")
        self.assertTrue(np.all(self.w.faces["show",][-1][3][:,1]==240))

    def test_scatter(self):
        """The entire plant, including its leaves, must miss the wider road."""
        self.r.widen(1,40,240,10)
        land = Land(self.w,lambda x,y: x*0)
        n = scatter(self.w,land,"fir",(6,10),lambda x,y,z: 90<y<190,120,40,7)
        near,far = cost(self.w)
        self.assertEqual(near,2*n)
        self.assertTrue(0<far<near)
        for group in self.w.faces.values():
            for _,flags,_,p,_ in group:
                self.assertEqual(flags,CLEAR|BOTH)
                self.assertTrue(p[:,0].min()>16 or p[:,0].max()<-6)


if __name__ == "__main__":
    unittest.main()
