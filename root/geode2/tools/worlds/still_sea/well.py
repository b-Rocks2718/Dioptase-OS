"""A widening shaft in the chalk needle. The galleries step back with
depth. Each plug caps its own dry flue with a chamber in the base below.
"""
import numpy as np
import worldkit as k
from .basin import B, dist


def gallery(w,h,r):
    """Leave a four-block ambulatory behind round-headed recesses. The
    supports reach the ceiling of this level without crossing the one above.
    """
    radius = dist(120,120)
    floor = (radius>r-4.5)&(radius<=r+.5)
    w.fill(floor[...,None] & (k.Y==h),"old_tile")
    w.fill(floor[...,None] & (k.Y==h-1),"tidestone")
    for i in range(12):
        a = i*np.pi/6
        x,z = round(120+(r-4)*np.cos(a)),round(120+(r-4)*np.sin(a))
        B(w,(x,h+1,z),(x,h+7,z),"old_pillar")
        B(w,(x-1,h+6,z-1),(x+1,h+7,z+1),"old_carved")
        # A gauge on every pier, with two pale bands bracketing a lamp.
        # Keep it flush so the swimming lanes remain the same width.
        for j in (2,4):
            B(w,(x,h+j,z),(x,h+j,z),"ivory")
        B(w,(x,h+3,z),(x,h+3,z),"old_window")
        for step in (-1,1):
            u,v=round(x-step*np.sin(a)),round(z+step*np.cos(a))
            B(w,(u,h+5,v),(u,h+6,v),"old_brick")
    # The dark inner line of the arcade is continuous between the piers.
    w.fill(k.torus((120,h+7,120),r-4,1.15),"tidestone")


def drain(w,x,h,z,n):
    """The centre of the chalk square is the coordinate the game removes."""
    B(w,(x-2,3,z-2),(x+2,h,z+2),"tidestone")
    B(w,(x-1,3,z-1),(x+1,h-1,z+1),"air")
    B(w,(x-1,h,z-1),(x+1,h,z+1),"chalk")
    # The gallery piers used to cover the face of the chalk. Frame it
    # instead, with two warm jambs visible through the dark water.
    B(w,(x-1,h+1,z-1),(x+1,h+4,z+1),"water")
    for side in (-2,2):
        a,b = (x+side,z) if n==11 else (x,z+side)
        B(w,(a,h+1,b),(a,h+1,b),"old_window")
    B(w,(x-3,2,z-3),(x+3,5,z+3),"slate")
    B(w,(x-2,3,z-2),(x+2,4,z+2),"air")
    B(w,(x-1,5,z-1),(x+1,5,z+1),"air")
    w.mark("signal",x,h,z,number=n)


