"""A canopy of two interlocking stairways. The near edges of the broad caps
curl down in shelves. They catch the end of a horizontal root, then carry the
player up and around the stem to the next crossing.
"""
import numpy as np
import worldkit as k
from .land import X, Z, pad, walk
from .garden import ring, stump, sun

# Centre x,z, upper surface, brim radius, colour. The two chains converge on
# the same crown from opposite sides, leaving the stream bed open below.
WEST = [(52,108,34,4,"pale"), (35,108,40,5,"red"), (35,92,46,4,"pale"),
        (35,77,51,4,"red"), (35,60,57,6,"blue")]
EAST = [(69,112,34,5,"red"), (87,112,40,5,"pale"), (87,96,45,4,"red"),
        (87,78,50,6,"blue"), (87,60,57,5,"red")]
KING = (62,60,64,13,"red")
B = k.brick


def cap(w, x, z, top, r, hue, stem=1.5, lean=0):
    """A dark collar, buttressed stem and stepped cap with a turned-under lip."""
    ground = 22
    neck = top-max(3, round(r*.48))
    foot = (x+lean,ground,z+1)
    w.fill(k.cone(foot,(x,neck,z),stem+.6,stem),"log")
    w.fill(k.cone(foot,(x+lean,31,z),stem+1.7,stem*.87),"log")
    # Keep the fruit solid. Every band of the brim is a walkable tread.
    for i in range(r, -1, -1):
        height = top-min(max(i-1,0),5)
        low = min(height-1, neck+1) if i < r else height-1
        w.fill(k.cylinder((x,low,z),(x,height,z),i+.48),"cap_"+hue)
    # Eight radial ribs connect the outer edge to the stem.
    if r >= 6:
        for i in range(8):
            a = i*np.pi/4
            reach = r-.8
            w.fill(k.capsule((x,neck-3,z),
                             (x+reach*np.cos(a),top-6,z+reach*np.sin(a)),.85),"log")


def tread(w, item, previous, following):
    """The incoming lip is one step above the previous cap. The outgoing
    spur stays at full height for planting on its vertical face.
    """
    x,z,top,r,hue = item
    side = (X-x)*np.sign(previous[0]-x)+(Z-z)*np.sign(previous[1]-z)
    distance = np.hypot(X-x,Z-z)
    surface = np.minimum(top,previous[2]+1+r-side)
    along = (X-x)*np.sign(following[0]-x)+(Z-z)*np.sign(following[1]-z)
    spur = (along > 0) & (distance**2-along**2 <= 1)
    surface = np.where(spur,top,surface)
    i,j = np.nonzero(distance <= r+.48)
    low = top-7
    for h in range(low,top+1):
        w.type[i,j,h] = np.where(h > surface[i,j], 0, k.block("cap_"+hue))


