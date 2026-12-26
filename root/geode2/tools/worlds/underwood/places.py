"""The survey walk. Cameras are recorded at foot level as x,y,z,yaw,pitch.
The first eleven are the views at the posts. The last four are the turns
where a change of elevation reveals the next destination.
"""
import worldkit as k

# Keep the survey camera beside each model, out of its solid silhouette.
POSTS = ((52,58,188),(90,50,168),(90,30,126),(50,28,112),(46,28,77),
         (86,50,78),(136,30,83),(174,41,103),(166,59,151),(120,28,139),(117,73,121))
VIEWS = (
    (51,58,190,0,-15),       # stair cheeks, broken span, opening under the eave
    (91,50,166,-88,38),      # tile ring, dry feeder, lost roof panel
    (92,30,128,-162,-5),     # gate pier, covered well, red canopy
    (53,28,114,-135,8),      # cut bank, low pale cap, lit stem
    (47,28,76,90,-8),        # colony, split door, stream walk
    (89,51,77,52,12),        # blue lip, root crossing, tree fork
    (131,29,84,4,3),        # compacted bed, lit bend, breach
    (175,41,101,132,9),      # table, shelves, interrupted upper floor
    (168,59,152,-50,20),     # chimney, earth rim, silo crown
    (122,28,141,-90,7),      # paving, two knees, shutter seam
    (121,73,122,95,16),       # resting ledge, stump, open stair
    (49,58,184,-38,5),       # broken parapet, terraces, high seam
    (76,67,175,-46,-21),     # coping, glass, distant root
    (62,65,60,51,5),         # cap, hanging limbs, far crown
    (120,80,131,-90,12),     # last tread, crystal, sky through branches
)


def cache(w, x, y, z):
    """Recess a find two blocks below the lip. A worn foothold gets out again."""
    k.brick(w,(x-1,y,z-1),(x+1,y+1,z+1),"air")
    k.brick(w,(x-1,y-1,z-1),(x+1,y-1,z+1),"old_tile")
    k.brick(w,(x+1,y,z-1),(x+1,y,z+1),"old_slab")


def build(w):
    """Use zero-based destination records. All links land on the other
    world's start until the return marks of those worlds have been placed.
    """
    # Recessed seed trays. The game grows the pods into free spaces
    # pointing down into the tray so their shoots never obstruct the path.
    for x,y,z in ((68,35,110),(51,35,106),(117,28,117),(115,80,130)):
        k.brick(w,(x-1,y-2,z-1),(x+2,y-1,z),"old_slab")
        k.brick(w,(x-1,y,z-1),(x+2,y+2,z),"air")
        w.mark("signal",x,y,z,number=20)
    # Where each sun waits for a root: the earth in the three stumps.
    for n,(x,y,z) in enumerate(((91,51,160),(62,65,60),(183,45,126)),81):
        w.mark("signal",x,y,z,number=n)
    for n,(x,y,z) in enumerate(POSTS,1):
        yaw = VIEWS[n-1][3]
        w.mark("lamp",x+.5,y,z+.5,yaw=yaw,number=n,next=n+1 if n<11 else 0)
    for n, (x,y,z) in enumerate([(51,58,188),(89,30,126),(45,28,77),(88,50,78),
                                (175,41,103),(121,28,138),(124,80,123)],1):
        w.mark("flower",x+.5,y,z+.5,number=n)
    w.mark("keepsake",94.5,40,141.5,number=1)
    w.mark("shard",92.5,50,165.5,scene=2)
    w.mark("shard",120.5,28,136.0,scene=3)
    w.mark("exit",34.5,58,191.5,world="island")
    w.mark("exit",120.5,81,104.5,world="island")
    w.mark("exit",69.5,49,23.5,world="still_sea",yaw=90)
    w.mark("exit",68.5,24,57.5,world="nursery")
    w.mark("creature",154.5,35,81.5,kind=2,yaw=90)
    w.mark("creature",125.5,94,116.5,kind=3)
    for x,y,z in ((87,56,64),(56,54,57)):
        w.mark("spawner",x+.5,y,z+.5,kind=1,count=2)
    w.mark("spawner",46.5,28,82.5,kind=1,count=1)
    # Three sunken caches are only visible from their rims.
    high = [(95,27,133),(173,58,103),(126,79,111)]
    for p in high[1:]:
        cache(w,*p)
    # Two footholds below the ridge of the tiled roof and a wet rung inside
    # the well leave a return climb even without the ability to plant.
    k.ladder(w,(174,58,103),4)
    k.ladder(w,(94,26,133),6)
    k.brick(w,(184,71,132),(186,71,133),"old_carved")
    # A low entrance under the bed, the cellar, two hollow roots, a high
    # spillway, the reverse of the eaves and an upper ledge in the silo.
    finds = [(79,56,198),(61,40,161),(116,34,135),(119,36,103),(69,49,31),
             (83,62,155),(186,72,132),*high]
    for n,(x,y,z) in enumerate(finds,1):
        w.mark("mote",x+.5,y,z+.5,number=n)
