"""The same paths have to read in both evening and darkness. Camera positions
are at foot level, looking back at the beacon from successive points on the loop.
"""
import worldkit as k
from . import land, home, wood, coast, sea

SECTIONS = [((0,112),(239,112)),((120,0),(120,239)),((0,165),(239,165)),((82,0),(82,239))]
VIEWS = [(120,38,143,-90,27),(120,38,143,-129,1),(85,32,120,-14,22),
         (75,32,165,-45,17),(166,32,70,132,14),
         (116,38,153,-52,0),(121,40,134,92,9),(117,38,146,91,-4),(105,37,145,25,9),(120,52,122,91,-18),
         (82,39,104,-90,-10),(81,39,98,-90,-37),(84,31,90,86,-21),(89,39,104,55,6),(82,32,123,-86,14),
         (82,32,165,180,7),(64,32,165,-36,10),(160,34,120,0,17),(178,34,120,180,12),(177,60,119,-171,2),
         (159,40,80,-90,24),(158,32,72,-36,25),(118,40,62,-90,6),(118,40,49,90,11),(132,35,82,113,28)]


def build():
    """Grade the paths and establish the skyline before the small buildings."""
    w = k.World("island",seed=119)
    h = land.ground(w)
    w.mark("start",116.5,38,153.5,yaw=-55)
    land.beacon(w)
    home.house(w)
    home.garden(w)
    home.little_tree(w)
    wood.build(w,h)
    coast.jetty(w)
    coast.headland(w)
    coast.quarry(w)
    coast.circle(w)
    sea.build(w)
    lamps(w)
    return w


def lamps(w):
    """Set the unlit posts just beside the path, after all grading is done."""
    for i,(x,z) in enumerate(((96,132),(84,117),(85,105),(108,89),(120,67),(142,68),
                              (158,82),(150,105),(164,124),(140,135),(98,145),(76,164)),20):
        y = int(w.type[x,z,:44].nonzero()[0][-1])+1
        # The first three lead on from the house to the hollow tree, each to the next.
        w.mark("lamp",x+.5,y,z+.5,number=i,next=i+1 if i<22 else 0)
