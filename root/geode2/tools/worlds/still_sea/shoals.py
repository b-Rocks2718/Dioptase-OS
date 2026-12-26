"""A procession of lights just below the surface leads west from the landing.
Pale sand flats alternate with poles and stacks that keep going underwater.
"""
import numpy as np
import worldkit as k
from .basin import B,dist


def landing(w):
    """The entry stair hugs two faces of a chalk stack. The last turn opens
    the full width of the water to view, with the boat below on the left.
    """
    w.fill(k.cone((122,12,221),(123,73,222),20,9),"chalk")
    w.fill(k.cone((133,12,217),(135,60,220),13,6),"chalk")
    B(w,(118,41,204),(122,45,215),"tidestone")
    B(w,(117,46,201),(123,55,211),"air")
    for j in range(10):
        z = 212+j
        B(w,(118,44,z),(122,45+j,z),"tidestone")
        B(w,(118,46+j,z),(122,52+j,z),"air")
    for j in range(11):
        x=120+j
        B(w,(x,52,220),(x,54+j,223),"old_slab")
        B(w,(x,55+j,220),(x,61+j,223),"air")
    B(w,(118,55,221),(119,61,223),"air")
    # The first eastward treads used to leave a two-block step for
    # anyone walking down the middle of the stair on the way back.
    B(w,(120,53,220),(122,53,220),"old_slab")
    B(w,(120,54,220),(122,56,220),"air")
    B(w,(120,54,221),(122,54,221),"old_slab")
    B(w,(120,55,221),(122,56,221),"air")
    B(w,(121,55,221),(121,55,221),"old_slab")
    B(w,(122,55,221),(122,56,221),"old_slab")
    B(w,(122,56,221),(122,56,221),"old_window")
    B(w,(121,56,223),(121,56,223),"lantern")
    B(w,(123,60,219),(124,61,219),"old_window")
    B(w,(117,52,215),(117,53,215),"old_window")
    w.mark("exit",130.5,65,222.5,world="island",yaw=180)
    B(w,(118,45,200),(122,45,208),"planks")
    for z in (201,207):
        for x in (118,122):
            B(w,(x,11,z),(x,46,z),"log")
            B(w,(x,44,z),(x,44,z),"ropework")
            B(w,(x,46,z),(x,46,z),"old_window")

    w.mark("prop",114.5,44,197.5,model="rowing_boat",yaw=112)
    w.mark("mote",119.5,43,196.5,number=1)
    for x,z in ((113,192),(109,190),(102,187),(96,187)):
        B(w,(x,12,z),(x,40,z),"beam")
        B(w,(x,41,z),(x,41,z),"old_window")


def sand(w):
    """Make the floor shallower around the gate, with a submerged lintel.
    The only open route through the stone itself is four wide and three high.
    """
    for x,z,r in ((82,185,12),(69,168,10),(82,138,11),(51,140,6),(40,165,5)):
        w.fill(k.cone((x,24,z),(x,44,z),r+15,r),"chalk")
        w.fill(k.cylinder((x,43,z),(x,44,z),r),"sand")
    for x,z,h,r in ((96,177,56,4),(93,196,51,3),(51,180,66,5),(42,144,61,6),
                    (72,151,55,3),(37,110,72,6),(61,97,55,3),(77,106,59,4)):
        w.fill(k.cone((x,22,z),(x-2,h,z+1),r+4,r),"chalk")
        w.fill(k.cone((x,35,z),(x+3,h-4,z-2),r+1,r*.6),"salt")
        k.cluster(w,(x-2,h-1,z+1),"blue",height=6,count=3)
    B(w,(90,35,180),(95,45,194),"tidestone")
    B(w,(84,39,185),(100,39,188),"slate")
    B(w,(84,40,185),(100,43,188),"water")
    B(w,(84,44,185),(89,46,188),"air")
    B(w,(96,44,185),(100,46,188),"air")
    B(w,(90,43,185),(95,44,188),"old_brick")
    for z in (184,189):
        B(w,(90,40,z),(95,45,z),"old_pillar")
        B(w,(95,41,z),(95,41,z),"old_window")
    w.mark("shard",83.5,45,181.5,scene=4)
    # A small spring pool. The source alone is live. The game supplies the
    # three descending treads with water and dries them again when it moves.
    for j in range(16):
        h = 48-j//4
        B(w,(63,37,163+j),(69,h,163+j),"chalk")
        B(w,(64,h,163+j),(68,h,163+j),"slate")
        for x in (63,69):
            B(w,(x,h+1,163+j),(x,h+1,163+j),"barnacle")
    B(w,(63,44,162),(69,50,162),"chalk")
    B(w,(66,49,164),(66,49,164),"spring")
    for j in range(5):
        B(w,(70+j,38,164),(70+j,48-j,166),"chalk")
    w.mark("mote",66.5,50,164.5,number=2)