def stream(w):
    """A dry channel cut by the retreating water. Its source is behind a
    round high gate with a sealed disc the player sees from the upper caps.
    """
    way = [(69,29),(56,46),(54,72),(66,90),(61,111),(58,127)]
    line = k.curve_distance(way,X,Z)
    d = line + k.noise(X,Z,scale=13,seed=3)
    h = np.rint(24 + np.maximum(0,d-1)*.86 + np.clip((Z-100)/8,0,4))
    channel = (d <= 5)[...,None]
    w.carve(channel & (k.Y > h[...,None]) & (k.Y < 43))
    w.fill(channel & (k.Y <= h[...,None]) & (k.Y >= h[...,None]-3),"clay")
    w.fill((d[...,None] < 1.6) & (k.Y == h[...,None]),"slate")
    # Steps worn around the lip of a high stone spout.
    for j in range(6):
        B(w,(63+j,25,23+j*2),(75-j,49-j*4,30+j*2),"tidestone")
    w.fill(k.cylinder((69,54,21),(69,54,30),9),"old_brick")
    w.fill(k.cylinder((69,54,28),(69,54,31),8),"tidestone")
    w.carve(k.cylinder((69,54,17),(69,54,32),5.6))
    B(w,(63,48,16),(75,48,31),"old_slab")
    w.fill(k.cylinder((69,54,27),(69,54,28),5.7),"old_carved")
    for i in range(8):
        a = i*np.pi/4
        u, v = round(69+7*np.cos(a)), round(54+7*np.sin(a))
        B(w,(u,v,31),(u,v,31),"crystal_green")
    B(w,(62,43,16),(76,64,21),"tidestone")
    B(w,(62,45,16),(76,61,16),"old_brick")
    B(w,(70,28,32),(71,50,33),"air")
    B(w,(70,27,32),(71,27,33),"clay")
    k.gallery(w,[(71,28,33),(71,28,39),(66,27,44)],3,4)
    walk(w,[(71,27,33),(71,27,39),(66,26,44)],3,"clay",4)
    k.ladder(w,(69,27,32),22,"oldroot")
    k.gallery(w,[(69,49,25),(69,49,19)],5,6)
    # The same split timber shutter as at the western stair of the Sea.
    # The far end of the eye-level slit shows the brighter light outside.
    B(w,(68,49,27),(70,52,28),"air")
    for x in (67,71):
        B(w,(x,49,26),(x,53,29),"old_pillar")
        B(w,(x,51,26),(x,51,29),"old_window")
    for z in (26,29):
        B(w,(67,53,z),(71,53,z),"log")
        B(w,(68,53,z),(70,53,z),"leaves")
    for y in (49,51,52):
        B(w,(68,y,28),(70,y,28),"planks")
    B(w,(68,48,22),(70,48,27),"moss")
    B(w,(67,49,20),(71,53,20),"leaves")
    B(w,(69,50,20),(69,51,20),"glowcap")


def shelter(w):
    """A split stem on a raised patch of humus, cupping a colony in its dark side."""
    pad(w,(40,70),(52,84),27,"humus",clear=36)
    cap(w,46,77,49,8,"pale",5)
    w.carve(k.cylinder((46,28,77),(46,39,77),3.45))
    k.gallery(w,[(46,28,77),(46,28,86)],3,5)
    B(w,(46,30,70),(47,32,74),"air")
    for dx,dz in [(-3,0),(-2,-2),(2,-2),(3,1),(-4,5),(3,5),(1,7),(-5,-5)]:
        B(w,(46+dx,28,77+dz),(46+dx,28,77+dz),"glowcap")
    walk(w,[(46,27,86),(45,26,94),(48,27,101)],3)
    B(w,(42,27,85),(42,27,85),"humus")
    for x,z in ((42,85),(50,82),(42,71)):
        B(w,(x,28,z),(x,28,z),"glowcap")


def notch(w,x,z,h):
    """The grooved side of the trunk continues through a full-height slot.
    Smooth wood elsewhere keeps a climb from ending under solid gills.
    """
    B(w,(x,25,z+1),(x,h,z+1),"stem")
    B(w,(x,26,z+2),(x,h+3,z+2),"air")
    B(w,(x,28,z+3),(x,h+2,z+5),"air")
    B(w,(x,25,z+2),(x,25,z+5),"loam")
    B(w,(x-1,27,z+2),(x-1,h-1,z+2),"log")
    for y in range(29,h,5):
        B(w,(x-1,y,z+2),(x-1,y,z+2),"glowcap")


# The first fan looks down the dry stream, the last rises through the
# north side of the crown between the two old landings.
FOOT = 27
FANS = 37
TURN = 21


def fan(i):
    """Polar centre of a bracket and its height above the hollow root."""
    return np.deg2rad(63)+2*np.pi*i/TURN, FOOT+i


