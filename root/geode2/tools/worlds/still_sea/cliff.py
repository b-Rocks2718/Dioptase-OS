"""At the far end of the arches the white chalk gives way to a slate wall.
Two strings of ledges share one transverse cave and converge at a high spillway.
The dark trench on the seaward side is only visible from below the last arch.
"""
import numpy as np
import worldkit as k
from .basin import B, X, Z, dist


def wall(w):
    """Expose the cut ends of the strata. Let a few tall ribs cast shadows
    across long uninterrupted faces rather than roughening the whole wall.
    """
    edge = 184+np.maximum(0,abs(Z-130)-20)*.61+1.8*np.sin(Z*.34)
    crest = 105+.16*(X-194)-.18*abs(Z-130)+3*np.sin(Z/7)
    mass = ((X>=edge)&(abs(Z-130)<39)&(dist(120,120)<113))[...,None] & (k.Y<=crest[...,None])
    shelf = k.Y.astype(float)+2*np.sin(k.Z*.12)+.13*(k.X.astype(float)-190)
    w.fill(mass,"slate")
    w.fill(mass & ((shelf%18<3)|(shelf<56)),"chalk")
    for x,z,h in ((189,98,91),(182,105,79),(192,155,89),(188,159,71),(198,160,98)):
        w.fill(k.cone((x,15,z),(x-1,h,z),8,4),"slate")
        for y in range(50,h,13):
            w.fill(k.cylinder((x,y,z),(x,y+1,z),6),"chalk")
    # Several erosion holes are shallow and broad enough to turn round in.
    for z,y in ((99,71),(104,80),(108,89),(151,81),(152,60),(156,75)):
        w.carve(k.ellipsoid((186,y,z),(11,2.6,3.5)))
    for x,y,z in ((185,82,102),(186,79,155),(188,89,108)):
        k.cluster(w,(x,y,z),"blue",height=6,count=4,down=True)
    B(w,(176,18,126),(195,44,136),"chalk")
    B(w,(176,44,127),(190,44,130),"old_slab")
    # A submerged tread takes swimmers from the sea onto the quay.
    B(w,(175,42,127),(175,43,130),"old_slab")
    # The broken end of the eastern aqueduct is still visible in its cut.
    B(w,(182,54,118),(195,63,123),"air")
    B(w,(182,53,118),(195,53,123),"old_brick")


def climbs(w):
    """Each landing projects over the preceding fall. The stagger keeps a
    continuous face beside the player and an open lane for each new spring.
    """
    B(w,(181,4,114),(189,44,146),"chalk")
    # Two open spill faces clear the final aqueduct pier. The footholds
    # alternate along each edge so both climbs stay beside falling water.
    for z in (121,138):
        B(w,(178,13,z-1),(181,44,z+2),"chalk")
        B(w,(179,45,z),(180,100,z+1),"air")
        B(w,(179,44,z),(180,44,z+1),"old_window")
    B(w,(181,45,111),(191,102,148),"air")
    B(w,(189,42,111),(195,105,148),"slate")
    for h in (50,64,76,91):
        B(w,(189,h,111),(191,h+1,148),"chalk")
    for side in (-1,1):
        for i in range(10):
            h = 44+6*i
            z = 130+side*(12 if i%2 else 5)
            if i==9:
                z = 130+side*5
            B(w,(181,h-1,z-3),(189,h,z+3),"slate")
            B(w,(181,h,z-3),(188,h,z+3),"chalk")
            B(w,(187,h-3,z-2),(189,h-2,z+2),"slate")
            B(w,(181,h-1,z),(181,h-1,z),"barnacle")
            # Mark the alternating steps at the edge of the falling water.
            edge = z - 3*side if i%2 and i != 9 else z + 3*side
            B(w,(181,h-1,edge),(181,h-1,edge),"old_window")
            if i in (2,6):
                B(w,(181,h+1,z+side*2),(181,h+1,z+side*2),"barnacle")
    # Cut back the aqueduct end and light a continuous reference beside
    # each shaft. The two lanterns across the water mark the main landing.
    for z in (121,138):
        B(w,(178,45,z-2),(180,55,z+3),"air")
        edge = 120 if z==121 else 140
        # Open the bottom arch to the sea, exposing the water from
        # either angle. Pin the taller ribs to the two upper shelves.
        B(w,(178,67,edge),(178,100,edge),"old_pillar")
        for y in (67,97):
            B(w,(178,y,edge),(178,y+1,edge),"old_window")
        B(w,(178,67,z),(178,68,z+1),"lantern")
    # Close the foot-wide crack between the two chalk ledges. Keep
    # room for a planted root to reach the next shelf from below.
    B(w,(181,56,129),(188,56,131),"chalk")
    stairs(w)
    gallery(w)
    pools(w)
    runnel(w)
    # The old shelves at 87 and 93 ended against a blank wall. Carry the
    # last rise behind one continuous glass face up to the actual exit.
    for z in (121,138):
        B(w,(181,85,z-1),(181,97,z+2),"wired_glass")
        B(w,(182,85,z),(182,97,z+1),"tidestone")
        for h in range(86,98,3):
            B(w,(182,h,z),(182,h,z+1),"old_window")
    # The northern spillway already runs when the player arrives.
    B(w,(179,101,121),(180,101,122),"spring")


