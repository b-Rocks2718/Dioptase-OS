"""The Works is built on a deep plinth. Stand at the south end of the
drawing floor and look across three levels of metal to the brass counter.
The long pipes take the eye round to the opposite side.
"""
import numpy as np
import worldkit as k

B = k.brick
X,Z = np.ogrid[:240,:240]


def point(w,p,mat):
    """Put a single fitting at a survey coordinate."""
    B(w,p,p,mat)


def path(w,points,mat="wire"):
    """Lay an orthogonal run without any diagonal electrical contacts."""
    for a,b in zip(points,points[1:]):
        if sum(i!=j for i,j in zip(a,b))>1:
            raise ValueError(f"wire changes two axes at once between {a} and {b}")
        B(w,a,b,mat)


def device(w,p,mat,d):
    """Directional devices share the planted seed orientation record."""
    point(w,p,mat)
    w.mark("seed",*p,dir=d)


def cage(w,p,r=3):
    """Riveted frame around an arc lamp. A centre cable stops just below."""
    x,y,z = p
    for dx in (-r,r):
        for dz in (-r,r):
            B(w,(x+dx,y-r,z+dz),(x+dx,y+r,z+dz),"iron")
    for h in (y-r,y+r):
        for off in (-r,r):
            B(w,(x-r,h,z+off),(x+r,h,z+off),"iron")
            B(w,(x+off,h,z-r),(x+off,h,z+r),"iron")
        B(w,(x-r,h,z),(x+r,h,z),"grating")
    w.fill(k.ellipsoid(p,(2.3,2.7,2.3)),"crystal_yellow")
    point(w,p,"star")


def arc(w,n,p,contact,route):
    """The contact is a one-cell socket in a carved stone surround.
    The heavy cable is separate from the wire circuit the player repairs.
    """
    x,y,z = contact
    B(w,(x-1,y,z-1),(x+1,y,z+1),"old_carved")
    point(w,contact,"air")
    w.mark("signal",*contact,number=40+n)
    path(w,route,"cable")
    cage(w,p)
    w.mark("sun",*p,region=n)


def tally(w,p,count,axis=0):
    """Read the marks in groups of four, with an empty fifth position."""
    x,y,z=p
    for i in range(count):
        j=i+i//4
        point(w,(x+(j if axis==0 else 0),y,z+(j if axis else 0)),"ivory")


def platform(w,x,z,u,v,y=29):
    """Keep the inspection walks open over the pit and plate the main deck."""
    B(w,(x,y,z),(u,y,v),"concrete" if y==29 else "grating")
    for a in range(x,u+1,12):
        B(w,(a,y,z),(a,y,v),"iron")
    for b in (z,v):
        B(w,(x,y,b),(u,y,b),"iron")


def basin(w):
    """Only the engine has a cellar. At the edge of every other hall
    a one-block step brings the player back from the service apron.
    """
    pit = (X>90)&(X<150)&(Z>90)&(Z<150)
    k.cavern(w,"yellow",floor=np.where(pit,11,28),material="sootbrick",center=(120,59,120),radii=(120,65,119))
    w.region[:] = np.where(Z>=158,1,np.where(X<119,2,3))
    w.region[88:153,87:154]=0
    # Loading machinery, the long keeper's walk and the two return walks.
    for bounds in [(53,158,175,186),(92,182,147,220),(69,142,89,163),
                   (150,135,175,166),(49,71,190,83),(78,80,90,143),(150,81,166,147)]:
        platform(w,*bounds)
    # Even under the replaceable tiles, plates and wire there is a slab.
    skin = w.type[:,:,28]
    skin[~pit & (skin==k.block("sootbrick"))] = k.block("concrete")
    # The return mains rise into the cliff, with broad iron collars.
    for x,z,r in ((68,162,5),(148,184,5),(175,79,6),(61,66,6),(199,151,4)):
        w.fill(k.cylinder((x,8,z),(x,118,z),r),"sootbrick")
        for y in (20,48,50,99):
            w.fill(k.cylinder((x,y,z),(x,y+1,z),r+1),"iron")
    for a,b in [((65,45,162),(65,45,77)),((148,46,184),(175,46,184)),
                ((175,46,184),(175,46,79)),((61,45,77),(175,45,77))]:
        w.fill(k.cylinder(a,b,2.6),"pipes")
    for x in (78,146):
        w.fill(k.cylinder((x,15,176),(x,45,176),3),"pipes")


def counter(w):
    """The lower core carries the glass roof. Each band on the front is
    a group of eight. Only the game changes the binary display over time.
    """
    B(w,(112,20,112),(127,104,127),"brass")
    for x in (112,127):
        for z in (112,127):
            B(w,(x,20,z),(x,105,z),"iron")
    for x in (112,125):
        for z in (112,125):
            B(w,(x,11,z),(x+2,20,z+2),"iron")
    B(w,(111,51,111),(128,84,128),"brass")
    for y in range(35,104,16):
        B(w,(111,y,111),(128,y+1,128),"gearwall")
    B(w,(115,37,128),(124,102,128),"iron")
    B(w,(120,37,129),(120,101,129),"iron")
    B(w,(114,38,129),(116,101,129),"iron")
    for i in range(32):
        h = 38+i*2
        B(w,(118,h,128),(122,h,128),"brass")
        point(w,(120,h,129),"lamp")
        if i%8==0:
            B(w,(114,h,129),(116,h,129),"old_carved")
    w.mark("signal",120,38,129,number=40)
    for x in (114,125):
        B(w,(x,44,129),(x,100,129),"pipes")
    B(w,(110,104,110),(129,105,129),"iron")
    B(w,(114,106,114),(125,108,125),"brass")
    for x in (111,128):
        k.cluster(w,(x,105,118),"yellow",10,4)


def arrival(w):
    """An open lift at the end of the annealing floor."""
    B(w,(115,29,219),(125,29,229),"iron")
    B(w,(116,30,220),(124,37,228),"air")
    for x in (116,124):
        for z in (220,228):
            B(w,(x,10,z),(x,77,z),"iron")
            B(w,(x,28,z),(x,30,z),"rust")
    B(w,(116,29,220),(124,29,228),"iron")
    B(w,(116,30,221),(116,36,228),"grating")
    B(w,(124,30,221),(124,36,228),"grating")
    B(w,(116,30,228),(124,36,228),"gearwall")
    B(w,(116,37,220),(124,37,228),"grating")
    for x in (118,122):
        B(w,(x,38,224),(x,98,224),"cable")
    B(w,(118,29,219),(122,29,221),"brass")
    w.mark("exit",120.5,30,227.5,world="island",yaw=-90)
