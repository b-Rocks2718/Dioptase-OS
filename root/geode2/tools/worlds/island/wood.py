"""A sunken path beside the tidal brook leads to a ring of old bark. Leave
the clearing to the south open so it can be seen back across the valley.
"""
import numpy as np
import worldkit as k
from .land import B,dist,X,Z


def stump(w):
    """A broken shell enclosing two flights folded back on one another."""
    x,z = 82,94
    r = dist(x,z)
    angle = np.arctan2(Z-z,X-x)
    bark = 8.7+.46*np.sin(12*angle)+.3*np.cos(7*angle)
    top = 46+1.4*np.sin(3*angle)+np.sin(9*angle)+.6*np.cos(20*angle)
    w.fill((r<=bark)[...,None] & (k.Y<=top[...,None]) & (k.Y>=34),"oldroot")
    for a in (.3,1.25,2.65,3.4,4.7,5.4):
        path = [(x+t*np.cos(a),h,z+t*np.sin(a)) for t,h in ((6,43),(9,39),(14,35))]
        w.fill(k.tube(path,2.4,.8),"log")
    w.carve(k.cylinder((x,22,z),(x,50,z),6.6))
    B(w,(80,39,98),(84,49,106),"air")
    B(w,(80,36,98),(84,38,104),"log")
    k.stairs(w,[(81,38,104),(81,31,111)],3,"log")
    B(w,(81,35,108),(83,42,112),"air")
    B(w,(78,20,89),(86,21,99),"old_tile")
    B(w,(78,37,98),(86,38,99),"planks")
    k.stairs(w,[(80,38,98),(80,30,90)],3,"log")
    B(w,(79,29,89),(86,30,90),"planks")
    k.stairs(w,[(84,30,90),(84,22,98)],2,"log")
    B(w,(83,21,98),(86,22,99),"planks")
    for x,z,h in ((79,90,31),(85,98,22),(83,97,38)):
        B(w,(x,h,z),(x,h,z),"lantern")
    B(w,(85,22,98),(85,22,98),"planks")
    # Where the stairwell is open, one looks down on a hole in the floor, and out of it
    # comes the light of the wood below: whoever jumps falls right through. Only one strip
    # of root in it can be climbed, on the side that nobody pushes against who comes from
    # the stairs. There hangs who comes back.
    B(w,(75,11,92),(80,20,97),"mudstone")
    B(w,(76,21,93),(79,21,96),"old_carved")
    B(w,(77,13,94),(78,21,95),"air")
    B(w,(77,13,96),(77,21,96),"oldroot")
    for x,y,z in ((79,19,94),(76,17,95),(78,18,93),(79,15,95),(76,14,94),(78,16,96)):
        B(w,(x,y,z),(x,y,z),"glowcap")
    B(w,(77,12,94),(78,12,95),"crystal_green")
    w.mark("exit",77.5,15,95.69,world="underwood",yaw=90)
    B(w,(74,45,94),(75,45,94),"log")
    B(w,(74,46,94),(75,50,94),"air")
    w.mark("mote",74.5,46,94.5,number=2)


def build(w,h):
    """Break up the canopy into deep glades and taller wind-bent pines."""
    way = k.curve_distance([(84,112),(82,102),(82,94),(97,97),(105,90)],X,Z)
    sites = np.argwhere((X>=57)&(X<107)&(Z>58)&(Z<=106)&(h>31)&
                        (dist(82,94)>11)&(way>4)&(dist(89,102)>7))
    planted=[]
    for x,z in w.rng.permutation(sites):
        if all((i-x)**2+(j-z)**2>=33 for i,j in planted):
            planted.append((x,z))
            height = int(w.rng.integers(10,18))
            foot = int(h[x,z])
            if len(planted)%3:
                k.tree(w,(x,foot-1,z),height)
            else:
                B(w,(x,foot-1,z),(x,foot+height,z),"log")
                for j in (0,4,8):
                    w.fill(k.cone((x,foot+height-9+j,z),(x,foot+height+j-2,z),4-j*.22,.45),"pine")
            if len(planted)==40:
                break
    if len(planted)!=40:
        raise ValueError(f"wood fits only {len(planted)} trees, check path clearances")
    stump(w)
    B(w,(86,32,102),(92,38,105),"grass")
    B(w,(87,39,102),(91,49,105),"air")
    w.mark("signal",89.5,39,104.5,number=2,yaw=55)
