"""Flat inks arranged from deep cut to pale rim. Keep indices stable for models.
Each family bends through neighbouring hues as it gets lighter.
"""
import numpy as np

RAMPS = {
    "slate":"223 345 567 789 9ab", "flint":"334 556 778 99a bbc",
    "fog":"567 789 9ab bcd def", "chalk":"888 aaa ccc eed ffe",
    "ash":"433 655 877 a99 cbb", "taupe":"443 665 887 aa9 ccb",
    "sand":"765 986 ba8 dca fed", "bone":"865 a87 cb9 edb ffd",
    "earth":"322 543 754 976 b98", "bark":"321 532 753 975 c97",
    "oak":"532 743 a64 c86 eba", "honey":"642 963 b85 da6 fda",
    "brick":"422 732 a43 c65 e97", "rose":"524 834 b56 d88 fab",
    "cap":"512 923 c33 e54 f86", "fire":"721 b32 d52 f83 fb5",
    "brass":"542 863 b84 eb5 fea", "gold":"953 c83 ea4 fd7 ffc",
    "olive":"342 563 784 ab5 cd8", "lime":"353 583 8a4 bc6 ee9",
    "leaf":"132 352 574 795 ab7", "moss":"243 364 586 8a7 bc8",
    "jade":"123 154 287 4a8 8da", "aqua":"155 277 49a 7cc bfe",
    "teal":"123 245 467 699 9bb", "surf":"246 368 59b 8cd bef",
    "sea":"124 146 268 39b 6de", "azure":"125 248 46b 79e adf",
    "dusk":"224 346 558 78a abc", "iris":"325 547 76a 98c cbe",
    "plum":"313 535 857 a79 dab", "pink":"745 a67 d9a fbc fde",
    "ice":"567 89b abd cdf eff", "pearl":"756 978 ba9 dcc fee",
    "night":"112 223 334 445 556", "ink":"012 123 234 345 457",
    "copper":"432 653 975 b96 eca", "lichen":"454 676 898 aba ded",
    "wine":"312 623 934 b56 d78", "purple":"214 426 748 a6c eaf",
}
GEMS = "jade sea ice gold purple cap pink dusk".split()
OWN = "a42 e72 fa3 fc6 fe9 ffd 276 3b9 6ed aff 37b 5bf 9ef def 948 c6d faf fce b22 f42 f85 ab4 df6 eff"

# Decode shorthand RGB once, before packing red into the low nibble.
def inks(words):
    return np.array([[int(c,16) for c in word] for word in words.split()])

RGB = inks("000 " + " ".join(RAMPS.values()) + " 111 333 666 999 bbb ddd fff " + OWN +
           " 3b8 5ec bfe 38e 6cf cef abd def fff eb3 fd6 ffb a5e d9f fdf f43 f85 fdb f9c bff ffe 538 86c bbf")
KINDS = np.repeat(range(10), [208,24]+[3]*8).astype('u1')

# Select ink by local tone. Shining areas use their painted hue, with strength
# setting the value floor so even dark pigments can emit light.
def paint(ramp, tone, glow=0):
    indices = 1 + list(RAMPS).index(ramp)*5 + np.clip(tone,0,4).astype(int)
    return RGB[indices]/15, np.broadcast_to(glow, indices.shape)

# Coordinates at texel centres, plus an angle field wrapping once around the tile.
def grid(n):
    y,x = np.indices((n,n)) + .5
    return x,y,x*(2*np.pi/n),y*(2*np.pi/n)

# Lay a second pigment over an image, replacing the light mask with it.
def over(base, mask, ramp, tone, glow=0):
    colour,light = paint(ramp,np.broadcast_to(tone,mask.shape),glow)
    return np.where(mask[...,None],colour,base[0]),np.where(mask,light,base[1])

# Shortest signed distance on a repeating axis.
def wrap(x, period=32):
    return (x+period/2)%period-period/2

# Clipped corners are the signature of the stonecutters.
def octagon(x,y):
    return np.maximum(np.maximum(abs(x),abs(y)),(abs(x)+abs(y))*.72)

# Curved beds cross both seams, with no random variation at texel scale.
def beds(u,v):
    return np.sin(v+1.1*np.sin(u))+.52*np.cos(2*v-u)+.32*np.sin(3*v+2*u)

# Lay out staggered joints, returning depth inside and a restrained colour shift.
def courses(x,y,width,height):
    row = np.floor(y/height)
    sx = x + row*width/2
    depth = np.minimum(width/2-abs(wrap(sx-width/2,width)),height/2-abs(wrap(y-height/2,height)))
    return depth, (np.floor(sx/width)+row)%2

# Distance to the nearest two irregularly spaced centres on the torus.
def cells(x,y,centres=((3,6),(17,2),(26,10),(11,16),(21,21),(1,25),(12,29))):
    d = np.array([np.hypot(wrap(x-a),wrap(y-b)) for a,b in centres])
    return np.sort(d,axis=0)[:2]

# Broad fibres run around a spindle-shaped knot, then rejoin at the seam.
def wood(ramp,x,y,u,v,end=False):
    if end:
        r = np.hypot(wrap(x-13,len(x)),wrap(y-11,len(y)))+.5*beds(u,v)
        return paint(ramp,np.select([r<2,r%5<1.4,r%5<3],[0,1,3],2))
    a,b = wrap(x-10),wrap(y-18)
    r = np.hypot(a,b*.55)
    fibre = x+1.6*np.sin(v)+.7*np.cos(2*v+u)-3*np.sin(u*2)*np.exp(-r*r/80)
    tone = np.select([r<2,r<3,r<4,fibre%8<1.35,fibre%8<3,fibre%16<11],[0,3,1,0,1,2],3)
    return paint(ramp,tone)

# Foliage meets the underlying block at a scalloped hem on each block face.
def turf(base,leaves,y,u,depth):
    hem = depth+1.3*np.cos(2*u)+1.4*np.sin(5*u)+.6*np.sin(7*u)
    inside = (y%16<hem)
    return tuple(np.where(inside[...,None] if i==0 else inside,leaves[i],base[i]) for i in range(2))

# Weather a few broad planes, keeping seams intermittent rather than outlining
# every stone. Swap axes for columnar basalt.
def rock(ramp,u,v,level=2):
    seam = np.sin(v+.22*np.sin(u)+.10*np.cos(2*u))
    joint = (abs(seam-.43)<.13)&(np.cos(v)>0)&(np.sin(u)>-.28)
    return paint(ramp,np.select([joint,seam>.56],[level-1,level+1],level))

# Overlapping pointed leaves lean alternately into the gaps of the next row.
def leaves(ramp,x,y):
    row = np.floor(y/8)
    a = wrap(x+row*4,8)
    b = y%8
    tip = b-abs(a)*1.3
    return paint(ramp,np.select([tip<0,tip<2,a<0],[1,3,2],3))
