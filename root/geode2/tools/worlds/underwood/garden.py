"""Five worn steps in the hillside. A repeating pale stone edge leads the
eye from the broken walk to the planting ring, then to the glasshouse.
"""
import worldkit as k
from .land import pad

B = k.brick


def bed(w, x, y, z, width, depth, along=False):
    """A low coping around furrows, with missing stakes and a cut for water."""
    B(w, (x,y,z), (x+width,y,z+depth), "old_slab")
    B(w, (x+1,y,z+1), (x+width-1,y,z+depth-1), "humus")
    for i in range(2, (depth if along else width)-1, 2):
        a, b = (0, i) if along else (i, 0)
        B(w, (x+a,y,z+b), (x+(width-1 if along else a),y,z+(b if along else depth-1)), "loam")
    for a,b,h in [(0,0,2),(width,depth,1),(0,depth,1)]:
        B(w,(x+a,y+1,z+b),(x+a,y+h,z+b),"beam")


def ring(w, x, y, z, radius=2):
    """Leave the central square free to plant, with four darker compass stones."""
    w.fill(k.cylinder((x,y-1,z),(x,y,z),radius+.55), "old_slab")
    for dx,dz in ((1,0),(-1,0),(0,1),(0,-1)):
        p = (x+radius*dx,y,z+radius*dz)
        B(w,p,p,"old_carved")
    B(w,(x,y,z),(x,y,z),"loam")


def sun(w, x, y, z, region):
    """Hang a faceted green bud. The lowest crystal is directly on the growth
    axis. Dry streamers on either side show the missing length of the supply.
    """
    w.fill(k.ellipsoid((x,y+2,z),(2.6,2.5,2.6)), "crystal_green")
    for dx,dz,h in ((-2,0,5),(2,1,3),(0,-2,4)):
        w.fill(k.cone((x+dx,y+2,z+dz),(x+dx*1.5,y+6,z+dz*1.5),1.2,.5),"crystal_green")
        B(w,(x+dx,y-h,z+dz),(x+dx,y+1,z+dz),"deadwood")
    # What is left of the old root, a split tube around the growth axis. The
    # living one touches its inside even when the last length ends short of
    # the crystal. The side to the south stays open so the star shows.
    for dx,dz,h in ((-1,0,6),(1,0,3),(-1,-1,5),(0,-1,7),(1,-1,4)):
        B(w,(x+dx,y-h,z+dz),(x+dx,y+1,z+dz),"deadwood")
    B(w,(x,y,z),(x,y+1,z),"star")
    w.mark("sun",x+.5,y,z+.5,region=region)


def stump(w, x, y, z, side="n", left=3, right=2):
    """The foot of the root that once fed the sun above, broken off in the
    middle of a planting ring. Where its heart was there is earth. Only two
    splinters still stand, at the corners of the side from which nobody
    comes: a wall beside the earth would catch the seed, and the shoot would
    leave sideways; one before it would hide it.
    """
    B(w,(x-1,y,z-1),(x+1,y,z+1),"deadwood")
    B(w,(x,y,z),(x,y,z),"loam")
    corners = {"n": ((-1,-1),(1,-1)), "s": ((-1,1),(1,1)), "w": ((-1,-1),(-1,1))}[side]
    for (dx,dz),h in zip(corners,(left,right)):
        B(w,(x+dx,y+1,z+dz),(x+dx,y+h,z+dz),"deadwood")