def spiral(w):
    """Scallop the edge of each bracket, widening it on the bends. A rise
    of one per fan leaves two to four blocks of tread inside the lights.
    The lower turns keep the old root vault and the tunnel below intact.
    """
    # An apron to either side of the approach, clear of the tunnel mouth.
    B(w,(63,25,66),(66,26,68),"humus")
    B(w,(63,27,66),(66,32,68),"air")
    x,z = np.mgrid[54:71,52:69]
    r = np.hypot(x-62,z-60)
    angle = np.arctan2(z-60,x-62)
    for i in range(FANS):
        a,h = fan(i)
        offset = np.abs(np.sin((angle-a)*.5))/np.sin(np.pi/(2*TURN))
        lip = 7.4+.8*np.cos(4*a)-.95*offset**2
        u,v = np.nonzero((offset<=1)&(r>=2)&(r<=lip))
        xx,zz = x[u,v],z[u,v]
        colour = "cap_blue" if i%3==1 else "cap_pale"
        w.type[xx,zz,h-1:h+1] = k.block(colour)
        # Retain the two east-west bridges and their approaches. Only
        # the northern arc of the gills needs a slot through to daylight.
        roof = 68 if h>=57 else h+5
        w.type[xx,zz,h+1:roof] = 0
        if i%3==0:
            # A light on the outside lip reads from below. Place it on
            # the widest part of the same shelf, clear of the inner lane.
            j = np.argmax(r[u,v]-.5*offset[u,v])
            w.type[xx[j],zz[j],h+1] = k.block("glowcap")
            # The overhanging lip hides the fruit from the foot. Repeat
            # its light on the gills of the higher shelves.
            if h>=36:
                w.type[xx[j],zz[j],h-1] = k.block("glowcap")
    # Step straight onto the low fan even from the middle of the apron.
    B(w,(64,28,67),(64,28,67),"air")
    # Bring the arch under the second bend up to the blue underside.
    B(w,(60,29,63),(60,29,63),"log")
    # The widest southern fan cradles a bed of pods. As on the lower
    # caps these grow down into their bed and can be harvested repeatedly.
    B(w,(61,48,67),(64,49,69),"cap_blue")
    B(w,(61,50,68),(64,53,69),"air")
    w.mark("signal",62,50,69,number=20)
    B(w,(65,63,57),(67,63,58),"cap_pale")
    B(w,(65,64,57),(67,67,58),"air")


def clearings(w):
    """Light islands on opposite banks, with a dark reach between them.
    Notch the outer lips of three crowns where the stream bends underneath.
    """
    for x,z,h in ((67,88,42),(63,79,37),(62,73,59)):
        w.carve(k.ellipsoid((x,h,z),(2.1,5,1.65)))
    # Airborne spores catch light from the gaps. The signal marks the
    # lower end of each shaft and carries no block into the walking lane.
    for x,y,z in ((78,29,108),(67,26,88),(63,28,79),(62,28,73)):
        w.mark("signal",x+.5,y,z+.5,number=24)
    # Small colonies grow out of the bank and the buttress at the fork.
    for x,z in ((85,117),(78,110),(71,103),(69,101),(65,95),
                (69,90),(68,89),(61,84),(64,77),(63,77),(60,71)):
        y = int(np.flatnonzero(w.type[x,z,20:31])[-1])+21
        B(w,(x,y,z),(x,y,z),"glowcap")