def stairs(w):
    """Two stairs rise to balconies either side of the falls. The nets on
    the outer lips give a first foothold on the higher, staggered shelves.
    """
    B(w,(179,44,123),(188,44,137),"old_slab")
    B(w,(179,45,123),(188,49,137),"air")
    B(w,(178,44,128),(184,44,129),"tidestone")
    B(w,(184,44,125),(185,44,135),"tidestone")
    for side in (-1,1):
        # Lay the foundation before cutting each tread and its headroom.
        B(w,(181,44,130+9*side),(188,50,130+15*side),"chalk")
        # Fill the void beside the stair and carry the outer abutment
        # right into the cliff. The old gaps had drops of six blocks
        # and no tread at sea level from which to get back up.
        B(w,(187,38,130+4*side),(188,54,130+15*side),"slate")
        end = 130+14*side
        B(w,(181,38,130+9*side),(188,49,end+side),"chalk")
        B(w,(181,50,end-3*side),(186,50,end),"old_slab")
        B(w,(181,38,end+side),(188,53,end+5*side),"slate")
        B(w,(181,49,end+side),(188,50,end+5*side),"chalk")
        B(w,(181,51,end),(186,52,end),"beam")
        B(w,(182,51,end),(185,51,end),"glass")
        for x in (181,186):
            B(w,(x,51,end),(x,53,end),"log")
            B(w,(x,53,end),(x,53,end),"old_window")
        # Pick out the rising edge on the solid flank of each stair.
        # Carry the end rail round the exposed corner up to the falls.
        B(w,(181,51,end-side),(181,52,end-2*side),"glass")
        B(w,(181,52,end-side),(181,52,end-2*side),"beam")
        for i in range(6):
            edge = 130+side*(5+i)
            B(w,(187,45+i,edge),(187,46+i,edge),"tidestone")
            B(w,(187,47+i,edge),(187,47+i,edge),"old_slab")
        for i in range(7):
            z = 130+side*(5+i)
            B(w,(183,40,z),(186,44+i,z),"old_slab")
            B(w,(183,45+i,z),(186,49+i,z),"air")
            B(w,(184,44+i,z),(185,44+i,z),"ivory")
            B(w,(183,44+i,z),(183,44+i,z),"old_window")
        z = 130+side*9
        # Turn the pale runner across the upper landing to the water.
        B(w,(181,50,z),(182,50,z+side*3),"tidestone")
        B(w,(181,50,z+side*2),(185,50,z+side*2),"ivory")
        B(w,(181,50,z),(181,50,z+side*2),"ivory")
        # Clear the three open approaches. The lantern used to obstruct the
        # forehead of anyone holding forward against the east face.
        B(w,(181,51,z),(183,55,z+side),"air")
        B(w,(181,56,z),(184,56,z+side),"old_slab")
        B(w,(181,56,z),(183,56,z),"air")
        B(w,(182,56,z+side),(182,56,z+side),"air")
        B(w,(182,51,z),(182,56,z),"ropework")
        B(w,(184,55,z-side),(184,55,z-side),"old_window")
        B(w,(181,56,z-side),(184,56,z-side),"old_slab")
        # The lower walk meets the same water flush with the quay.
        edge = 130+side*8
        B(w,(181,44,edge),(182,44,edge-side*4),"tidestone")
        B(w,(181,45,edge),(182,49,edge-side*4),"air")
        B(w,(181,44,edge),(181,44,edge),"lantern")
        B(w,(179,44,edge-side),(180,44,edge-side),"old_window")
        B(w,(179,45,edge-side),(180,49,edge-side),"air")
    # Branch the runner at the quay. Tide-blue leads to the base of
    # the climb while the broad ivory treads meet it six blocks up.
    B(w,(179,44,123),(180,44,128),"tidestone")
    B(w,(179,44,123),(180,44,123),"lantern")
    B(w,(181,44,123),(182,44,123),"old_window")
    B(w,(181,45,123),(182,50,125),"air")
    B(w,(181,44,124),(182,44,125),"old_slab")
    B(w,(182,45,124),(182,45,124),"old_slab")
    B(w,(182,45,123),(182,46,123),"old_slab")
    for z in (126,130,135):
        B(w,(175,41,z),(175,44,z),"ropework")


