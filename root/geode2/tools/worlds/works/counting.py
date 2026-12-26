"""The ledger well is a diagram a visitor can walk through. The colours
follow three balances up to the shutters. Only the middle one is visited
by a clerk. The room behind the stacks has no part in the accounting.
"""
import worldkit as k
from .iron import B, point, tally, path, cage

COLOURS = ("cloth_red","cloth_green","cloth_violet")


def building(w):
    """Leave the middle of the court open from the inlaid floor to the roof."""
    B(w,(29,28,86),(77,29,146),"concrete")
    B(w,(29,30,86),(77,70,146),"redbrick")
    B(w,(30,30,87),(76,69,145),"air")
    for z in range(89,145,9):
        B(w,(77,32,z),(77,67,z+4),"glass")
        B(w,(78,29,z+6),(78,70,z+7),"iron")
        B(w,(30,30,z),(31,68,z+4),"shelf")
    for h in (29,39,49,59):
        B(w,(30,h,87),(76,h,145),"concrete")
        if h>29:
            B(w,(44,h,101),(65,h,138),"air")
            path(w,[(43,h+1,100),(43,h+1,139),(66,h+1,139),(66,h+1,100)],"grating")
            B(w,(44,h+1,100),(65,h+1,100),"grating")
        for z in range(98,137,8):
            B(w,(73,h+1,z),(76,h+7,z+3),"shelf")
            B(w,(70,h+1,z),(71,h+2,z+2),"planks")
            point(w,(70,h+3,z),"dial")
        for x in (43,66):
            for z in (114,126,138):
                B(w,(x,h+1,z),(x,h+9,z),"iron")
                point(w,(x,h+5,z),"lantern")
    for h in (39,49,59,69):
        for x in (35,49,60,71):
            for z in (93,142):
                point(w,(x,h,z),"lantern")
    for x in (34,72):
        for h in (29,39,49,59):
            for z in (92,104,116,128,140):
                point(w,(x,h+9,z),"lantern")
    B(w,(44,70,100),(65,70,139),"glass")
    for z in (103,111,125,133):
        B(w,(44,70,z),(65,70,z),"iron")
    # A high shop window admits the silhouette of the hanging lantern.
    B(w,(45,32,146),(68,68,146),"glass")
    B(w,(51,30,145),(68,36,147),"air")
    for h in (39,49,59):
        B(w,(49,h,139),(62,h,145),"wired_glass")
        B(w,(49,h+1,139),(62,h+1,139),"grating")
    B(w,(76,30,118),(79,35,123),"air")
    B(w,(76,29,118),(80,29,123),"iron")
    B(w,(51,29,146),(68,29,154),"iron")
    B(w,(65,30,85),(70,35,87),"air")
    B(w,(65,29,81),(70,29,86),"iron")


def flights(w):
    """The ivory stair starts in the doorway's line of sight. The stripe
    bends at each landing towards the matching carpet and the next flight.
    """
    B(w,(39,29,141),(64,29,142),"ivory")
    B(w,(63,29,142),(64,29,146),"ivory")
    for i,h in enumerate((29,39,49)):
        z = 140-15*i
        B(w,(38,h+10,z-9),(41,h+10,z),"air")
        k.stairs(w,[(38,h,z),(38,h+10,z-10)],4,"iron")
        k.stairs(w,[(39,h,z),(39,h+10,z-10)],2,"ivory")
        B(w,(39,h+10,z-15),(40,h+10,z-10),"ivory")
        for x in (37,42):
            B(w,(x,h+1,z),(x,h+3,z),"iron")
            point(w,(x,h+4,z),"lantern")
        B(w,(42,h+1,z-4),(42,h+4,z-1),COLOURS[i])
        tally(w,(42,h+3,z-4),i+1,1)
    B(w,(39,59,94),(49,59,95),"ivory")


def rounds(w):
    """Idle clerks skirt the archives. One crosses a live plate on a pier."""
    for h in (29,39,49):
        for x,u,z,v in ((33,36,99,136),(67,69,96,136)):
            if h==39 and x==67:
                x,u,z,v = 53,57,98,110
            path(w,[(x,h,z),(u,h,z),(u,h,v),(x,h,v),(x,h,z)],"brass")
            w.mark("creature",x+.5,h+1,z+2.5,kind=5,yaw=90)


