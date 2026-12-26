"""From the hoist a brass stripe runs beside the demonstration line, turns
west through two doors, and meets the ladders to the generator roof.
"""
import worldkit as k
from .iron import B, point, tally, cage, path


def gate(w,x,z,n):
    """A free-standing shutter between brick wings. Its feet touch the
    circuit under the sill. Keep both side walls clear of the control.
    """
    B(w,(x-8,30,z),(x+8,37,z),"redbrick")
    for u in (x-3,x+3):
        B(w,(u,30,z-1),(u,35,z+1),"iron")
        B(w,(u,35,z),(u,36,z),"gearwall")
    B(w,(x-2,30,z),(x+2,34,z),"gate")
    B(w,(x-2,35,z+1),(x+2,36,z+1),"sootbrick")
    tally(w,(x-1,36,z+1),n)


def dock(w):
    """Close the loading dock even above the hoist and under the ash pits.
    Glaze the upper panels so the hoist still looks out into the basin.
    """
    B(w,(106,26,199),(129,28,230),"iron")
    for y in (29,43):
        B(w,(106,y,199),(129,y,230),"iron" if y==29 else "wired_glass")
    for x in (106,129):
        B(w,(x,29,199),(x,30,230),"iron")
        B(w,(x,31,199),(x,42,230),"wired_glass")
        for z in (199,210,220,230):
            B(w,(x,30,z),(x,43,z),"iron")
            B(w,(106,43,z),(129,43,z),"iron")
    for z in (199,210,230):
        B(w,(107,30,z),(128,30,z),"iron")
        B(w,(107,31,z),(128,42,z),"wired_glass")
        B(w,(107,36,z),(128,36,z),"brass")
    # A second leaf behind the circuit gate keeps a borrowed switch from
    # bypassing dawn. The sun withdraws it permanently in works_prepare/tick.
    B(w,(118,29,198),(122,33,198),"iron")
    B(w,(119,30,198),(121,32,198),"old_seal")
    w.mark("signal",120,30,198,number=54)
    B(w,(119,30,199),(121,32,199),"gate")
    B(w,(119,33,199),(121,33,199),"gearwall")
    for x in (118,122):
        B(w,(x,30,199),(x,34,199),"iron")
        point(w,(x,34,200),"lantern")
        B(w,(x,29,199),(x,29,208),"brass")
    point(w,(121,32,198),"switch")


def weighbridge(w):
    """A small shutter opens in full view of the plate. Spare weights
    sit beside it and the switch on the far side lets a walker return.
    """
    B(w,(106,29,209),(128,29,218),"iron")
    for x in (112,116):
        B(w,(x,29,210),(x,29,216),"brass")
        B(w,(x,30,210),(x,34,210),"iron")
        point(w,(x,34,211),"lantern")
    for x,u in ((106,111),(117,129)):
        B(w,(x,30,210),(u,32,210),"iron")
        B(w,(x,33,210),(u,33,210),"brass")
    B(w,(113,30,210),(115,32,210),"gate")
    B(w,(113,33,210),(115,33,210),"gearwall")
    point(w,(115,31,209),"switch")
    B(w,(114,29,210),(114,29,213),"wire")
    point(w,(114,29,214),"plate")
    B(w,(111,30,213),(111,30,214),"crate")
    point(w,(111,31,213),"crate")
    for z in (215,217):
        B(w,(114,29,z),(121,29,z),"brass")
    B(w,(114,29,215),(114,29,217),"brass")
    # A low rail on both sides of the turn. Look over it at the distant
    # crown while the near stripe leads left to the weight and shutter.
    B(w,(118,31,210),(125,33,210),"wired_glass")
    B(w,(118,31,210),(125,31,210),"brass")
    for x in (110,125):
        B(w,(x,30,218),(x,31,218),"iron")
        point(w,(x,32,218),"lantern")
    B(w,(121,29,217),(121,29,219),"brass")


def lesson(w):
    """Give each receiver its own isolated line and a visible spare part."""
    B(w,(109,29,199),(124,29,207),"iron")
    B(w,(110,30,202),(118,30,204),"redbrick")
    B(w,(110,31,202),(118,34,202),"wired_glass")
    B(w,(111,34,202),(117,34,202),"brass")
    B(w,(117,31,202),(119,33,204),"grating")
    B(w,(117,31,204),(118,32,204),"air")
    point(w,(118,31,203),"spark")
    B(w,(111,31,203),(117,31,203),"wire")
    point(w,(114,31,203),"air")
    point(w,(116,30,205),"old_carved")
    point(w,(116,31,205),"wire")
    # A single splice lights the receiver and the first sun directly
    # above it. There is no second, invisible hole beneath the cable.
    point(w,(110,31,203),"lamp")
    w.mark("signal",111,31,203,number=41)
    w.mark("signal",114,31,203,number=81)
    path(w,[(111,31,203),(111,29,203),(111,29,205),(120,29,205),(120,29,199)])
    cage(w,(110,39,203))
    B(w,(110,32,203),(110,36,203),"air")
    w.mark("sun",110,39,203,region=1)
    point(w,(118,34,203),"lantern")
    for x in (119,121):
        B(w,(x,29,151),(x,29,198),"brass")
    gate(w,104,193,1)
    # An eye can be lit from the approach. Beyond the bars the return
    # switch is directly against the gate, accessible from the other side.
    point(w,(106,31,194),"eye")
    point(w,(107,31,194),"iron")
    B(w,(103,30,194),(104,33,194),"grating")
    point(w,(103,31,192),"switch")
    gate(w,93,181,2)
    B(w,(86,29,181),(102,29,190),"old_slab")
    point(w,(93,29,185),"plate")
    B(w,(93,29,181),(93,29,184),"wire")
    point(w,(94,30,180),"switch")
    B(w,(96,30,186),(97,30,187),"crate")
    point(w,(96,31,186),"wire")
    w.mark("mote",109.5,30,200.5,number=1)


