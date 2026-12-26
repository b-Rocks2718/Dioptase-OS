"""The engine hall is a sealed box under the measuring tower. Enter at the
height of the outside shops, then descend beside the pylons. The central
pit is visible through both the glazing and the rail under the roof.
"""
import worldkit as k
from .light import badge
from .iron import B, point, platform, path


def door(w,x,z,number):
    """A seal has no local power input. Only all three suns release it."""
    a,b = (2,0) if number==47 else (0,2)
    B(w,(x-a,30,z-b),(x+a,35,z+b),"old_seal")
    w.mark("signal",x,30,z,number=number)


def repair_walk(w):
    """A parts counter and an octave of loose bells break up the north walk.
    From the east gate a trail of white lights turns into the lift pipe.
    """
    for x in (90,114):
        B(w,(x-6,29,74),(x+6,29,82),"iron")
        B(w,(x-6,30,74),(x+6,37,74),"sootbrick")
        B(w,(x-5,30,75),(x+5,30,76),"planks")
        for u in (x-6,x+6):
            B(w,(u,30,75),(u,38,76),"brass")
            point(w,(u,34,77),"lantern")
        B(w,(x-6,38,74),(x+6,38,76),"iron")
        for i in range(8):
            u = x-4+i
            B(w,(u,32,75),(u,37-i//2,75),"pipes")
            point(w,(u,31,76),"bell"+str(i) if x==114 else
                  ("wire","switch","plate","inverter","eye","wire","lamp","wire")[i])
    path(w,[(154,29,119),(154,29,84),(136,29,84),(136,29,79)],"ivory")
    for z in (112,101,90,84):
        B(w,(156,30,z),(156,32,z),"iron")
        point(w,(156,33,z),"lantern")
    for x in (133,139):
        B(w,(x,30,81),(x,37,81),"ivory")
        point(w,(x,34,82),"lantern")
    B(w,(133,38,81),(139,38,81),"old_window")
    for y in range(33,88,9):
        point(w,(133,y,75+(y-33)//9%3),"lantern")
    point(w,(145,29,84),"lantern")


def gauges(w):
    """The same three bezels as the portal, on all four faces. Each mark
    points at the centre of one cross. Turn the order with the viewer.
    """
    B(w,(111,23,111),(128,34,128),"iron")
    for side in (False,True):
        for face in (110,129):
            for i in range(3):
                u = 114+6*i if side==(face==110) else 125-6*i
                x,z = (face,u) if side else (u,face)
                badge(w,x,27,z,i+1,side)
                w.mark("signal",x,27,z,number=66+i)


def inspection(w):
    """The inner stripe follows the repair walk. Lanterns below each
    opening mark the ropes from the cellar as well as from the ring.
    """
    for side in (-1,1):
        z = 120+16*side
        for x in (105,135):
            # Pull the rope clear of the deck. A solid lip to either
            # side lets a climber step off without cutting a grate.
            B(w,(x,12,z),(x,20,z),"iron")
            B(w,(x-1,20,z-1),(x+1,20,z+1),"iron")
            k.ladder(w,(x,12,z-2*side),10)
            # A luminous arrowhead at floor level points to the exact
            # climbing column. Leave the whole rope visible from the side.
            for i in range(4):
                point(w,(x,11,z-(2+i)*side),"old_window" if i<2 else "ivory")
            for u in (x-1,x+1):
                point(w,(u,11,z-3*side),"ivory")
            for u in (x-1,x+1):
                point(w,(u,20,z-2*side),"lantern")
            point(w,(x,13,z-side),"lantern")
        for x in (108,129):
            for i in range(19):
                u,v,h = x,120+side*(7+i),11+i
                point(w,(u,h,v),"ivory")
                if i%6==0:
                    B(w,(u-1,h,v),(u-1,h+1,v),"brass")
                    point(w,(u-1,h+2,v),"lantern")
        for x in (102,114,126,138):
            B(w,(x,20,z+2*side),(x,21,z+2*side),"brass")
            point(w,(x,22,z+2*side),"lantern")
        for v in range(109,135,8):
            x = 120+side*22
            B(w,(x,20,v),(x,21,v),"brass")
            point(w,(x,22,v),"lantern")
        for x,u in ((98,106),(113,127),(134,142)):
            B(w,(x,29,120+24*side),(u,30,120+24*side),"brass")
            for v in (x,u):
                point(w,(v,31,120+24*side),"lantern")
        for x in (98,142):
            for v in (106,116,126,136):
                B(w,(x,12,v),(x,13,v),"iron")
                point(w,(x,14,v),"lantern")
    # A low line of lamps faces the floor below each stair.
    for x in (108,129):
        for z in (113,127):
            point(w,(x+1,11,z),"old_window")
    # The receiving stack has one empty place on top.
    B(w,(123,30,145),(125,31,145),"crate")
    for x in (123,125):
        point(w,(x,32,145),"crate")
    for x in (118,122):
        point(w,(x,29,146),"old_window")


def feeders(w):
    """Jacket each live cable in iron. Divert the south riser to the
    left of the receiving pad so the first lift is visible from the door.
    """
    # Each stem forks into two independent runs along the square rail.
    # Marks are in cell order so the hand can unwind either half by distance.
    for i,x in enumerate((100,140,117)):
        if i<2:
            stem = [(x,24,104),(x,42,104)]
            arms = ([(x,42,100),(119+i,42,100)],[(x,42,133-i)])
        else:
            stem = [(120,24,144),(120,25,144),(117,25,144),(117,25,143),
                    (117,41,143),(117,41,140),(117,42,140)]
            arms = ([(100,42,140),(100,42,134)],[(140,42,140),(140,42,133)])
        for j,arm in enumerate(arms):
            path(w,stem+arm,"cable_on")
            for pos in stem+arm:
                w.mark("signal",*pos,number=60+2*i+j)
    for x in (99,141):
        B(w,(x,24,104),(x,41,104),"iron")
    B(w,(116,25,143),(116,41,143),"iron")


def build(w):
    """Leave the tower pillars in place. The switchgear sits out of reach
    of the three gate leaves, which release together once all three shops are awake.
    """
    # A continuous shell resists the second pick, even beneath the tiles.
    B(w,(90,8,90),(150,8,150),"concrete")
    for a in (90,150):
        B(w,(a,8,90),(a,45,150),"concrete")
        B(w,(90,8,a),(150,45,a),"concrete")
        for i in range(94,149,9):
            B(w,(a,34,i),(a,42,i+4),"wired_glass")
            B(w,(i,34,a),(i+4,42,a),"wired_glass")
    for x,z,u,v in ((91,91,149,95),(91,145,149,149),(91,96,95,144),(145,96,149,144)):
        platform(w,x,z,u,v)
    for x,z,u,v in ((117,149,123,159),(79,117,91,123),(149,117,161,123)):
        B(w,(x,29,z),(u,29,v),"iron")
        B(w,(x,30,z),(u,36,v),"air")
    B(w,(117,30,150),(123,36,150),"concrete")
    for x in (90,150):
        B(w,(x,30,117),(x,36,123),"concrete")
    B(w,(117,36,150),(123,45,150),"wired_glass")
    door(w,120,150,47)
    door(w,90,120,48)
    door(w,150,120,49)
    for x in (96,144):
        for z in (96,119,144):
            B(w,(x-1,12,z-1),(x+1,45,z+1),"brass")
            for h in (13,26,42):
                B(w,(x-2,h,z-2),(x+2,h+1,z+2),"gearwall")
    for x in (108,129):
        k.stairs(w,[(x,29,145),(x,11,127)],4,"iron")
        k.stairs(w,[(x,29,95),(x,11,113)],4,"iron")
    # Someone behind the east return main can climb straight out of
    # the cellar. The old rope began four blocks up beneath a solid lip.
    k.ladder(w,(149,12,116),18)
    point(w,(148,29,116),"air")
    B(w,(148,11,116),(149,11,116),"old_window")
    B(w,(146,11,116),(147,11,116),"ivory")
    for h in (13,29):
        point(w,(149,h,115),"lantern")
    # Seal even the seam where the shaft and its lamp rack pierce the roof.
    # The low bit lamps sit proud of the tower. The fourth lamp occupies
    # the roof seam, so keep a solid backing immediately below its seat.
    B(w,(119,45,128),(121,45,130),"iron")
    B(w,(111,46,111),(128,51,128),"brass")
    # Keep the central view through the glass, including the low digits.
    for x in range(90,151):
        for z in range(90,151):
            if (111<=x<=128 and 111<=z<=128) or (x==120 and z==129):
                continue
            point(w,(x,46,z),"iron" if x%10==0 or z%10==0 else "wired_glass")
    path(w,[(100,42,100),(140,42,100),(140,42,140),(100,42,140),(100,42,100)],"iron")
    for x in (100,140):
        for z in (100,140):
            B(w,(x,42,z),(x,45,z),"cable")
    w.mark("creature",116.5,41,100.5,kind=7)
    for i,(x,z) in enumerate(((100,104),(140,104),(120,144)),44):
        B(w,(x-1,12,z-1),(x+1,20,z+1),"sootbrick")
        B(w,(x-1,21,z-1),(x+1,23,z+1),"grating")
        point(w,(x,22,z),"spark")
        w.mark("signal",x,22,z,number=i)
    # The maintenance ring meets the four stairs halfway down. Walkers
    # can reach each cage from two directions and duck under the grates.
    for z in (104,136):
        platform(w,99,z,141,z,20)
        for x,u in ((99,107),(112,128),(133,141)):
            platform(w,x,z-1,u,z+1,20)
    for x in (100,140):
        platform(w,x-1,104,x+1,136,20)
        platform(w,x-2,105,x+2,109,20)
    # Round the inside of the east cage with two blocks to spare.
    platform(w,136,103,138,111,20)
    platform(w,116,135,124,143,20)
    gauges(w)
    inspection(w)
    feeders(w)
    # The first load is directly under the hand when the door opens.
    point(w,(120,30,145),"crate")
    # A stack on the landing supplies loose packing wood for distractions.
    B(w,(113,30,148),(116,31,149),"planks")
    B(w,(113,32,149),(116,32,149),"planks")
    B(w,(115,9,115),(125,11,125),"old_tile")
    B(w,(116,10,116),(124,19,124),"air")
    for z in (116,124):
        B(w,(116,10,z),(124,10,z),"old_slab")
    B(w,(118,10,118),(122,16,122),"crystal_yellow")
    B(w,(119,10,119),(121,14,121),"air")
    for side in (-2,2):
        for d in range(-1,2):
            for x,z in ((120+side,120+d),(120+d,120+side)):
                B(w,(x,10,z),(x,13,z),"glass")
                point(w,(x,14,z),"old_window")
    point(w,(120,9,120),"old_window")
    w.mark("prop",120.5,10,120.5,model="machinist",yaw=90)
    w.mark("heart",120.5,10,120.5)
    w.mark("shard",120.5,30,163.5,scene=9)
    w.mark("mote",122.5,12,98.5,number=9)
    # The up-pipe has a landing just inside the old inspection port.
    w.fill(k.cylinder((136,12,76),(136,110,76),5),"pipes")
    w.carve(k.cylinder((136,30,76),(136,94,76),3))
    B(w,(134,30,78),(138,34,82),"air")
    k.ladder(w,(136,30,74),58)
    B(w,(134,86,76),(138,86,78),"grating")
    repair_walk(w)
    for h in (31,87):
        point(w,(135,h,74),"lantern")
    w.mark("exit",136.5,87,77.5,world="drift",yaw=-90)
    w.mark("mote",135.5,87,76.5,number=10)