def huts(w):
    """Through doors let swimmers cross each netshed from either landing."""
    for x,z in ((57,151),(64,139),(75,202)):
        for dx in (-3,3):
            for dz in (-3,3):
                B(w,(x+dx,27,z+dz),(x+dx,52,z+dz),"log")
        B(w,(x-4,46,z-4),(x+4,46,z+5),"planks")
        for dx in (-3,3):
            B(w,(x+dx,47,z-2),(x+dx,50,z+2),"planks")
            B(w,(x+dx,49,z-1),(x+dx,49,z+1),"glass")
        B(w,(x-2,47,z-3),(x+2,51,z-3),"planks")
        B(w,(x,47,z-3),(x+2,50,z-3),"air")
        B(w,(x-2,47,z+3),(x-1,51,z+3),"planks")
        B(w,(x-2,47,z-2),(x-1,48,z-1),"crate")
        B(w,(x-2,49,z-2),(x-2,49,z-2),"lantern")
        for i in range(-5,6):
            h = 54-abs(i)//2
            B(w,(x+i,h-1,z-4),(x+i,h,z+4),"old_roof")
        k.ladder(w,(x,41,z+6),6)
        B(w,(x+3,47,z+4),(x+3,47,z+4),"float")
        w.mark("prop",x+.5,47,z-.5,model="stool")
    w.mark("mote",57.5,47,149.5,number=3)


def bowl(w):
    """An open basin carries a waterwheel. Water passes through the final
    notch over the old crystal, between the two shoulders of the spout.
    """
    w.fill(k.cylinder((60,34,120),(60,48,120),3.5),"old_brick")
    w.fill(k.cylinder((60,47,120),(60,48,120),5),"tidestone")
    w.fill(k.torus((60,49,120),4,.85),"old_slab")
    w.fill(k.ellipsoid((60,49,120),(2.5,1.25,2.5)),"crystal_blue")
    B(w,(60,52,119),(60,52,120),"air")
    # The remote sluice now runs a wheel that lifts a treasure grille.
    B(w,(60,50,120),(60,50,120),"crystal_blue")
    B(w,(61,51,120),(61,51,120),"wheel")
    B(w,(61,46,121),(61,51,121),"wire")
    B(w,(60,45,120),(60,46,123),"air")
    B(w,(60,45,124),(60,46,124),"gate")
    B(w,(61,46,122),(61,46,124),"wire")
    B(w,(61,46,125),(61,46,125),"lamp")
    B(w,(58,44,123),(62,44,127),"old_slab")
    B(w,(60,45,125),(60,46,127),"air")
    w.mark("mote",60.5,45,121.5,number=11)
    # A lit floor frames the mote behind the grille.
    B(w,(59,44,120),(61,44,123),"old_tile")
    B(w,(60,44,121),(60,44,121),"old_window")
    B(w,(59,46,121),(59,46,121),"old_window")
    # Walk onto the high broken end, looking straight down the channel.
    for i in range(15):
        B(w,(84,36,136-i),(87,44+i,136-i),"old_brick")
        B(w,(84,44+i,136-i),(87,44+i,136-i),"old_slab")
    B(w,(84,58,121),(87,58,122),"old_slab")
    # A splayed foot makes the first steps visible from either beach.
    for side in (-1,1):
        x = 84 if side<0 else 87
        for j in range(3):
            B(w,(x+side,44+j,136-j),(x+(3-j)*side,44+j,136-j),"old_slab")
            B(w,(x+side,45+j,136-j),(x+3*side,49+j,136-j),"air")
        B(w,(x+side*3,44,136),(x+side*3,44,136),"old_window")