def lip(w):
    """Frame the far trunk in a short mine mouth. Broken stair cheeks stop at
    the seed. The roots on the near face offer a way back from the catch basin.
    """
    w.fill(k.ellipsoid((35,56,191),(15,20,18)), "mudstone")
    w.fill(k.ellipsoid((38,59,200),(12,12,13)), "rind_green")
    k.gallery(w, [(30,58,193),(38,58,190),(48,58,189)], 7, 7)
    B(w,(39,58,185),(55,66,192),"air")
    B(w,(45,58,181),(55,65,185),"air")
    B(w,(35,57,187),(54,57,191),"old_slab")
    for x in (39,45):
        for z in (185,193):
            B(w,(x,58,z),(x,63,z),"beam")
        B(w,(x,64,185),(x,64,193),"deadwood")
    for x in (54,64):
        B(w,(x,49,181),(x,57,200),"old_brick")
        B(w,(x,57,187),(x,57,191),"old_slab")
        for z in (186,192):
            B(w,(x,58,z),(x,58,z),"old_carved")
    for z in (181,200):
        B(w,(55,49,z),(63,52,z),"old_brick")
    B(w,(54,57,189),(54,57,189),"seed")
    w.mark("seed",54,57,189,dir=0)
    k.ladder(w,(55,50,195),8,"oldroot")
    k.ladder(w,(55,50,185),8,"oldroot")
    for x,z,h in [(57,186,2),(60,191,1),(61,192,2),(60,187,1)]:
        B(w,(x,50,z),(x,49+h,z),"old_slab")
    # Catch the player on either side without adding a walkable bypass.
    for z in (181,200):
        B(w,(55,50,z),(63,54,z),"old_brick")
        B(w,(40,58,z),(58,60,z),"old_brick")
        B(w,(40,61,z),(58,61,z),"old_slab")
    B(w,(49,57,181),(53,57,183),"mossrock")
    k.root(w,[(36,73,198),(47,69,199),(49,62,196),(48,55,201)],2,1,"log",0)


def strongbox(w):
    """Set a glazed strongbox into the first landing. It faces the return
    from the bridge. Even a dig round the back meets the same iron wall.
    """
    B(w,(48,57,193),(53,62,198),"iron")
    B(w,(49,58,194),(52,61,197),"air")
    B(w,(49,58,193),(52,60,193),"wired_glass")
    B(w,(49,61,193),(52,61,193),"brass")
    for x in (49,52):
        B(w,(x,61,197),(x,61,197),"lantern")
    w.mark("mote",50.5,58,196.5,number=11)