def balances(w):
    """The three noses of the galleries are staggered across the well.
    Each wire runs straight into its shutter. On the last, a loaded plate
    holds an inverter low until the crate is removed.
    """
    for i,colour in enumerate(COLOURS):
        x,h = 50+5*i,29+10*i
        if i:
            B(w,(x-2,h,100),(x+2,h,113),"concrete")
            B(w,(x-2,h+1,100),(x+2,h+1,100),"air")
            a = x-4 if i==1 else x-2
            b = x+4 if i==1 else x+2
            B(w,(a,h,101),(b,h,113),"wired_glass")
            path(w,[(a,h+1,101),(a,h+1,113),(b,h+1,113),(b,h+1,101)],"grating")
        B(w,(x-1,h,100),(x+1,h,112),colour)
        B(w,(x-1,h,109),(x+1,h,111),"iron")
        if i:
            for u in (x-2,x+2):
                point(w,(u,h,112),"lantern")
        B(w,(x-1,h,100),(x+1,60,100),colour)
        # The lamp faces the well, one block above the last wire.
        B(w,(x-1,61,100),(x+1,62,100),colour)
        point(w,(x,61,100),"lamp")
        B(w,(x,h,100),(x,60,100),"wire")
        B(w,(x,h,101),(x,h,109),"wire")
        if i==2:
            point(w,(x,h+1,110),"crate")
            point(w,(x,h+1,109),"inverter")
            B(w,(x,h,101),(x,h,108),colour)
            B(w,(x,h+1,101),(x,h+1,108),"wire")
        else:
            point(w,(x-1,h+1,112),"crate")
        # Lead from the stair to the foot of the banner on this floor.
        B(w,(41,h,97),(x,h,97),colour)
        B(w,(41,h,97),(41,h,106+10*(2-i)),colour)
        B(w,(x-2,h,97),(x-2,h,100),colour)
        point(w,(x-2,h+9,99),"lantern")
    # Field lights on the floor and in the glass transom illuminate the
    # full length of the conductors, even before the first visit.
    for x in (47,52,58,63):
        B(w,(x,29,100),(x,59,100),"iron")
        for h in (34,44,54):
            point(w,(x,h,100),"lantern")
        B(w,(x,29,101),(x,29,103),"old_window")
        point(w,(x,64,99),"lantern")
        point(w,(x,59,100),"lantern")
    rounds(w)
    for i in range(3):
        point(w,(50+5*i,29+10*i,110),"plate")


def office(w):
    """A glazed gallery crosses the banners. The original splice is repeated
    in the last bay with one loose length and a captive source.
    """
    B(w,(48,59,89),(76,66,99),"wired_glass")
    B(w,(48,60,90),(75,65,98),"air")
    for y in (59,66):
        B(w,(48,y,89),(76,y,99),"iron")
    B(w,(48,66,89),(76,70,99),"iron")
    for x in (48,63,76):
        B(w,(x,60,99),(x,65,99),"iron")
    for i,x in enumerate((50,55,60)):
        B(w,(x,60,90),(x,65,99),"gate")
        B(w,(x-1,65,90),(x-1,65,98),"iron")
        tally(w,(x-1,65,93),i+1,1)
        point(w,(x+2,65,94),"lantern")
    B(w,(64,60,93),(72,60,95),"redbrick")
    B(w,(71,61,93),(73,63,95),"grating")
    B(w,(71,61,95),(72,62,95),"air")
    point(w,(72,61,94),"spark")
    B(w,(65,61,94),(71,61,94),"wire")
    point(w,(68,61,94),"air")
    point(w,(70,60,96),"old_carved")
    point(w,(70,61,96),"wire")
    point(w,(64,61,94),"lamp")
    w.mark("signal",65,61,94,number=42)
    w.mark("signal",68,61,94,number=82)
    w.mark("mote",74.5,60,95.5,number=4)
    for x in (65,72):
        point(w,(x,65,95),"lantern")
    for x in (50,55,60,67,71):
        point(w,(x,66,98),"old_window")
    path(w,[(64,62,94),(64,75,94),(64,75,118),(59,75,118)],"cable")


def lantern(w):
    """A dropped bead has 43 clear blocks before it strikes the floor."""
    for x in range(-5,6):
        for z in range(-5,6):
            d = x*x+z*z
            if d<=25:
                mat = "brass" if d>=16 else "iron" if d>2 else "old_window"
                point(w,(55+x,29,118+z),mat)
    cage(w,(55,75,118),4)
    for u in (51,59):
        B(w,(u,72,115),(u,78,121),"glass")
    for z in (114,122):
        B(w,(52,72,z),(58,78,z),"glass")
    point(w,(59,75,118),"cable")
    B(w,(55,70,118),(55,72,118),"air")
    B(w,(55,79,118),(55,119,118),"cable")
    w.mark("sun",55,75,118,region=2)


def room(w):
    """The back of a missing stack leads to a short bed and a wall of sums."""
    B(w,(19,22,114),(31,38,126),"sootbrick")
    B(w,(20,30,115),(28,37,125),"air")
    B(w,(27,30,118),(32,34,121),"air")
    B(w,(30,30,114),(31,35,118),"shelf")
    B(w,(30,30,121),(31,35,126),"shelf")
    B(w,(21,30,115),(26,30,115),"shelf")
    B(w,(20,30,123),(22,30,123),"planks")
    for y in (31,33,35):
        tally(w,(19,y,116),8,1)
    w.mark("prop",22.5,30,122.5,model="bed",yaw=180)
    w.mark("prop",25.5,30,117.5,model="small_table")
    w.mark("keepsake",24.5,30,117.5,number=4)
    w.mark("mote",22.5,30,124.5,number=5)


def build(w):
    """Fit the archives first, then thread their controls through the court."""
    building(w)
    flights(w)
    balances(w)
    lantern(w)
    office(w)
    room(w)
    w.mark("mote",68.5,50,126.5,number=6)
    # A short, bright track on the doorstep. The first clerk walks across
    # two contacts and lights the lamps on either side of the entrance.
    path(w,[(61,29,149),(65,29,149),(65,29,153),(61,29,153),(61,29,149)],"brass")
    w.mark("creature",61.5,30,150.5,kind=5,yaw=90)
    for x in (61,65):
        point(w,(x,29,149),"plate")
        B(w,(x,29,147),(x,29,148),"wire")
        B(w,(x,30,147),(x,32,147),"wire")
        point(w,(x,33,147),"lamp")
        point(w,(x,34,147),"brass")
    B(w,(60,29,148),(60,34,148),"iron")
    point(w,(60,35,148),"lantern")