def gate(w):
    """A tide gate bored six blocks back into the southern wall."""
    w.fill(k.cylinder((54,60,195),(54,60,206),9),"tidestone")
    w.fill(k.cylinder((54,60,194),(54,60,196),7),"old_carved")
    w.carve(k.cylinder((54,60,193),(54,60,205),5.6))
    B(w,(49,55,193),(59,55,205),"old_slab")
    w.fill(k.cylinder((54,60,197),(54,60,198),5.7),"old_brick")
    B(w,(52,56,199),(56,62,205),"air")
    # A pale runner starts under the water between two dark cheeks.
    # Broaden the first treads to catch oblique swimmers on either side.
    for i in range(14):
        x = 54+i
        y = 55-i
        width = 2 if i<8 else 3
        B(w,(x,30,193-width),(x,y,193+width),"slate")
        B(w,(x,y+1,193-width),(x,64,193+width),"air")
        B(w,(x,y,194-width),(x,y,192+width),"ivory")
        if y<43:
            B(w,(x,y+1,191),(x,43,195),"water")
        if i>=8:
            continue
        for z in (193-width,193+width):
            B(w,(x,y+1,z),(x,y+2,z),"old_pillar")
            B(w,(x,y+2,z),(x,y+2,z),"old_window" if i%3==1 else "old_slab")
    # A swimmer who comes to the flank can cross either wing onto the
    # runner without having to find its submerged end first.
    for side in (-1,1):
        for x in range(62,68):
            y = 109-x
            for j in range(3,7):
                z = 193+side*j
                h = max(41,y-j+2)
                B(w,(x,37,z),(x,h,z),"slate")
                B(w,(x,h,z),(x,h,z),"ivory" if j==3 else "old_slab")
                B(w,(x,h+1,z),(x,y+3,z),"air")
                if h<43:
                    B(w,(x,h+1,z),(x,43,z),"water")
        for x in (62,65):
            z = 193+side*4
            B(w,(x,107-x,z),(x,107-x,z),"old_window")


def shutter(w):
    """Frame a narrow view of the wood from the corner of the stair."""
    # Carry the runner around the corner. The inside rail stops short
    # of the turn, while the sea side protects the top landing.
    B(w,(51,55,191),(54,55,196),"old_slab")
    B(w,(51,56,191),(55,61,196),"air")
    B(w,(52,55,192),(54,55,196),"ivory")
    B(w,(51,56,191),(55,57,191),"beam")
    B(w,(51,56,191),(51,57,195),"beam")
    B(w,(51,57,191),(51,57,191),"old_window")
    # A split shutter lets the light and leaves of the wood show through
    # in either direction. One cut above or below the slit opens the way.
    B(w,(53,56,197),(55,59,198),"air")
    for x in (52,56):
        B(w,(x,56,196),(x,60,199),"old_pillar")
        B(w,(x,58,196),(x,58,199),"old_window")
        B(w,(x,56,202),(x,59,202),"log")
        B(w,(x,58,202),(x,58,202),"glowcap")
    for z in (196,199):
        B(w,(52,60,z),(56,60,z),"log")
        B(w,(53,60,z),(55,60,z),"leaves")
    for y in (56,58,59):
        B(w,(53,y,197),(55,y,197),"planks")
    B(w,(53,60,202),(55,60,202),"leaves")
    B(w,(53,55,198),(55,55,205),"moss")
    B(w,(52,56,205),(56,60,205),"leaves")
    B(w,(54,57,205),(54,58,205),"glowcap")
    w.mark("exit",54.5,56,204.5,world="underwood",yaw=-90)


def build(w):
    """Link landings by alternating short swims and long views over the shelf."""
    landing(w)
    sand(w)
    huts(w)
    bowl(w)
    gate(w)
    shutter(w)
    runnel(w)
    shelves(w)


def rails(w):
    """Fence the gangway from the foot of the stair to both tanks. The
    outside landings and the raft remain accessible to returning swimmers.
    """
    for side in (-1,1):
        narrow = 120+3*side
        wide = 120+5*side
        for x,z,end in ((narrow,200,213),(wide,194,200)):
            B(w,(x,45,z),(x,45,end),"beam")
            B(w,(x,46,z),(x,47,end),"glass")
            B(w,(x,48,z),(x,48,end),"beam")
        B(w,(narrow,45,200),(wide,45,200),"beam")
        B(w,(narrow,46,200),(wide,47,200),"glass")
        B(w,(narrow,48,200),(wide,48,200),"beam")
        for x,z in ((narrow,201),(narrow,207),(narrow,212),(wide,200),(wide,194)):
            B(w,(x,44,z),(x,48,z),"log")
            B(w,(x,47,z),(x,47,z),"brass")
        B(w,(narrow,48,201),(narrow,48,201),"old_window")
        B(w,(narrow,48,207),(narrow,48,207),"old_window")