def shed(w):
    """A low lean-to faces the crossing. The bench and the bed stand under
    the sound half of the roof. A broken eave admits light onto the planter.
    """
    B(w,(70,57,191),(82,57,200),"planks")
    for x in (70,76,82):
        for z in (191,200):
            B(w,(x,58,z),(x,63,z),"beam")
    for x in (70,82):
        B(w,(x,58,192),(x,61,199),"planks")
        B(w,(x,60,194),(x,61,196),"air")
    B(w,(70,58,200),(82,62,200),"old_plaster")
    for z in range(190,202):
        h = 65-(z-190)//3
        B(w,(69,h,z),(83,h,z),"old_roof" if z%3 else "beam")
    # Seat every stepped course on a purlin and tie the lean-to to the
    # three frames. Adjacent terraces of roof tiles only meet at a corner.
    for z in (192,195,198):
        y = 64-(z-190)//3
        B(w,(70,y,z),(82,y,z),"beam")
    for x in (70,76,82):
        B(w,(x,63,191),(x,64,191),"beam")
    B(w,(69,63,190),(72,66,193),"air")
    B(w,(71,58,193),(74,58,194),"old_brick")
    B(w,(71,59,193),(73,59,193),"seed")
    # A board keeps the stock from sprouting into the roof.
    B(w,(71,58,195),(74,60,195),"planks")
    B(w,(71,60,193),(74,60,194),"planks")
    B(w,(74,59,193),(74,59,194),"planks")
    # A pod on the west end of the bench shows its eye to the crossing.
    B(w,(69,57,191),(69,58,191),"old_brick")
    B(w,(69,59,191),(69,59,191),"seed")
    # The far side is visible across the gap before the player crosses it.
    B(w,(64,58,187),(64,58,187),"lantern")
    B(w,(71,61,191),(71,61,191),"lantern")
    B(w,(81,58,192),(81,60,194),"shelf")
    B(w,(78,58,197),(80,58,198),"air")
    B(w,(79,57,198),(79,57,198),"air")
    B(w,(79,56,196),(79,56,198),"air")
    B(w,(79,57,196),(79,57,197),"air")
    B(w,(79,56,196),(79,56,196),"planks")
    w.mark("prop",79.5,58,198.5,model="bed",yaw=90)
    w.mark("prop",73.5,58,198.5,model="small_table")
    w.mark("prop",74.5,58,197.5,model="stool")
    # The paving pattern recurs in the glasshouse and on the high cap.
    B(w,(62,50,176),(89,66,177),"old_brick")
    B(w,(62,66,176),(89,66,177),"old_carved")
    for x in (64,70,78,86):
        B(w,(x,58,178),(x,65,178),"old_pillar")
    # The same sign as under the bud in the glasshouse, here for the first
    # time: something grew up this wall, and its two ends are still there.
    ring(w,74,57,180)
    stump(w,74,57,180,"s",2,1)
    B(w,(74,58,177),(74,65,177),"old_tile")
    B(w,(66,66,174),(86,66,176),"old_slab")
    B(w,(66,50,174),(86,65,176),"old_brick")
    bed(w,66,57,182,4,4)
    bed(w,80,57,181,6,6)
    B(w,(86,58,191),(86,59,199),"deadwood")
    B(w,(87,58,193),(87,58,195),"oldroot")
    # A sunken catch bed under the parapet protects the view to the tree.
    pad(w,(42,169),(63,181),49)
    B(w,(42,50,169),(63,54,169),"old_brick")
    B(w,(42,50,170),(42,54,181),"mudstone")
    B(w,(43,50,180),(54,57,182),"mudstone")
    B(w,(43,57,180),(54,57,181),"mossrock")
    B(w,(54,50,180),(54,57,181),"old_brick")
    B(w,(42,58,180),(58,64,181),"air")
    B(w,(40,53,169),(44,65,184),"mudstone")
    B(w,(45,55,178),(46,61,184),"mossrock")
    k.ladder(w,(49,50,179),8,"oldroot")
    B(w,(63,50,169),(63,55,180),"old_brick")
    B(w,(58,50,181),(63,54,181),"old_brick")
    B(w,(58,58,181),(58,59,181),"old_brick")
    # A windbreak holds the loose edge above the lower court.
    B(w,(88,58,177),(89,62,202),"old_brick")
    B(w,(88,63,177),(89,63,202),"old_carved")
    B(w,(64,58,201),(88,62,202),"mudstone")
    for z in (181,200):
        B(w,(59,55,z),(65,59,z),"old_brick")
        B(w,(58,55,z),(58,57,z),"old_brick")
        B(w,(59,60,z),(65,60,z),"old_slab")
    B(w,(64,58,178),(65,62,181),"old_brick")


