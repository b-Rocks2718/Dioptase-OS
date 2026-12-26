"""The house faces the long stair. At the west end of the garden a dry
runnel disappears under a little timber walk and continues to the beach.
"""
import numpy as np
import worldkit as k
from .land import B


def house(w):
    """Set the bed opposite the open door. The north window and the stove
    light opposite ends of the room and are visible from the road.
    """
    B(w,(112,37,144),(128,43,156),"plaster")
    B(w,(113,38,145),(127,43,155),"air")
    B(w,(112,37,144),(128,37,156),"planks")
    for x in (112,117,123,128):
        for z in (144,156):
            B(w,(x,38,z),(x,44,z),"beam")
    B(w,(119,38,144),(121,42,144),"air")
    B(w,(118,43,143),(122,43,144),"beam")
    B(w,(118,37,142),(122,37,143),"old_slab")
    for x in (115,125):
        B(w,(x-1,40,144),(x+1,41,144),"glass")
        B(w,(x-1,39,143),(x+1,39,143),"planks")
    B(w,(115,40,145),(115,40,145),"lantern")
    B(w,(114,38,145),(116,39,145),"shelf")
    B(w,(112,40,149),(112,41,151),"glass")
    # Each pair of roof planes shares a timber ridge. The overhang shades
    # the consoles along the rear wall without darkening the doorway.
    for z in range(142,159):
        h = 48-abs(z-150)//2
        B(w,(111,h-1,z),(129,h,z),"old_roof")
        for x in (112,128):
            B(w,(x,44,z),(x,h-1,z),"beam")
    for x in (112,117,123,128):
        B(w,(x,43,144),(x,43,156),"beam")
    B(w,(125,38,150),(127,43,153),"redbrick")
    B(w,(126,43,151),(127,51,152),"redbrick")
    B(w,(125,50,150),(128,50,153),"stonebrick")
    B(w,(125,39,151),(125,40,152),"soot")
    B(w,(125,39,151),(125,39,151),"lantern")
    for i in range(8):
        x = 114+i
        B(w,(x,38,155),(x,38,155),"old_pillar")
        B(w,(x,39,155),(x,39,155),"old_slab")
        w.mark("signal",x+.5,40,155.5,number=21+i)
    for model,x,z,yaw in (("bed",116,153,-90),("small_table",122,148,0),
                          ("stool",121,148,90),("stool",123,149,180)):
        w.mark("prop",x+.5,38,z+.5,model=model,yaw=yaw)
    w.mark("prop",127.5,39.25,146.3,model="coat_on_hook",yaw=0)
    k.ladder(w,(113,38,157),8)
    B(w,(113,43,157),(113,44,157),"ropework")
    B(w,(113,44,158),(113,44,158),"air")
    k.ladder(w,(113,38,158),7)
    w.mark("mote",124.5,49,150.5,number=1)
    w.mark("flower",119.5,38,143.5,number=1)
    w.mark("lamp",123.5,38,141.5,number=1,next=20,yaw=-90)


def garden(w):
    """Follow the dry bed from the rock down ten shallow drops. Its three
    footbridges carry the path across the channel without blocking the flow.
    """
    for x in (111,129):
        B(w,(x,38,136),(x,38,142),"planks")
        for z in (136,139,142):
            B(w,(x,38,z),(x,39,z),"log")
    for x in (111,124):
        B(w,(x,38,136),(x+5,38,136),"planks")
    B(w,(125,38,139),(127,38,139),"planks")
    B(w,(125,38,140),(127,39,140),"beam")
    for x in (113,115):
        B(w,(x,37,138),(x,37,141),"humus")
        w.mark("prop",x+.5,38,139.5,model="fern")
    # Dry bed, descending one step every four to six cells. Keep all
    # excavations supported even where the slope falls away to the west.
    course = [(111,124),(110,130),(109,138),(108,144),(102,150),(96,152),(90,157),(80,161)]
    points = np.rint(k.spline(course, samples=10)).astype(int)
    # Work downstream first. At a bend the lower of two overlapping
    # treads wins, and each bank retains the higher waterline.
    bed = {}
    for j,(x,z) in enumerate(points):
        y = 38-min(10,(j+4)//6)
        for i in range(x-1,x+2):
            for v in range(z-1,z+2):
                bed[i,v] = y
    # Whoever walks up the bed under the first bridge has no room for a step
    # up before they are out on its other side. (Not farther, or the brook
    # would have too long a way without a fall.)
    for i,v in bed:
        if v == 131:
            bed[i,v] = min(bed[i,v],35)
    for (x,z),y in bed.items():
        B(w,(x-1,26,z-1),(x+1,y+1,z+1),"mossrock")
    for (x,z),y in bed.items():
        B(w,(x,y,z),(x,y,z),"slate")
        B(w,(x,y+1,z),(x,48,z),"air")
    for x,z,y in ((109,133,38),(108,143,37),(91,156,33)):
        B(w,(x-3,y,z-1),(x+3,y,z+1),"planks")
    # A place in the western bank where one gets out of it beside the garden.
    B(w,(106,36,139),(107,36,140),"grass")
    B(w,(107,36,139),(107,36,140),"air")
    B(w,(107,35,139),(107,35,140),"grass")
    # Open the sill at sea level. The tide occupies only the very last bend.
    B(w,(77,29,160),(81,29,162),"water")
    B(w,(77,30,160),(81,34,162),"air")
    w.fill((k.Y<30)&(w.type==0),"water")
    for x,z in ((136,152),(105,158),(99,160)):
        y = np.flatnonzero(w.type[x,z])[-1]
        k.tree(w,(x,y,z),8 if x==99 else 11)


def little_tree(w):
    """A niche in the foot of the hill, beside the first steps of the long
    stair: earth in a dead stump, a bud asleep on the branch over it, and a
    pot by the way in which the game lets a pod grow (w_garden.c, which
    knows these places). The bud hangs six blocks over the earth.
    """
    B(w,(123,39,131),(128,50,135),"air")
    B(w,(122,38,131),(128,38,135),"grass")
    B(w,(122,37,131),(128,37,135),"dirt")
    # Hollow, and open towards the path, so that one sees the earth in it.
    B(w,(124,39,132),(126,39,133),"deadwood")
    B(w,(125,39,133),(125,39,133),"air")
    B(w,(125,38,133),(125,38,134),"loam")
    w.mark("signal",125,39,133,number=84)
    B(w,(128,39,131),(128,45,131),"log")
    B(w,(127,46,131),(128,46,131),"log")
    B(w,(126,46,132),(127,46,132),"log")
    B(w,(125,46,133),(126,46,133),"log")
    for x,y,z in ((124,46,133),(125,46,134),(125,47,133),(126,47,132),(127,47,132),(127,47,131),
                  (128,47,131),(128,47,130),(129,46,131),(126,46,134),(126,47,133),(127,46,133)):
        B(w,(x,y,z),(x,y,z),"leaves")
    B(w,(125,45,133),(125,45,133),"star_out")
    B(w,(122,38,136),(122,38,136),"redbrick")
