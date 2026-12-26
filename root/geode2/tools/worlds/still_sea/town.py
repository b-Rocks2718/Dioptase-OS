"""Above the old square the only break in the water is a flight of steps.
A stripe of pale paving leads from the steps down between houses, under a
bridge and on through a cellar. Air survives behind the upper lintels.
"""
import numpy as np
import worldkit as k
from .basin import B,dist,X,Z


def street(w):
    """Leave a clear cone of sight from the stair to the bridge below."""
    B(w,(81,12,32),(159,22,90),"slate")
    B(w,(83,22,32),(159,23,90),"chalk")
    B(w,(83,24,32),(159,42,90),"water")
    B(w,(104,23,62),(110,23,92),"old_tile")
    B(w,(97,23,59),(141,23,68),"old_slab")
    B(w,(88,23,76),(145,23,80),"tidestone")
    for z in range(63,91,5):
        for x in (103,111):
            B(w,(x,24,z),(x,24,z),"old_carved")
            if z%2:
                B(w,(x,25,z),(x,25,z),"old_window")
    for j in range(22):
        z=90+j
        B(w,(104,12,z),(110,23+j,z),"tidestone")
        B(w,(105,23+j,z),(109,23+j,z),"old_slab")
    for j in (6,13,18):
        B(w,(104,24+j,90+j),(104,24+j,90+j),"old_window")
    B(w,(102,44,111),(112,44,115),"planks")
    for x in (102,112):
        for z in (111,115):
            B(w,(x,11,z),(x,45,z),"beam")
    for x in range(96,119):
        h = 30+round(3*np.cos((x-107)/7))
        B(w,(x,h-1,72),(x,h,75),"old_slab")
        B(w,(x,h+1,72),(x,h+1,72),"old_brick")
        if x in (97,100,114,117):
            B(w,(x,24,72),(x+1,h,75),"old_pillar")
            B(w,(x,28,75),(x+1,28,75),"old_window")
    # The north aqueduct piers pass through the street down to bedrock.
    for z in (64,78):
        B(w,(118,12,z-1),(121,43,z+1),"tidestone")
        B(w,(117,28,z-2),(122,29,z+2),"old_carved")
    w.mark("mote",107.5,34,74.5,number=4)


def house(w,x,z,r,side,home=False):
    """A double storey with an air bell in the second. Enter below the
    balcony, pass the counter and swim up through the open stairwell.
    """
    door = x+side*r
    fabric = "old_plaster" if home else ("old_brick", "plaster", "tidestone")[x%3]
    B(w,(x-r,18,z-r),(x+r,36,z+r),fabric)
    B(w,(x-r+1,24,z-r+1),(x+r-1,35,z+r-1),"water")
    B(w,(x-r+1,23,z-r+1),(x+r-1,23,z+r-1),"planks")
    B(w,(x-r,30,z-r),(x+r,30,z+r),"beam")
    B(w,(x-3,30,z+1),(x,30,z+3),"water")
    B(w,(x-r+1,31,z-r+1),(x+r-1,35,z+r-1),"air")
    for dx in (-r,r):
        for dz in (-r,r):
            B(w,(x+dx,24,z+dz),(x+dx,36,z+dz),"log")
        B(w,(x+dx,32,z-2),(x+dx,34,z+2),"glass")
        B(w,(x+dx,24,z-1),(x+dx,27,z+1),"water")
    for dz in (-r,r):
        B(w,(x-2,32,z+dz),(x+2,34,z+dz),"glass")
        B(w,(x-1,25,z+dz),(x+1,27,z+dz),"water")
    B(w,(min(door,door+2*side),30,z-3),(max(door,door+2*side),30,z+3),"planks")
    for dz in (-3,3):
        B(w,(door+side,24,z+dz),(door+side,30,z+dz),"log")
        B(w,(door+side,28,z+dz),(door+side,28,z+dz),"old_window")
    for i in range(-r-1,r+2):
        h = 37+(r+1-abs(i))//2
        B(w,(x+i,h-1,z-r-1),(x+i,h,z+r+1),"old_roof")
    B(w,(x+2,24,z-3),(x+3,25,z-2),"crate")
    B(w,(x-3,31,z-3),(x-2,32,z-3),"shelf")
    B(w,(x-3,33,z-3),(x-3,33,z-3),"lantern")
    if x in (94,133,149):
        B(w,(x+1,31,z-3),(x+3,34,z-3),"shelf")
        B(w,(x+2,24,z+2),(x+3,26,z+3),"ropework")
        w.mark("prop",x-.5,31,z-1.5,model="bed")
        return
    w.mark("prop",x+.5,31,z-.5,model="small_table")
    w.mark("prop",x+1.5,31,z-.5,model="stool",yaw=180)
    w.mark("prop",x+.5,31.8,z-.5,model="wooden_bowl")
    if home:
        w.mark("prop",door+side*.65+.5,28,z+.5,model="oar",yaw=90)
        w.mark("keepsake",x-1.5,31,z-1.5,number=2)
        B(w,(x+2,31,z+2),(x+2,31,z+2),"float")