def glasshouse(w):
    """Tall north lights between the ribs. One pitched roof panel has slid
    down onto the east bed and the entire bay over the stump is open.
    """
    B(w,(83,49,152),(99,49,167),"old_tile")
    for x in (83,99):
        B(w,(x,50,152),(x,51,167),"old_brick")
        B(w,(x,52,152),(x,60,167),"glass")
    for z in (152,167):
        B(w,(83,50,z),(99,51,z),"old_brick")
        B(w,(83,52,z),(99,59,z),"glass")
        for x in range(83,100):
            h = 69-abs(x-91)
            B(w,(x,60,z),(x,h,z),"glass")
            if x in (83,88,94,99):
                B(w,(x,50,z),(x,h,z),"beam")
    for z in range(152,168):
        rib = z in (152,157,162,167)
        for x in (83,99):
            if rib:
                B(w,(x,50,z),(x,61,z),"beam")
        for x in range(82,101):
            h = 69-abs(x-91)
            if (157 <= z <= 162 and x >= 87) or (x > 95 and z < 156):
                continue
            B(w,(x,h,z),(x,h,z),"beam" if rib or x in (83,91,99) else "glass")
    for z in (152,167):
        B(w,(89,50,z),(93,55,z),"air")
        B(w,(88,56,z),(94,56,z),"old_carved")
    # Earth is still exposed on the sound side of the house.
    B(w,(84,49,153),(88,49,166),"loam")
    B(w,(94,49,159),(98,49,166),"humus")
    bed(w,96,49,154,2,4,True)
    B(w,(67,50,174),(68,58,176),"mudstone")
    # The lost west gable leaves a diagonal view from the arrival lip.
    B(w,(62,59,174),(68,68,177),"air")
    B(w,(64,59,178),(65,63,181),"air")
    B(w,(64,58,174),(68,60,177),"old_brick")
    B(w,(64,61,174),(68,61,177),"old_carved")
    B(w,(64,58,178),(65,61,181),"old_brick")
    B(w,(64,62,178),(64,65,178),"air")
    B(w,(82,59,161),(88,70,168),"air")
    B(w,(83,58,167),(88,58,167),"beam")
    B(w,(62,59,174),(63,67,178),"air")
    B(w,(98,52,155),(99,56,161),"air")
    for i in range(5):
        B(w,(97-i,50+i,155),(97-i,50+i,157),"beam" if i in (0,4) else "glass")
    # The fallen roof panel rests against two intact braces.
    for z in (155,157):
        B(w,(93,50,z),(93,54,z),"beam")
        B(w,(95,50,z),(95,52,z),"beam")
    B(w,(96,63,156),(98,63,156),"beam")
    B(w,(98,61,156),(98,63,156),"beam")
    ring(w,91,50,160,3)
    # Players come in by the south door and through the broken north wall.
    stump(w,91,50,160,"w")
    sun(w,91,64,160,1)
    # The way on into the wood is barred, and the bars show for what: one
    # dark star. Everything that is needed stands in the house.
    B(w,(89,50,152),(93,55,152),"grating")
    B(w,(90,52,152),(92,54,152),"old_carved")
    B(w,(91,53,152),(91,53,152),"star_out")
    # An unglazed niche above the west bed. A seed against the loam
    # puts the player on the sill just under the roof find.
    B(w,(80,49,157),(80,49,157),"loam")
    B(w,(81,58,156),(82,58,158),"planks")
    B(w,(82,59,158),(82,59,158),"glowcap")
    B(w,(82,58,155),(82,61,155),"beam")
    # The feeder descends from the rind through the missing roof bay.
    w.fill(k.tube([(88,103,162),(85,88,159),(89,78,159),(91,68,160)],2.6,1), "deadwood")
    B(w,(78,49,168),(96,49,170),"old_slab")
    B(w,(91,49,150),(95,49,151),"old_slab")
    B(w,(57,49,155),(61,49,165),"humus")
    for z in (155,160,165):
        B(w,(59,50,z),(59,52,z),"deadwood")
    B(w,(58,51,155),(59,51,166),"deadwood")


