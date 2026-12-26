"""Three casting bays with a central spill channel. A rail on the lip
points out toward a contact hanging free of the overhead crane. A full
six-block push leaves the last three blocks within reach from the nose.
"""
import worldkit as k
from .iron import B, tally, point, path, device, arc


def crucible(w,x,z,h,r):
    """Iron bands clasp the brick pot. The lip frames a lower molten disk."""
    w.fill(k.cone((x,25,z),(x,h,z),r-2,r),"sootbrick")
    for y in (h-6,h-1):
        w.fill(k.cylinder((x,y,z),(x,y+1,z),r+.2),"rust")
    w.fill(k.cylinder((x,h-1,z),(x,h,z),r-1),"lava")
    for i in (-1,1):
        B(w,(x+i*(r+1),28,z-1),(x+i*(r+1),h+1,z+1),"iron")


def clock(w):
    """Fifteen inverters, primed alternately, carry a single transition
    around the chain in 1.5 seconds. Two neighbouring outputs are both
    dark for only one tick in thirty. The inverted result drives the ram.
    """
    loop = ([(174,z) for z in (113,109,105,101)] +
            [(x,97) for x in (174,170,162)] +
            [(158,z) for z in (97,101,105,109)] +
            [(x,113) for x in (158,162,166,170)])
    for i,((x,z),(u,v)) in enumerate(zip(loop,loop[1:]+loop[:1])):
        dx,dz = (u>x)-(u<x),(v>z)-(v<z)
        # Drop two cells out so neither side can feed its own input.
        point(w,(x,33,z),"inverter" if i%2 else "inverter_on")
        path(w,[(x+dx,33,z+dz),(x+2*dx,33,z+2*dz),(x+2*dx,32,z+2*dz),(u,32,v)])
        # A window onto the moving pulse. The timing wires stay below deck.
        B(w,(x,34,z),(x,35,z),"wired_glass")
    # Pick up the last and first stages from above. Turn south before
    # joining the two taps to keep the conductor away from the feedback.
    path(w,[(170,34,113),(170,34,114),(174,34,114),(174,34,113)])
    path(w,[(173,34,114),(173,36,114)])
    point(w,(173,36,113),"switch")
    point(w,(174,35,113),"inverter")
    point(w,(175,35,113),"air")
    point(w,(176,35,113),"wire")
    for x,z in ((174,115),(177,116)):
        point(w,(x,35,z),"old_carved")
        point(w,(x,36,z),"wire")


def casting(w):
    """The main rail carries the blocks from the loading position to a
    suspended electrical socket. The loop beside it is missing one lead,
    and so is the socket: a live wire, a gap and a dark one, the same
    picture as on the dock.
    """
    B(w,(157,28,96),(178,35,120),"sootbrick")
    B(w,(157,35,96),(178,35,120),"iron")
    for i in range(7):
        B(w,(169,28,126-i),(173,29+i,126-i),"iron")
    B(w,(173,34,112),(178,35,114),"brass")
    clock(w)
    device(w,(177,35,113),"mover",0)
    B(w,(178,35,113),(180,35,113),"stone")
    for j in range(4):
        B(w,(174+j,36,118),(174+j,37,119),"stone")
    # The crane stands on the opposite bank. Just the last ring descends
    # to the rail height. Its gap can be reached from the extended row.
    B(w,(196,20,112),(199,67,115),"iron")
    B(w,(185,65,112),(202,67,114),"brass")
    B(w,(198,58,112),(202,64,114),"gearwall")
    B(w,(187,57,113),(187,65,113),"cable")
    arc(w,3,(187,54,113),(187,36,113),[(188,37,113),(188,51,113),(187,51,113)])
    # Drop the front lip one block. From the nose of the rail the player
    # can now aim at the whole back face instead of a two-degree slit.
    point(w,(186,36,113),"air")
    B(w,(187,37,113),(187,51,113),"air")
    # Leave the stroke lane free right up to the socket. The side lips
    # catch a running jump to the ring and give a clear run back.
    B(w,(186,35,111),(189,35,115),"old_carved")
    for z in (111,112,114,115):
        point(w,(185,35,z),"ivory")
        point(w,(189,35,z),"old_window")
    # Step off the high rope toward either bank, above the crown.
    B(w,(193,67,112),(197,67,116),"brass")
    B(w,(193,68,112),(197,69,112),"wired_glass")
    point(w,(193,69,112),"lantern")
    B(w,(195,64,115),(195,69,115),"air")
    for x in (193,197):
        point(w,(x,67,116),"old_window")
    for h in (30,64):
        point(w,(194,h,115),"lantern")
    # Source, lit wire, gap, dark wire: whoever has laid one on the dock
    # knows what is missing. The cable takes over behind it.
    point(w,(187,36,111),"spark")
    B(w,(186,36,111),(186,36,112),"grating")
    point(w,(187,36,112),"wire")
    point(w,(188,36,113),"wire")
    point(w,(176,35,112),"lamp")
    for x in (186,188):
        point(w,(x,36,114),"old_window")
    point(w,(187,35,114),"lantern")
    for x in (184,190):
        point(w,(x,51,116),"lantern")
    for x in (168,174):
        B(w,(x,30,126),(x,32,126),"iron")
        point(w,(x,33,126),"lantern")
    point(w,(178,35,114),"old_window")
    w.mark("mote",196.5,68,113.5,number=7)
    k.ladder(w,(195,30,114),38)