def hall(w):
    """A single chalk stop caps the dry spout above the inverted entrance."""
    r = dist(120,45)
    dome = 34-np.floor((r/15)**2*6).astype(int)
    w.fill((r<=15.5)[...,None] & (k.Y>=18)&(k.Y<=dome[...,None]),"old_brick")
    # Overlap the concentric courses by one block at each change of
    # height. Only the round window at the crown is one block thick.
    eaves = dome - (r>=4)
    w.carve((r<14.4)[...,None] & (k.Y>=24)&(k.Y<eaves[...,None]))
    w.fill((r<14.5)[...,None] & (k.Y==23),"old_tile")
    w.fill((r<4)[...,None] & (k.Y==34),"glass")
    w.fill(k.torus((120,33,45),4,.7),"brass")
    # The same white stop, blue rim and brass back as the pier, seen
    # from above. The remainder of the crown stays transparent.
    B(w,(119,34,44),(121,34,46),"tidestone")
    B(w,(120,34,44),(120,34,44),"brass")
    B(w,(120,34,45),(120,34,45),"air")
    B(w,(120,35,45),(120,35,45),"chalk")
    for x in (118,122):
        for z in (43,47):
            B(w,(x,34,z),(x,34,z),"lantern")
    for i in range(12):
        a = i*np.pi/6
        x,z=120+round(12*np.cos(a)),45+round(12*np.sin(a))
        B(w,(x,24,z),(x,29,z),"old_pillar")
        B(w,(x,26,z),(x,26,z),"old_window")
    w.fill(k.torus((120,24,45),5,.8),"tidestone")
    w.fill(k.cylinder((120,24,45),(120,26,45),1.6),"chalk")
    w.fill(k.ellipsoid((120,27,45),(2.4,1.75,2.4)),"crystal_blue")
    B(w,(120,28,45),(120,28,45),"star")
    for y in (31,32,33):
        w.fill(k.torus((120,y,45),1.6,.71),"tidestone")
    w.mark("sun",120.5,28,45.5,region=2)
    # A flight down from the square ends under the dry floor. Five cells
    # of headroom keep both directions usable with a swimmer at the lip.
    B(w,(111,15,50),(117,22,68),"old_brick")
    B(w,(112,17,51),(116,21,65),"water")
    B(w,(112,17,51),(116,23,54),"water")
    B(w,(112,22,61),(116,24,68),"water")
    for j in range(7):
        B(w,(112,16,62+j),(116,16+j,62+j),"old_slab")
        B(w,(112,17+j,62+j),(116,23,62+j),"water")
    for z in (55,60,64):
        B(w,(111,20,z),(111,20,z),"old_window")
    # The same amber lights flank both the turn off the street and
    # the single thin patch in the vaulted roof, visible from above.
    for x in (111,117):
        for z in (63,67):
            B(w,(x,23,z),(x,24,z),"old_window")
    for x,z in ((116,45),(124,45),(120,41),(120,49)):
        B(w,(x,34,z),(x,34,z),"old_window")
    w.mark("mote",112.5,17,53.5,number=5)


def build(w):
    """Offset the quays on opposite sides so the house fronts frame the dome."""
    street(w)
    for x,z,r,d in [(94,83,5,1),(93,66,6,1),(96,48,5,1),(133,81,6,-1),
                    (134,67,5,-1),(148,56,6,-1),(149,39,5,-1),(151,78,5,-1)]:
        house(w,x,z,r,d,home=x==93)
    hall(w)
    w.mark("mote",149.5,31,38.5,number=6)