def balcony(w):
    """Both walls meet at the same overlook. Keep the stairs between the
    climber and the glowing gable, ending at the open south door.
    """
    # A full-height return along the east side catches a misplaced seed.
    B(w,(88,62,177),(89,66,202),"old_brick")
    B(w,(87,66,174),(89,66,202),"old_slab")
    B(w,(89,67,174),(89,68,202),"old_carved")
    for z in (176,183,190,197):
        B(w,(89,68,z),(89,68,z),"glowcap")
    B(w,(64,63,201),(88,66,202),"old_brick")
    B(w,(64,67,202),(89,68,202),"old_carved")
    # Catch a climber still holding forward before the shed roof drops
    # away. The clear walk between the rails leads to the east corner.
    B(w,(66,66,200),(86,66,200),"old_slab")
    B(w,(66,67,200),(86,70,200),"grating")
    for x in (75,81,86):
        B(w,(x,69,200),(x,69,200),"glowcap")
    B(w,(64,67,195),(64,68,202),"old_carved")
    B(w,(64,61,195),(64,66,201),"old_brick")
    B(w,(68,66,174),(88,66,179),"old_slab")
    B(w,(72,58,178),(76,65,179),"old_tile")
    # Too high above the splinters to be reached from them.
    for x,h in ((73,65),(75,66)):
        B(w,(x,h,180),(x,67,180),"deadwood")
    B(w,(76,58,180),(76,58,180),"glowcap")
    # Bars in the wall. Behind them, two steps down, stands the glasshouse
    # with what drips in it: seen from the first yard, reached over the wall.
    B(w,(80,58,174),(86,62,177),"air")
    B(w,(80,58,176),(86,62,176),"grating")
    for x in (79,87):
        B(w,(x,58,177),(x,63,178),"old_pillar")
    B(w,(79,63,177),(87,63,177),"old_carved")
    B(w,(68,67,174),(68,68,179),"old_carved")
    B(w,(68,67,174),(71,68,174),"old_carved")
    B(w,(77,67,174),(88,68,174),"grating")
    B(w,(72,67,174),(76,73,179),"air")
    # Broad first flight, a level turn, then a traverse across the glass.
    for z in range(169,175):
        h = 66 - (174-z)
        B(w,(72,49,z),(76,h-1,z),"old_brick")
        B(w,(72,h,z),(76,h,z),"old_slab")
        B(w,(71,49,z),(71,h+2,z),"old_carved")
        B(w,(77,49,z),(77,h,z),"old_carved")
        B(w,(77,h+1,z),(77,h+2,z),"grating")
    B(w,(71,49,167),(76,63,167),"old_carved")
    for x in range(72,89):
        h = 61-max(0,x-76)
        B(w,(x,49,168),(x,h,170),"old_brick")
        B(w,(x,h,168),(x,h,170),"old_slab")
        B(w,(x,h+1,168),(x,68,170),"air")
        if x>76:
            B(w,(x,49,171),(x,h+2,171),"old_carved")
            B(w,(x,49,167),(x,h+2,167),"old_carved")
        if x in (74,79,84):
            B(w,(x,h+2,167),(x,h+2,167),"glowcap")
    # The return through the bars meets the long flight at its own
    # height. Flare the bridge to the full width of the gate, with a
    # low parapet on each side over the catch bed.
    B(w,(80,56,172),(86,57,174),"old_slab")
    B(w,(80,57,171),(81,57,171),"old_slab")
    B(w,(80,58,171),(81,61,171),"air")
    B(w,(82,57,171),(86,58,171),"old_carved")
    for x in (79,87):
        B(w,(x,56,172),(x,59,173),"old_pillar")
        B(w,(x,59,173),(x,59,173),"old_window")
    B(w,(80,57,174),(86,57,178),"old_slab")
    for x in (80,86):
        B(w,(x,62,177),(x,62,177),"old_window")
    # A border of teal light picks out the shoulder and pitch of the roof.
    for x in range(83,89):
        B(w,(x,58,167),(x,69-abs(91-x),167),"beam" if x in (83,88) else "glass")
    for x in (84,87,89,91,93,95,98):
        h = 69-abs(91-x)
        B(w,(x,h,167),(x,h,167),"glowcap")
    for x in (88,94):
        B(w,(x,56,167),(x,56,167),"lantern")
    # A low west wing brings the roof into the climber's view. Its lit
    # ridge steps up towards the missing bay around the hanging bud.
    for x in range(75,84):
        h = 66 - abs(x-79)
        for z in range(155,166):
            rib = z in (155,160,165)
            B(w,(x,h-1,z),(x,h,z),"beam" if rib else "glass")
        B(w,(x,50,165),(x,h-1,165),"glass")
        B(w,(x,50,155),(x,h-1,155),"glass")
        if x%2:
            B(w,(x,h,165),(x,h,165),"glowcap")
    for z in (155,160,165):
        B(w,(75,50,z),(75,62,z),"beam")
        B(w,(79,62,z),(79,65,z),"beam")
        B(w,(79,61,z),(79,61,z),"lantern")
    B(w,(80,63,165),(81,64,165),"glass")
    # A broken skylight gives the shoot, and a climber on either side,
    # room to emerge onto a maintenance platform above the sill.
    B(w,(79,62,156),(83,67,158),"air")
    B(w,(81,61,156),(83,61,158),"planks")
    B(w,(83,62,155),(83,64,155),"air")
    B(w,(76,50,165),(78,55,165),"air")
    # The arch into the wing has the same bars and the same dark star as the
    # north door, or one strolls past what stands in the house.
    B(w,(83,50,158),(83,51,160),"grating")
    B(w,(83,52,158),(83,54,160),"old_carved")
    B(w,(83,53,159),(83,53,159),"star_out")
    # Whoever drops into the slot along the south wall comes out in the house.
    B(w,(78,50,166),(78,57,166),"old_brick")
    B(w,(83,50,166),(83,52,166),"air")
    B(w,(91,56,167),(91,56,167),"glowcap")
    # Echo the first planting place. Even after using all the shed seeds
    # the player can take one here, next to the broken root. The board on
    # top keeps them small: grown out they look like the thing to climb.
    B(w,(95,50,163),(95,50,165),"old_brick")
    B(w,(96,50,163),(96,52,165),"planks")
    B(w,(95,52,163),(95,52,165),"planks")
    B(w,(95,51,163),(95,51,164),"seed")
    B(w,(95,51,165),(95,51,165),"glowcap")