def build(w):
    """Leave the high entry behind the wheel and a broad submerged opening
    to the deep sound on the west. The outer lining will seal both approaches.
    """
    for h,r in ((14,22),(24,19),(34,16)):
        w.fill(k.cylinder((120,4,120),(120,h+4,120),r+2),"chalk")
    w.fill(k.cylinder((120,4,120),(120,43,120),14),"chalk")
    for low,high,r in ((6,20,22),(21,30,19),(31,38,16),(39,42,12)):
        w.fill(k.cylinder((120,low,120),(120,high,120),r+.5),"water")
    for h,r in ((14,22),(24,19),(34,16)):
        gallery(w,h,r)
    for n,(x,h,z) in enumerate(((120,34,107),(136,24,120),(101,14,120)),11):
        drain(w,x,h,z,n)
    # The arch emerges on the southwest side, clear of the piers. The
    # underwater lane is eight across with at least six blocks of headroom.
    B(w,(107,18,133),(114,24,149),"water")
    B(w,(107,24,136),(114,26,145),"water")
    B(w,(109,25,136),(112,27,145),"water")
    for x in (106,115):
        B(w,(x,8,142),(x,26,143),"old_pillar")
        B(w,(x,21,142),(x,21,142),"old_window")
    B(w,(106,27,142),(115,28,143),"tidestone")
    # The sluice and the jetty stand on opposite sides of the same wheel.
    B(w,(115,34,130),(125,44,135),"old_brick")
    B(w,(118,38,127),(122,42,144),"water")
    B(w,(118,38,135),(122,42,135),"old_carved")
    B(w,(124,41,136),(124,41,136),"wheel")
    B(w,(124,42,136),(124,42,136),"pipes")
    B(w,(124,43,129),(124,43,136),"pipes")
    B(w,(124,44,129),(124,78,129),"pipes")
    B(w,(124,43,136),(124,44,136),"pipes")
    B(w,(117,44,135),(123,44,143),"planks")
    for x in (117,123):
        B(w,(x,13,143),(x,45,143),"log")
    # When the galleries stand dry, climb back to the submerged sill.
    # The open column to the north of the rope remains clear of piers.
    # A U-shaped catch at the height of the sill. Keep two clear
    # cells over it and a straight approach beneath the line from below.
    B(w,(119,37,127),(125,37,129),"old_slab")
    B(w,(120,37,128),(123,37,129),"water")
    B(w,(120,37,129),(120,37,129),"old_window")
    B(w,(124,37,129),(124,37,129),"old_window")
    k.ladder(w,(122,6,129),32)
    w.mark("signal",120,38,135,number=1)
    # Guiding lights arrive one block above the mark, below the stars.
    w.mark("signal",120.5,39.5,136.5,number=84)
    w.mark("shard",118.5,45,136.5,scene=5)
    w.fill(k.torus((120,6,120),7,1.1),"old_slab")
    B(w,(118,6,118),(122,12,122),"crystal_blue")
    B(w,(119,6,119),(121,10,121),"air")
    B(w,(120,6,122),(120,9,122),"glass")
    # One lit pane for each closed drain, read from left to right.
    B(w,(119,10,122),(121,10,122),"old_window")
    for j in range(8):
        x,z = 120+round(7*np.cos(j*np.pi/4)),120+round(7*np.sin(j*np.pi/4))
        B(w,(x,6,z),(x,8,z),"old_pillar")
        B(w,(x,9,z),(x,9,z),"old_window")
    w.mark("heart",120.5,6,120.5)
    w.mark("prop",120.5,6,120.5,model="diver",yaw=90)
    w.mark("creature",116.5,19,124.5,kind=4,yaw=130)
    w.mark("mote",134.5,15,132.5,number=10)


def lining(w):
    """Overlap the circular courses at every change of diameter. Even a
    vertical bore through the needle must meet the roof. Leave the drain
    flues inside the lining and the southwest swimming lane outside it.
    """
    r = dist(120,120)
    for h,top,inside,outside in ((2,20,22.5,24),(20,30,19.5,22.5),
                                 (30,38,16.5,19.5),(38,43,12.5,16.5)):
        side = (r>inside)&(r<=outside)
        w.fill(side[...,None] & (k.Y>=h) & (k.Y<=top),"concrete")
    for h,radius in ((2,24),(43,16.5)):
        w.fill((r<=radius)[...,None] & (k.Y==h),"concrete")
    # The former open sea arch now looks into a bronze screen. A swimmer
    # can still explore under the outer arch and see its three lights.
    B(w,(107,18,136),(114,23,145),"water")
    B(w,(106,17,136),(106,24,141),"concrete")
    B(w,(115,17,136),(115,24,141),"concrete")
    B(w,(107,18,135),(114,26,135),"brass")
    B(w,(107,17,136),(114,17,141),"concrete")
    B(w,(107,24,136),(114,26,141),"concrete")
    for x in (108,111,113):
        B(w,(x,18,136),(x,18,136),"old_window")
    # A rectangular sleeve through the round upper wall. The outer leaf
    # is independent of electric gates, even with a wheel touching it.
    B(w,(117,37,132),(123,43,136),"brass")
    B(w,(118,38,130),(122,42,134),"water")
    B(w,(118,38,136),(122,42,137),"water")
    B(w,(118,38,135),(122,42,135),"old_seal")
    for x in (117,123):
        B(w,(x,39,137),(x,41,137),"old_window")
    B(w,(119,43,135),(121,43,135),"star_out")
    B(w,(119,44,136),(121,44,138),"air")
    B(w,(119,43,136),(121,43,138),"water")
    for x in (118,122):
        B(w,(x,44,136),(x,44,138),"brass")
    # The western side of the skylight carries the path to the shard.
    # Retain a two-by-two dive beside it and a clear view of the stars.
    B(w,(119,44,136),(119,44,138),"wired_glass")
    B(w,(120,44,138),(121,44,138),"wired_glass")
    # Two reinforced windows into the upper gallery, visible even from the quay.
    for x in (118,122):
        B(w,(x,38,135),(x,42,135),"wired_glass")
    for z in (140,143):
        B(w,(116,41,z),(116,44,z),"ropework")
        B(w,(124,41,z),(124,44,z),"ropework")


