"""Common assertions for authored levels. Test camera access and travel
only after applying the intended changes to gates, bridges and water.
"""
from math import dist
import numpy as np
from . import routes
from .checks import CLEAR
from .terrain import SOLID, shift


class Survey:
    """Mix these checks into each level's unittest fixture."""

    def walk(self, w):
        """Keep one-way drops visible even on routes opened later."""
        g = routes(w)
        traps = g.positions[g.reachable & ~g.returns]
        self.assertEqual(len(traps), 0, f"no return in {w.name} at {traps[:6]}")
        return g

    def survey(self, w, views, posts, motes):
        """Check the actual entry offset in realm_enter and every camera foot cell."""
        for mask in (SOLID[w.type], CLEAR[w.type], ~CLEAR[w.type] & (w.type != 0)):
            runs = (mask & ~shift(mask,2,1)).sum(axis=2)
            self.assertLessEqual(runs.max(),7,f"{w.name} overfull at {np.argwhere(runs>7)[:4]}")
        for kind,ids in (("lamp",posts),("mote",range(1,motes+1))):
            self.assertEqual(sorted(m.params[0] for m in w.marks if m.kind==kind),list(ids))
        for m in w.marks:
            if m.kind=="lamp":
                x,y,z = map(int,(m.x,m.y,m.z))
                solid = SOLID[w.type[x:x+3,z,y-1:y+3]]
                self.assertTrue(solid[:,0].all() and not solid[:,1:3].any() and not solid[0,3],
                                f"{w.name} {m.label} blocked post or arrival")
        for x,y,z,_,_ in views:
            self.assertFalse(SOLID[w.type[x,z,y:y+2]].any(),f"{w.name} camera in wall at {x,y,z}")

    def guidance(self, w):
        """A spark can branch at a junction. Every post needs a lead from
        the entrance, with no jump longer than sixty metres between posts.
        """
        posts = {m.params[0]:m for m in w.marks if m.kind=="lamp"}
        reached = set()
        todo = [1]
        while todo:
            n = todo.pop()
            if n in reached:
                continue
            reached.add(n)
            m = posts[n]
            for j in filter(None,m.params[1:]):
                t = posts[j]
                self.assertLessEqual(dist((m.x,m.y,m.z),(t.x,t.y,t.z)),60,
                                     f"long spark from {n} to {j} in {w.name}")
                todo.append(j)
        self.assertEqual(reached,set(posts),f"unlinked posts in {w.name}")

    def destinations(self, w, g, views):
        """The open world needs all the recorded views and all player landmarks."""
        for m in w.marks:
            if m.kind in ("lamp","mote","exit","flower","keepsake","shard"):
                self.assertTrue(g.at(m.x,m.y,m.z),f"{w.name} cannot reach {m.label}")
        for x,y,z,_,_ in views:
            self.assertTrue(g.at(x,y,z),f"{w.name} camera unreachable at {x,y,z}")