def dam(w):
    """The wall holds back the two low outlets of a pair of glazed cisterns.
    The lowest chalk in each jamb plugs a gutter recessed into the boards.
    With both running, three full planks still lead out on the level.
    """
    B(w,(115,45,189),(125,45,199),"planks")
    rails(w)
    for side in (-1,1):
        x = 120+3*side
        outer = x+4*side
        B(w,(x,42,190),(outer,50,193),"tidestone")
        B(w,(x+side,46,190),(outer-side,49,193),"wired_glass")
        B(w,(x+side,46,191),(outer-side,49,192),"water")
        B(w,(x+side,45,191),(outer-side,45,192),"old_window")
        for post in (x,outer):
            B(w,(post,45,193),(post,50,193),"old_pillar")
            for y in (46,49):
                B(w,(post,y,193),(post,y,193),"brass")
            B(w,(post,51,193),(post,51,193),"old_carved")
        B(w,(x,50,193),(outer,50,193),"old_slab")
        B(w,(x+side,50,193),(outer-side,50,193),"old_tile")
        B(w,(x,46,190),(x,49,192),"wired_glass")
        B(w,(x,50,193),(x-side,50,193),"old_carved")
        B(w,(x,49,193),(x,49,193),"old_window")
        B(w,(x+2*side,47,190),(x+2*side,48,190),"old_window")
        # The close end catches the spray. The other runs out to the sea.
        lip = x-side
        B(w,(lip,44,189),(lip,44,195),"old_tile")
        B(w,(lip,45,189),(lip,45,195),"air")
        B(w,(x,45,193),(x,45,193),"spring")
        B(w,(lip,45,193),(lip,45,193),"chalk")
        B(w,(lip,45,188),(lip,45,188),"brass")
    B(w,(118,46,193),(122,48,193),"chalk")
    B(w,(118,44,189),(118,44,189),"star")
    w.mark("sun",118.5,44,189.5,region=1)


def runnel(w):
    """A narrow deck frames the road ahead and leaves the shore stairs
    and the raft accessible on the outside of the glass.
    """
    B(w,(116,44,186),(124,44,188),"planks")
    for edge in (116,124):
        B(w,(edge,45,186),(edge,45,189),"planks")
    for x in (116,124):
        B(w,(x,15,186),(x,46,186),"log")
        B(w,(x,47,186),(x,47,186),"lantern")
    for x,z in ((116,185),(123,185)):
        B(w,(x,41,z),(x,45,z),"ropework")
    # A low timber raft lashed to a single bollard. Keep the
    # striped lifting blocks out of sight of the arrival.
    B(w,(125,45,195),(126,45,197),"planks")
    B(w,(126,46,196),(126,46,196),"log")
    B(w,(127,45,196),(127,45,196),"ropework")
    B(w,(128,44,195),(131,44,197),"planks")
    for z in (195,197):
        B(w,(128,44,z),(131,44,z),"log")
    # A swimmer can land without turning to face a single climbing cell.
    for side in (-1,1):
        # Outside the rails the middle stair turns around the tank to
        # join the end of the pier, without opening a gap on the way in.
        B(w,(120+5*side,44,189),(120+9*side,44,189),"planks")
        B(w,(120+8*side,44,190),(120+9*side,44,194),"planks")
        B(w,(120+6*side,45,194),(120+9*side,45,194),"planks")
        B(w,(120+6*side,45,195),(120+6*side,45,201),"planks")
        for z,r in ((187,4),(199,6)):
            x = 120+side*r
            B(w,(x+side,44,z),(x+4*side,45,z+2),"air")
            k.stairs(w,[(x,45,z),(x+4*side,41,z)],3,"planks")
    dam(w)
    # Paired piles under the first stretch of the old road.
    for z in range(177,142,-5):
        for x in (117,123):
            B(w,(x,34,z),(x,40,z),"beam")


def shelves(w):
    """Catch swimmers rounding any corner as well as those facing a porch."""
    for x,z in ((57,151),(64,139),(75,202)):
        # The rim hangs two blocks below the surface. Narrow vertical
        # strips let a diagonal approach slip between them under the deck.
        # Stop at deck level. A taller net pins a climber under the eaves.
        for edge in (z-5,z+6):
            B(w,(x-5,42,edge),(x+5,46,edge),"ropework")
        for edge in (x-5,x+5):
            B(w,(edge,42,z-4),(edge,46,z+5),"ropework")
    for x,z,r in ((82,185,12),(69,168,10),(82,138,11),(51,140,6),(40,165,5)):
        shore=(dist(x,z)<=r+2)&(w.type[:,:,43]==k.block("water"))
        w.type[:,:,43][shore]=k.block("sand")
    for x in (63,69):
        B(w,(x,45,175),(x,46,178),"air")
        B(w,(x,46,171),(x,47,174),"air")
        B(w,(x,47,167),(x,48,170),"air")
        B(w,(x,48,163),(x,49,166),"air")
    B(w,(70,42,173),(70,45,177),"chalk")
    B(w,(71,42,173),(71,44,177),"sand")