def build(w):
    """Keep the small caps in families around the feet of the two climbs."""
    stream(w)
    for line in (WEST,EAST):
        for item in line:
            cap(w,*item)
    for i, (x,z,top,r) in enumerate([
            (24,100,44,4),(27,113,40,6),(31,118,37,3),(45,113,38,3),
            (25,82,48,4),(27,71,44,3),(28,65,39,3),(48,48,50,5),
            (54,41,45,4),(83,36,48,7),(92,40,40,4),(101,51,42,5),
            (104,72,47,6),(99,81,39,3),(102,98,36,4),(94,106,38,3),
            (71,87,45,5),(76,93,39,3),(54,92,37,4),(66,78,39,3)]):
        cap(w,x,z,top,r,("pale","red","blue")[i//3%3],1,(-2,1,2)[i%3])
    shelter(w)
    cap(w,*KING,stem=2.45)
    for dx,dz in ((-11,-7),(-8,10),(13,4),(11,-10)):
        w.fill(k.tube([(62,41,60),(62+dx*.5,30,60+dz*.4),(62+dx,24,60+dz)],2.4,1),"oldroot")
    for line in (WEST,EAST):
        for i,item in enumerate(line):
            if i:
                tread(w,item,line[i-1],line[i+1] if i+1 < len(line) else KING)
        x,z,h,r,hue = line[0]
        dx = int(np.sign(line[1][0]-x))
        B(w,(x,h-3,z-1),(x+dx*r,h,z+1),"cap_"+hue)
    # A shelf beside each spur puts the vertical planting face in view.
    # Its light stays behind when the player reaches the next cap.
    for line in (WEST,EAST):
        for (x,z,h,r,hue), (u,v,*_) in zip(line,line[1:]+[KING]):
            dx,dz = int(np.sign(u-x)),int(np.sign(v-z))
            a,b = x+dx*r,z+dz*r
            B(w,(a,h+1,b),(a,h+1,b),"deadwood")
            for i in range(-2,2):
                for offset in (1,2):
                    q,t = a+i*dx+offset*abs(dz),b+i*dz+offset*abs(dx)
                    B(w,(q,h-1,t),(q,h,t),"cap_"+hue)
                    B(w,(q,h+1,t),(q,h+3,t),"air")
            q,t = a-2*dx+abs(dz)*2,b-2*dz+abs(dx)*2
            B(w,(q,h+1,t),(q,h+1,t),"lantern" if h==57 else "glowcap")
    # Both final crossings land on low, level shelves on the King's brim.
    for sign in (-1,1):
        for r in range(5,14):
            x = 62+sign*r
            h = min(64,71-r)
            B(w,(x,57,59),(x,h,61),"cap_red")
            B(w,(x,h+1,59),(x,65,61),"air")
        # A pool of warm light after the last exposed bridge shakes off riders.
        u = 62+11*sign
        B(w,(u,61,59),(u,61,59),"lantern")
    # The lookout is cut flush into the cap. Sit facing east to see the tree.
    w.fill(k.cylinder((87,48,78),(87,49,78),3.5),"old_slab")
    B(w,(86,50,77),(88,51,79),"air")
    B(w,(85,50,77),(85,50,79),"planks")
    B(w,(84,50,77),(84,51,79),"beam")
    B(w,(86,50,80),(86,50,80),"old_carved")
    ring(w,62,64,60,4)
    stump(w,62,64,60)
    sun(w,62,90,60,2)
    w.fill(k.tube([(59,108,58),(63,100,60),(62,94,60)],2,1),"deadwood")
    # A low crawl along the bank leads under the King's foot.
    k.gallery(w,[(59,27,72),(61,25,68),(62,24,62),(68,24,57)],3,4)
    B(w,(67,24,56),(67,26,56),"crystal_opal")
    # A worn stripe through the humus opens onto the first low cap.
    B(w,(48,27,111),(51,27,114),"path")
    B(w,(48,28,112),(51,30,114),"air")
    for x,z,y in [(49,102,28),(74,84,27),(36,60,58),(88,60,57)]:
        B(w,(x,y,z),(x,y,z),"glowcap")
    # Cut through the steep bank between the two low caps. The east stem
    # otherwise pinches the stream into a blind slot at its north foot.
    walk(w,[(73,25,106),(66,25,106),(61,25,107),(55,27,112)],3,"path",3)
    B(w,(67,26,108),(67,27,111),"log")
    B(w,(67,27,108),(67,27,108),"glowcap")
    # Entry caps admit a climber. Higher caps still need root bridges.
    for x,z,h,_,_ in (WEST[0],EAST[0]):
        notch(w,x,z,h)
    # Lamps at ankle height lead out from the shade of the high bridges.
    for x,z in ((40,63),(40,75),(40,89),(41,102),(51,114),
                (80,67),(80,79),(80,91),(80,102),(72,115)):
        y = int(np.flatnonzero(w.type[x,z,18:32]!=0)[-1])+19
        B(w,(x,y,z),(x,y,z),"glowcap")
    spiral(w)
    clearings(w)