def pools(w):
    """The two slate pools are open to the sky. Four sources feed each
    shaft. A fifth sits in a separate shallow bowl at its lip.
    Leave headroom to step out beneath the sill on the top landing.
    """
    for z in (121,138):
        # Only the water column needs a roof. The single glass lintel
        # holds back the four mouths above without hiding the bowl ahead.
        B(w,(178,101,z-1),(185,106,z+2),"air")
        B(w,(178,101,z-1),(181,101,z+2),"slate")
        B(w,(179,101,z),(180,101,z+1),"air")
        B(w,(181,101,z),(181,101,z+1),"wired_glass")
        opening = 123 if z==121 else 137
        B(w,(181,101,opening),(181,101,opening),"air")
        for edge in (z,z+1):
            cap = 102 + np.flatnonzero(w.type[181,edge,102:] != 0)[0]
            B(w,(181,102,edge),(181,cap-1,edge),"old_pillar")
        B(w,(186,99,z-1),(189,105,z+2),"air")
        B(w,(181,98,z-1),(186,98,z+2),"old_slab")
        B(w,(181,99,z-1),(185,100,z+2),"air")
        B(w,(183,99,z-1),(185,99,z+2),"slate")
        B(w,(184,99,z),(184,99,z+1),"air")
        B(w,(184,99,z),(184,99,z),"spring")
        for edge in (z-1,z+2):
            B(w,(183,99,edge),(185,99,edge),"barnacle")
            B(w,(185,100,edge),(185,100,edge),"lantern")


def gallery(w):
    """An open notch from the middle gallery to the glass-bottomed channel
    makes the sleeping star visible before the last ascent.
    """
    B(w,(184,66,116),(207,68,144),"chalk")
    B(w,(184,69,116),(205,72,144),"air")
    B(w,(190,73,116),(205,75,144),"air")
    for z in (118,124,134,142):
        B(w,(199,69,z),(201,75,z),"slate")
        B(w,(198,71,z),(198,71,z),"old_window")
    # No false sluice at the blind end. The pale course runs all
    # the way from the deep recess back to the mouth of the north fall.
    B(w,(186,68,122),(204,68,122),"ivory")
    k.cluster(w,(204,75,137),"blue",height=4,down=True)
    w.mark("mote",203.5,69,119.5,number=7)
    for z in (116,139):
        B(w,(183,63,z),(188,68,z+5),"slate")
    B(w,(181,68,121),(188,68,139),"old_slab")
    B(w,(181,69,121),(188,73,139),"air")
    B(w,(181,68,122),(186,68,122),"ivory")
    B(w,(182,67,122),(185,67,122),"brass")
    B(w,(185,68,123),(186,68,137),"ivory")
    # Pull the ceiling away from the inner edge. Even looking straight
    # up from the runner one sees the water continue to the rim.
    B(w,(181,69,120),(186,77,124),"air")
    B(w,(181,74,120),(185,74,121),"old_slab")
    B(w,(181,74,121),(181,74,121),"lantern")
    B(w,(181,68,121),(186,68,121),"ivory")
    B(w,(181,68,121),(181,68,122),"lantern")
    for x in (184,190,196,202):
        B(w,(x,68,122),(x,68,122),"old_window")
    # Retain the high walk along the north wall, cutting out the centre
    # of the cliff behind it so that the nave is open to the sky.
    B(w,(185,87,124),(204,89,136),"chalk")
    B(w,(185,90,124),(204,98,136),"air")
    B(w,(185,87,134),(189,91,137),"slate")
    B(w,(184,74,129),(204,110,133),"air")
    B(w,(184,70,125),(195,86,134),"air")
    B(w,(184,97,122),(206,98,138),"slate")
    B(w,(184,99,123),(204,108,137),"air")
    B(w,(184,98,138),(194,104,145),"slate")
    B(w,(184,98,115),(194,104,122),"slate")
    B(w,(187,97,129),(204,108,132),"air")
    for z in (128,134):
        for x in (189,197,204):
            B(w,(x,69,z),(x,86,z),"old_pillar")
            B(w,(x,80,z),(x,80,z),"old_window")
            B(w,(x,96,z),(x,96,z),"lantern")
    for z in (127,135):
        B(w,(185,98,z),(201,98,z),"ivory")
        for x in (187,194,201):
            B(w,(x,98,z),(x,98,z),"lantern")