def court(w):
    """The lower garden follows a dry channel from a scalloped fountain to
    a covered well. At the bend a stair descends into the retaining wall.
    """
    for x,z in ((53,139),(60,139),(90,139),(56,130),(74,130)):
        bed(w,x,39 if z>137 else 29,z,5,7)
    ring(w,77,39,144,4)
    w.fill(k.cylinder((77,40,144),(77,41,144),3.5),"old_slab")
    w.carve(k.cylinder((77,41,144),(77,42,144),2.6))
    B(w,(77,41,144),(77,44,144),"old_pillar")
    B(w,(76,44,143),(78,44,145),"old_carved")
    B(w,(77,39,138),(77,41,141),"air")
    B(w,(77,38,138),(77,38,141),"old_tile")
    w.fill(k.cylinder((95,29,133),(95,31,133),3),"old_brick")
    w.carve(k.cylinder((95,26,133),(95,32,133),2))
    k.ladder(w,(94,26,133),6,"ropework")
    for x in (59,67):
        for z in (125,131):
            k.pillar(w,(x,30,z),5,0)
    for i in range(5):
        B(w,(58+i,35+i,124+i),(68-i,35+i,132-i),"old_roof")
    k.arch(w,(86,30,124),(94,30,124),8)
    # The first eater settles just beyond the shadow of the arch.
    # Retreating to the bright post shakes it off.
    w.region[70:87,119:137] = 2
    B(w,(71,34,123),(81,35,138),"planks")
    for x in (71,77,81):
        B(w,(x,30,124),(x,34,124),"beam")
        B(w,(x,30,135),(x,34,135),"beam")
    B(w,(78,29,128),(78,30,128),"old_slab")
    B(w,(78,31,128),(78,31,128),"glowcap")
    # Cellar opening set behind the beds, visible from the first flight.
    B(w,(55,40,150),(63,45,162),"air")
    B(w,(55,39,150),(63,39,162),"old_tile")
    for z in (151,156,161):
        B(w,(55,45,z),(63,45,z),"beam")
    B(w,(55,40,157),(56,42,161),"shelf")
    B(w,(58,40,161),(58,40,161),"glowcap")
    # A second optional lift to the open side of the cellar rafters.
    B(w,(60,49,155),(62,49,155),"loam")
    B(w,(62,50,155),(62,59,155),"beam")
    B(w,(60,59,155),(62,59,157),"planks")
    B(w,(62,60,156),(62,60,156),"glowcap")
    B(w,(62,60,157),(62,60,157),"seed")
    # A little water remains behind the old sill.
    B(w,(91,38,141),(95,39,145),"clay")
    B(w,(92,39,142),(94,39,144),"water")