def shed(w):
    """Footings under the missing spans preserve a legible broken line.
    The concealed isolator is reached from the ladder inside the shed.
    """
    B(w,(74,29,159),(105,38,177),"redbrick")
    B(w,(75,30,160),(104,37,176),"air")
    B(w,(90,30,177),(96,35,177),"air")
    for x in range(77,105,6):
        B(w,(x,33,159),(x+2,35,159),"glass")
        B(w,(x,37,160),(x,37,176),"beam")
        B(w,(x,30,160),(x,37,160),"iron")
    # Eight iron tools hanging in pairs over a long workbench. Each hook
    # stops one block short of the roof where the live line crosses.
    B(w,(77,30,175),(88,30,176),"planks")
    B(w,(77,36,176),(88,36,176),"brass")
    for i in range(8):
        a=78+i+i//2
        B(w,(a,33-i%2,176),(a,35,176),"iron")
        point(w,(a,33-i%2,175),"rust")
    for x in (77,80,83,86):
        B(w,(x,30,164),(x+1,32,169),"gearwall")
        B(w,(x,33,164),(x+1,33,169),"pipes")
        point(w,(x,32,170),"dial")
    B(w,(96,38,172),(99,38,175),"air")
    k.ladder(w,(99,30,173),10)
    B(w,(88,39,170),(104,44,170),"sootbrick")
    B(w,(96,39,170),(99,42,170),"gate")
    point(w,(96,39,171),"switch")
    point(w,(99,39,169),"switch")
    tally(w,(96,44,171),3)
    B(w,(77,38,165),(101,38,167),"iron")
    point(w,(99,39,166),"spark")
    B(w,(79,39,166),(98,39,166),"wire")
    for x in (94,89,84):
        point(w,(x,39,166),"air")
        point(w,(x+1,39,168),"wire")
        point(w,(x-1,39,165),"lamp")
    # The repaired run lights a beacon and opens the shortcut to the desks.
    B(w,(74,39,166),(79,39,166),"wire")
    B(w,(74,40,166),(74,42,166),"wire")
    point(w,(74,43,166),"lamp")
    B(w,(74,39,165),(74,39,161),"gate")
    B(w,(74,40,161),(74,43,165),"gate")
    B(w,(74,44,161),(74,44,166),"brass")
    B(w,(75,44,161),(75,44,166),"iron")
    for z in (161,166):
        B(w,(75,39,z),(75,43,z),"iron")
    point(w,(75,39,166),"wire")
    B(w,(74,39,160),(74,44,160),"iron")
    B(w,(70,38,161),(73,38,165),"iron")
    k.stairs(w,[(70,38,161),(70,29,152)],4,"iron")
    for x in (69,74):
        for j in range(10):
            B(w,(x,38-j,161-j),(x,39-j,161-j),"brass")
    point(w,(69,40,161),"lantern")
    point(w,(69,31,152),"lantern")
    for z in (159,177):
        B(w,(75,39,z),(103,39,z),"brass")
        B(w,(75,40,z),(103,40,z),"iron")
    B(w,(105,39,159),(105,40,177),"iron")
    B(w,(74,39,167),(74,40,177),"iron")
    B(w,(76,12,166),(76,38,166),"iron")
    B(w,(80,34,166),(80,38,166),"iron")
    w.mark("shard",91.5,30,174.5,scene=8)
    w.mark("mote",76.5,30,161.5,number=2)


def build(w):
    """Hang a loaded hook above a siding with room for a second train."""
    dock(w)
    weighbridge(w)
    lesson(w)
    shed(w)
    for x in (132,141):
        B(w,(x,11,189),(x+2,54,191),"iron")
        B(w,(x,30,192),(x+2,34,192),"rust")
        k.ladder(w,(x,30,188),27)
    B(w,(123,54,189),(146,56,191),"brass")
    B(w,(125,41,190),(125,53,190),"cable")
    B(w,(124,40,189),(126,41,191),"rust")
    w.mark("mote",126.5,57,190.5,number=3)
    for x,z,r in ((137,201,5),(129,183,4),(142,181,6),(101,211,4)):
        w.fill(k.cone((x,29,z),(x-1,29+r,z),r,1),"slag")
    # Recess the hot bed by one block. A broken grate leaves a way out.
    for x in (113,125):
        # Hard sill on the outside of each continuous bed.
        B(w,(x,26,194),(x+2,27,202),"iron")
        B(w,(x,28,194),(x+2,29,194),"iron")
        for a,b in ((194,198),(200,202)):
            B(w,(x,28,a),(x+2,28,b),"lava")
            B(w,(x,29,a),(x+2,29,b),"grating")