def furnace(w):
    """The hammer is open on both sides. Beside it a short drill removes
    a stone stopper between a high pot and the lower casting trench.
    """
    for x in (166,178):
        B(w,(x,29,85),(x+1,57,89),"brass")
    B(w,(166,55,85),(179,58,89),"gearwall")
    B(w,(171,42,86),(174,55,88),"iron")
    B(w,(169,37,84),(176,42,90),"rust")
    B(w,(169,29,84),(176,31,90),"iron")
    B(w,(186,29,87),(196,32,93),"sootbrick")
    B(w,(187,31,88),(195,32,92),"lava")
    point(w,(186,30,90),"slag")
    B(w,(185,31,90),(186,31,90),"air")
    point(w,(186,31,90),"stone")
    device(w,(186,32,90),"drill",5)
    # Its switch faces whoever comes over the south crossing. The game lets
    # the melt out over the bank when the stopper has gone.
    B(w,(186,32,91),(186,32,95),"wire")
    B(w,(186,30,94),(186,31,96),"brass")
    point(w,(186,32,96),"switch")
    B(w,(188,30,96),(188,31,96),"iron")
    point(w,(188,32,96),"ember")
    # The fire doors are visible from the return path behind the pots.
    B(w,(191,20,130),(206,52,144),"sootbrick")
    B(w,(193,30,132),(204,47,142),"air")
    B(w,(194,29,134),(199,29,140),"lava")
    B(w,(191,32,134),(192,38,140),"grating")
    B(w,(205,30,136),(206,34,138),"old_seal")
    B(w,(200,29,137),(210,29,137),"iron")
    B(w,(205,29,135),(210,29,148),"iron")
    B(w,(207,12,140),(208,28,141),"iron")
    B(w,(207,30,135),(210,37,139),"air")
    B(w,(201,30,134),(201,31,140),"ember")
    w.mark("exit",203.5,30,137.5,world="ember",yaw=0)
    w.mark("mote",188.5,30,124.5,number=8)


def build(w):
    """Contain the slag with walkable curbs and keep the hot trench open
    at both ends so every foundry bay has a dry approach.
    """
    B(w,(161,9,75),(205,29,151),"sootbrick")
    B(w,(161,29,75),(205,29,151),"concrete")
    B(w,(181,29,79),(185,29,148),"lava")
    B(w,(167,29,142),(188,29,146),"lava")
    # Flush spans have no submerged crawl space. Continuous shoulders
    # leave a dry, single step out of either side of each hot reach.
    # At the drill the wall projects one block into the bank.
    B(w,(185,29,86),(185,29,96),"iron")
    B(w,(180,30,82),(180,32,82),"air")
    B(w,(180,29,142),(180,29,146),"iron")
    B(w,(186,29,142),(186,29,146),"iron")
    for z in (79,100,130,148):
        B(w,(179,29,z),(187,29,z+2),"grating")
        for x in (179,187):
            point(w,(x,30,z),"iron")
            point(w,(x,31,z),"lantern")
    for x in (170,177):
        B(w,(x,29,140),(x+2,29,148),"grating")
        for z in (140,148):
            point(w,(x,30,z),"iron")
            point(w,(x,31,z),"lantern")
    for z in (96,102,124,136):
        for x in (178,188):
            point(w,(x,29,z),"ember")
    crucible(w,196,80,40,5)
    crucible(w,195,102,42,5)
    casting(w)
    furnace(w)