def recover(w):
    """A line of living rungs marks each retaining wall from below.
    Leave the front and the sides clear and the top flush with the walk
    behind it: the lights are set into the wall beside the rungs.
    """
    for x,z,foot,lip,dx,dz in (
        (93,177,29,50,0,1), (101,177,29,50,0,1),
        (104,158,28,50,1,0), (104,168,28,50,1,0),
        (74,203,27,69,0,1), (86,203,27,69,0,1),
        (51,158,26,50,-1,0), (48,143,26,40,-1,0),
        (57,137,27,40,0,-1), (95,137,28,40,0,-1),
        (65,149,39,50,0,-1), (92,149,39,50,0,-1)):
        B(w,(x,foot-2,z),(x,lip-1,z),"oldroot")
        B(w,(x,lip,z),(x,lip+3,z),"air")
        B(w,(x+dx,foot,z+dz),(x+dx,lip+3,z+dz),"air")
        for h in range(foot+1,lip,9):
            B(w,(x+dz-dx,h,z+dx-dz),(x+dz-dx,h,z+dx-dz),"glowcap")
    # The sloping banks hide the lowest rungs. Repeat the lights at
    # eye level on the approach from the wood and the south tunnel.
    # (In the wall, like the others: beside the rungs they stop a climber.)
    for x,y,z in ((103,31,159),(103,31,169),(75,33,202)):
        B(w,(x,y,z),(x,y,z),"glowcap")
    # The eastern buttress reaches the gallery here. Let the last few
    # paces run under it in the glow of the high ladder.
    B(w,(85,29,204),(87,29,207),"clay")
    B(w,(85,30,204),(87,34,207),"air")
    B(w,(85,31,204),(85,31,204),"glowcap")
    # Walk round the corner towards the two tall return roots.
    for z in (180,185,190):
        B(w,(89,27,z),(89,57,z),"old_brick")
        B(w,(90,31,z),(90,31,z),"glowcap")
    for x,z in ((55,185),(55,195),(49,179)):
        B(w,(x,51,z+1),(x,51,z+1),"glowcap")
    # Tall planters stop an accidental step off the east and south sides.
    B(w,(103,50,150),(103,51,175),"old_brick")
    B(w,(90,50,176),(103,51,176),"old_brick")
    for x in (93,101):
        B(w,(x-1,50,176),(x+1,51,176),"air")
    for z in (158,168):
        B(w,(103,50,z-1),(103,51,z+1),"air")


def build(w):
    """Leave a clear line across the landing and both garden doors."""
    pad(w,(99,150),(103,176),49)
    lip(w)
    strongbox(w)
    shed(w)
    glasshouse(w)
    balcony(w)
    court(w)
    recover(w)
    # Small pockets of light draw the eye to the bed and the far sill.
    for x,y,z in [(71,59,194),(76,58,179),(87,50,166),(59,53,160),(77,45,144)]:
        B(w,(x,y,z),(x,y,z),"glowcap")
    for x in (68,78):
        B(w,(x,59,178),(x+1,61,178),"old_slab")
        B(w,(x,62,178),(x+1,62,178),"old_carved")
    k.cluster(w,(54,49,171),height=6,count=4)