def lantern(w):
    """Across the water the tank reads as a beacon above three dark stars.
    Below, an open arch frames the dive past the wheel to the matching lock.
    """
    B(w,(109,51,131),(131,58,132),"tidestone")
    for x in (109,116,124,131):
        B(w,(x,44,131),(x,58,132),"old_pillar")
        B(w,(x,47,133),(x,49,133),"old_window")
        B(w,(x,50,131),(x,50,133),"brass")
    B(w,(109,59,130),(131,59,133),"old_carved")
    for x in (114,120,126):
        for i in range(-3,4):
            for j in range(-3,4):
                d = abs(i)+abs(j)
                if d<=3:
                    m = "star_out" if d<2 else "brass" if d==2 else "old_window"
                    B(w,(x+i,55+j,133),(x+i,55+j,133),m)
    for x in (111,129):
        B(w,(x,59,130),(x,76,131),"brass")
        for y in (60,66,72):
            B(w,(x,y,131),(x,y+1,131),"old_window")
    B(w,(129,56,133),(129,59,133),"brass")
    for x in (117,120,123):
        B(w,(x,80,133),(x,84,133),"old_window")
    # A timber walk skirts the west of the closed tower and leads to the
    # stair under the sea. The lamps continue down into the drowned street.
    for a,b in (((104,44,135),(117,44,138)),((104,44,115),(107,44,136))):
        B(w,a,b,"planks")
    for x,z in ((115,138),(110,138),(104,138),(104,131),(104,124),(104,117)):
        B(w,(x,42,z),(x,44,z),"beam")
        B(w,(x,45,z),(x,45,z),"old_window")
    for x,z in ((109,139),(113,139),(103,133),(103,116),(101,113),(107,116)):
        B(w,(x,41,z),(x,44,z),"ropework")

    # Swimmers can walk onto either arm of the L-shaped dock.
    k.stairs(w,[(104,44,125),(101,41,125)],3,"planks")
    k.stairs(w,[(111,44,138),(111,41,141)],3,"planks")

    # Tank outfall. The collar forces the spring to fall on the exposed
    # wheel. A raised lip keeps the running water off the walk.
    B(w,(125,77,131),(125,78,135),"pipes")
    B(w,(125,60,133),(125,76,133),"pipes")
    B(w,(124,77,134),(126,77,136),"pipes")
    B(w,(125,77,135),(125,77,135),"air")
    B(w,(124,43,134),(126,45,136),"brass")
    B(w,(125,45,135),(125,45,135),"wheel")
    B(w,(124,46,134),(126,46,136),"brass")
    B(w,(125,46,135),(125,46,135),"air")
    B(w,(125,46,136),(125,46,136),"wired_glass")
    B(w,(125,45,136),(125,45,136),"wired_glass")