def runnel(w):
    """Repeat the pier's tile course, blue shoulders and glass front.
    The last tiles stop short so the current drops onto the crystal.
    """
    # Glaze the slot beside the trough so a missed step does not cost
    # thirty blocks. The ochre course marks the full edge of the opening.
    B(w,(187,98,132),(204,98,132),"wired_glass")
    for z in (128,133):
        B(w,(187,98,z),(204,98,z),"cloth_orange")
        for x in range(187,205,3):
            B(w,(x,98,z),(x,98,z),"old_window")
    B(w,(202,98,130),(204,98,130),"wired_glass")
    for z in (129,131):
        B(w,(202,98,z),(204,98,z),"brass")
    B(w,(187,98,129),(198,99,131),"tidestone")
    B(w,(188,99,130),(198,99,130),"air")
    B(w,(188,99,129),(198,99,129),"wired_glass")
    B(w,(188,98,130),(198,98,130),"old_tile")
    # Seven cells of run from this spring reach the lip at x=199.
    B(w,(192,99,130),(192,99,130),"spring")
    B(w,(194,99,130),(194,99,130),"chalk")
    B(w,(194,99,131),(194,99,131),"brass")
    for x in (189,191,193,195,197):
        B(w,(x,98,130),(x,98,130),"wired_glass")
    B(w,(202,98,130),(204,98,130),"wired_glass")
    for z in (129,131):
        B(w,(199,95,z),(201,99,z),"wired_glass")
        B(w,(201,95,z),(201,99,z),"tidestone")
        B(w,(201,97,z),(201,97,z),"lantern")
    B(w,(201,95,130),(201,99,130),"tidestone")
    w.fill(k.ellipsoid((200,92,130),(2.5,2.3,2.5)),"crystal_blue")
    B(w,(200,94,130),(200,94,130),"star")
    w.mark("sun",200.5,94,130.5,region=3)
    w.mark("mote",186.5,99,135.5,number=8)


def smoker(w):
    """A low approach between the stacks leads to a single sealed threshold."""
    B(w,(183,4,160),(205,7,177),"basalt")
    B(w,(184,8,163),(204,36,173),"water")
    for x,z,h,r in ((193,166,32,5),(187,168,22,3),(201,164,27,3),(198,171,17,2)):
        w.fill(k.cone((x,7,z),(x,h,z),r+1,r-1),"basalt")
        w.fill(k.cylinder((x,h-3,z),(x,h,z),r-.6),"slag")
        B(w,(x,h-1,z),(x,h+1,z),"water")
        B(w,(x,h-2,z),(x,h-2,z),"ember")
        for j in range(11,h-4,5):
            B(w,(x,j,z+r-1),(x,j+1,z+r-1),"ember")
    B(w,(190,8,165),(196,13,171),"basalt")
    B(w,(192,8,165),(194,11,173),"water")
    B(w,(192,8,171),(194,11,171),"old_seal")
    w.mark("exit",193.5,8,166.5,world="ember")
    w.mark("mote",187.5,22,168.5,number=9)


def build(w):
    """Cut the two climbs after the cliff has buried the old aqueduct."""
    wall(w)
    climbs(w)
    smoker(w)
