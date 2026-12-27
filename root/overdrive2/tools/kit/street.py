"""Street furniture made from the region's own pictures and road frames.

Lengths are in metres. The two costs in each public helper count authored
faces up close and far away, before the compiler refines lamp pools or
joins flat spans. A board faces a driver going forward along the road.
"""
import json
import pathlib
import numpy as np
from .build import beside, box, cross, LAMP_EVERY
from .path import unit
from .world import ALWAYS, BOTH, CLEAR, FAR, FILM, GLOW, LAMP_ROW, NEAR, WET, WINDOWS

__all__ = ["wall", "kerb", "barrier_concrete", "poles", "board", "seven", "gantry", "barrier", "film_wall", "row", "scatter", "station"]


def _painted(name):
    """Whether the painters have a picture of this name."""
    return name in json.loads((pathlib.Path(__file__).parent.parent/"pictures"/"table.json").read_text())


def _panel(w, middle, right, up, wide, high, tex, tag=None, flags=BOTH, layer=ALWAYS, uv=(128,128)):
    """Keep letters upright on a centred rectangle, read from left to right."""
    x, z = np.asarray(right)*wide/2, np.asarray(up)*high/2
    p = np.asarray(middle)
    u,v = uv
    w.face([p-x-z,p-x+z,p+x+z,p+x-z], [(0,v),(0,0),(u,0),(u,v)], tex,flags,layer,tag)


def _verge(r, s, side):
    """Use the widened edge where the road feeds a junction."""
    if side not in (-1,1):
        raise ValueError(f"{r.name}: side must be -1 or 1, got {side}")
    return float(r.halves(s)[int(side>0)])


def wall(w, r, side, s0=None, s1=None, height=2, tex="wall_low", off=.15, step=8, far=24):
    """1 / 1 per 8 / 24 m. A two-sided wall follows the current width."""
    beside(w,r,side,[(None,off,-.3,4),(tex,0,height+.3,4)],s0,s1,step,far,BOTH)
    return r.side(side,"wall",s0,s1)


def kerb(w, r, side, s0=None, s1=None, width=1, height=.16, tex="kerb"):
    """2 / 1 per 4 / 16 m. A low riser and a raised pavement."""
    beside(w,r,side,[(tex,0,height,1),(tex,width,0,1)],s0,s1)


def barrier_concrete(w, r, side, s0=None, s1=None, height=1.1, tex="barrier_concrete"):
    """2 / 1 per 8 / 24 m. A sloping barrier with a narrow cap."""
    beside(w,r,side,[(tex,.24,height,height),(tex,.22,0,1)],s0,s1,8,24,BOTH)
    return r.side(side,"wall",s0,s1)


def poles(w, r, side, s0=None, s1=None, every=LAMP_EVERY, off=2, tex="pole", size=(6,10)):
    """2 / 1 per 30 m. Two crossed silhouettes share one distant front."""
    a,b = r.stretch(s0,s1)
    wide,high = size
    for s in np.arange(np.ceil(a/every)*every,b,every):
        x = side*(_verge(r,s,side)+off)
        p,f,u,d = r.frame(s,x)
        tag = ("pole",r.name,side,float(s))
        for axis,layer in ((d,NEAR),(f,NEAR),(d,FAR)):
            _panel(w,p+u*high/2,axis,u,wide,high,tex,tag,BOTH|CLEAR,layer)


def board(w, r, s, side, tex, wide=8, high=4, bottom=2.4, off=1.5, back=False):
    """3 / 2. A whole sign on a post clear of the verge."""
    x = side*(_verge(r,s,side)+off+wide/2)
    p,f,u,d = r.frame(s,x)
    tag = ("board",r.name,s,side)
    # Only the approach sees the lettering. A mirrored face would
    # direct oncoming traffic to an exit that does not exist.
    _panel(w,p+u*(bottom+high/2),-d if back else d,u,wide,high,tex,tag,
           0 if tex.startswith("board_") else BOTH)
    for axis,layer in ((d,NEAR),(f,NEAR),(d,FAR)):
        _panel(w,p+u*(bottom-1)/2,axis,u,.24,bottom+1,"post",tag,BOTH,layer,(8,32*(bottom+1)))


def seven(w, r, s, side, back=False, off=.9, size=1.0):
    """3 / 1. The board she painted, long ago, where a way was worth taking that is on no signpost: it stands
    at that side of the road to which the way turns off, small, a little crooked, seen by whoever drives
    along the road (back: against it), and catches the light of the headlamps."""
    way = -1 if back else 1
    x = side*(_verge(r,s,side)+off+.8*size)
    p,f,u,d = r.frame(s,x)
    f, d = f*way, d*way
    left = side*way < 0
    lean = unit(u+d*.09)
    tag = ("seven",r.name,round(float(s)),side)
    across = np.cross(f,lean)
    _panel(w,p+lean*(.8+.55*size)-f*.1,across,lean,1.6*size,1.1*size,"paint_seven_arrow_left" if left and _painted("paint_seven_arrow_left") else "paint_seven_arrow",tag,BOTH|CLEAR)
    for axis in (d,f):
        _panel(w,p+lean*.5,axis,lean,.12,1.6,"post",tag,BOTH,NEAR,(8,48))
    w.lamp(p+u*2.6-f*2.4, (255,214,150), .1, 0, 5.0, 9.0, tag, glow=False)


def gantry(w, r, s, board, wide=8, high=4, bottom=5.5, arrow=None, back=False):
    """7 / 4, plus one per extra board. A sign bridge above both verges."""
    names = [board] if isinstance(board,str) else list(board)
    if arrow:
        names.append("board_"+arrow if arrow in ("left","right") else arrow)
    widths = [high if tex in ("board_left","board_right") else wide for tex in names]
    p,f,u,d = r.frame(s)
    tag = ("gantry",r.name,s)
    left,right = r.halves(s)
    centre = p+d*(right-left)/2
    span = left+right+1.6
    for sign in (-1,1):
        foot = centre+sign*d*span/2
        for axis,layer in ((d,NEAR),(f,NEAR),(d,FAR)):
            _panel(w,foot+u*bottom/2,axis,u,.45,bottom+1,"pillar",tag,BOTH,layer,(14,32*(bottom+1)))
    bar = centre+u*bottom
    _panel(w,bar,d,u,span+.45,.55,"pillar",tag,BOTH,ALWAYS,(32*span,18))
    _panel(w,bar,d,f,span+.45,.55,"pillar",tag,BOTH,NEAR,(32*span,18))
    if back:
        d,f = -d,-f
    x = -sum(widths)/2
    for tex,width in zip(names,widths):
        _panel(w,bar+d*(x+width/2)+u*(high/2+.2)-f*.31,d,u,width,high,tex,tag,
               0 if tex.startswith("board_") else BOTH)
        x += width


def barrier(w, r, s, name, kind="boards", *, x=None, wide=None, tex=None, high=2.3):
    """1 / 1. Hide the whole gate and release its block when it breaks."""
    if kind not in ("boards","mesh"):
        raise ValueError(f"{name}: gate must be boards or mesh, got {kind!r}")
    mesh = kind=="mesh"
    left,right = r.halves(s)
    x = (right-left)/2 if x is None else x
    wide = left+right if wide is None else wide
    p,_,u,d = r.frame(s,x)
    old = w.group
    w.group = name
    try:
        uv = (64*wide,64*high) if mesh else (128*max(1,round(wide/4)),128)
        _panel(w,p+u*high/2,d,u,wide,high,tex or ("fence_mesh" if mesh else "barrier_board"),
               flags=BOTH|(CLEAR if mesh else 0),uv=uv)
    finally:
        w.group = old
    w.block(r,s,.2,x,wide/2,high=high,kind="mesh" if mesh else "breaks",thing=name)
    w.thing("gate",r,s,x,name=name,p=(4,2 if mesh else 3,round(high*100),3))


def film_wall(w, place, ahead, wide=16, high=9, *, backing=True):
    """2 / 2. Leave the slats visible when the projector group is hidden."""
    f = unit(ahead)
    d = unit(np.cross(f,[0,0,1]))
    if not np.any(d):
        raise ValueError("film_wall needs a nonvertical viewing direction")
    up = np.cross(d,f)
    # At 150 m one depth count spans about 0.69 m (32768 / distance).
    # Pull the projection clear of both the slats and any solid box behind
    # them. A two-sided floating projection stays exactly on its plane.
    projection = place-f*.75 if backing else place
    _panel(w,projection,d,up,wide,high,"screen_white",flags=FILM,uv=(128,72))
    if backing:
        # film.c hides all faces in the group when the projector stops.
        # Keep the screen itself in a normal chunk just behind the film.
        group = w.group
        try:
            w.group = None
            _panel(w,place+f*.12,d,up,wide,high,"screen_white")
        finally:
            w.group = group


# The main tube colour on each of the twelve signs in pictures/neon.py.
_PINK, _BLUE, _GOLD = (246,45,115), (36,181,239), (248,159,39)
_NEON = dict(zip("abcdefghijkl", (_PINK,_BLUE,_PINK,_BLUE,_PINK,_BLUE,
                                   _PINK,_BLUE,_GOLD,_BLUE,_PINK,(53,233,113))))


def _choose(rng, choices, family, defaults):
    """Accept a full picture name, a suffix, or a sequence of either."""
    if choices is True:
        choices = list(defaults)
    pick = choices if isinstance(choices,str) else str(rng.choice(choices))
    return family+pick if len(pick)==1 else pick


def row(w, r, side, s0, s1, kinds=True, heights=(3,4,5,6), depth=12, gap=1,
        shops=True, signs=True, seed=1, *, off=3):
    """5–7 / 5 per block. Heights count storeys, gap separates buildings."""
    a,b = r.stretch(s0,s1)
    rng = np.random.default_rng(seed)
    n = max(1,round((b-a)/(16+gap)))
    pitch = (b-a)/n
    wide = pitch-gap
    if wide <= 0 or depth <= 0 or gap < 0:
        raise ValueError(f"{r.name}: row needs positive depth and space between gaps")
    z = np.array([0.,0.,1.])
    for i in range(n):
        s = a+pitch*(i+.5)
        tag = ("row",r.name,side,s)
        tex = _choose(rng,kinds,"block_","abcdef")
        h = 3*(heights if np.isscalar(heights) else rng.choice(heights))
        if h<=0:
            raise ValueError(f"{r.name}: expected positive storeys, got {h/3}")
        # Stand the walls vertically even beside a banked road.
        p,f,_,_ = r.frame(s,side*(_verge(r,s,side)+off))
        f = unit(f*[1,1,0])
        d = np.cross(f,z)
        along,into = -side*f,side*d
        middle = p+into*depth/2
        base = -1.5
        for centre,axis,width in ((middle+along*wide/2,into,depth),
                                  (middle-along*wide/2,-into,depth),
                                  (p+into*depth,-along,wide)):
            _panel(w,centre+z*(h+base)/2,axis,z,width,h-base,tex,tag,WINDOWS,
                   uv=(8*width,(h-base)*128/12))
        _panel(w,middle+z*h,along,into,wide,depth,"block_roof",tag,0,uv=(32*wide,32*depth))
        # Split the front at shop height so no two pictures compete for depth.
        shop = bool(shops) and h>4
        for layer,lo in ((FAR,base),(NEAR,4 if shop else base)):
            _panel(w,p+z*(h+lo)/2,along,z,wide,h-lo,tex,tag,WINDOWS,layer,(8*wide,(h-lo)*128/12))
        if shop:
            _panel(w,p+z*1.9,along,z,wide,4.2,_choose(rng,shops,"shop_","abcd"),
                   tag,0,NEAR,(128*max(1,round(wide/8)),128))
        if signs:
            sign = _choose(rng,signs,"sign_","abcdefghijkl")
            wide_sign = sign[-1] in "abcdef"
            width,height = (9,5) if wide_sign else (5,10)
            foot = p-into*width/2+z*5
            _panel(w,foot+z*height/2,d,z,width,height,sign,tag,BOTH|CLEAR,NEAR)
            w.lamp(foot-f*.45,_NEON.get(sign[-1],_PINK),.26,reach=19,power=60,tag=tag)


def scatter(w, land, tex, size, where, density=12, near=60, seed=1):
    """2 / about ½ per plant. Density is attempts per hectare within near metres."""
    width,height = size
    if min(width,height,near)<=0 or density<0:
        raise ValueError("scatter requires positive size and range, nonnegative density")
    rng = np.random.default_rng(seed)
    cells = {}
    cell = 48
    # Include bridges and tunnels in the exclusion even where the land
    # ignores them. Four-metre centre samples need two metres of padding.
    for r in w.roads:
        s = np.linspace(0,r.length,int(np.ceil(r.length/4))+1)
        p = r.line.at(s)[0][:,:2]
        half = np.maximum(*r.halves(s))
        for q,h in zip(p,half):
            lo = np.floor((q-h-near-width/2-2)/cell).astype(int)
            hi = np.floor((q+h+near+width/2+2)/cell).astype(int)
            for i in range(lo[0],hi[0]+1):
                for j in range(lo[1],hi[1]+1):
                    cells.setdefault((i,j),[]).append((q[0],q[1],h))
    count = 0
    for key,points in sorted(cells.items()):
        x,y,h = np.asarray(points).T
        trials = rng.poisson(density*cell**2/10000)
        if not trials:
            continue
        xy = (rng.random((trials,2))+key)*cell
        plants = []
        for q in xy:
            clearance = (np.hypot(x-q[0],y-q[1])-h).min()
            if width/2+2 < clearance <= near:
                plants.append(q)
        if not plants:
            continue
        z = land.height(*np.array(plants).T)
        accepted = 0
        for (px,py),pz in zip(plants,z):
            if where and not where(px,py,pz):
                continue
            tag = ("scatter",key,tex,seed)
            turn = rng.uniform(0,90)
            # The planting rules use the landscape height above. Roots
            # follow the final triangles, which can sit much lower on cuts.
            soil = land.ground.at(px,py) if land.ground is not None else pz
            if soil is None:
                continue
            foot = (px,py,soil-.35)
            cross(w,foot,width,height,tex,tag,NEAR,turn)
            if accepted%4==0:
                cross(w,foot,width,height,tex,tag,FAR,turn)
            accepted += 1
        count += accepted
    return count


def station(w, r, s, number, side=1, dark=False, *, style=None, name=None):
    """44 / 19 faces, seven bulbs. A 24 m forecourt on a straight stretch."""
    if style is None:
        style = 128+number
    if not 1<=style<=255 or not 1<=number<=32767:
        raise ValueError(f"{r.name}: station {number} needs a positive number and style 1..255, got {style}")
    if not any(a<=s-12 and s+12<=b for a,b in r.edges()):
        raise ValueError(f"{r.name}: station {number} at {s} needs 12 m clear of joints on both sides")
    half = max(_verge(r,s,side),_verge(r,s,-side))
    name = name or f"station_{number}"
    tag = ("station",name)
    p,f,u,d = r.frame(s)
    roof = p+u*6
    width = 2*half+10
    previous = w.style
    w.style = style
    try:
        # The tube rows run lengthwise. Reverse the frame underneath.
        _panel(w,roof,d,-f,width,24,"station_roof",tag,0,uv=(32*width,768))
        _panel(w,roof+u,d,f,width,24,"block_roof",tag,0,uv=(32*width,768))
        for k in (-1,1):
            _panel(w,roof+u*.5+f*12*k,-k*d,u,width,1,"station_edge",tag,0,uv=(32*width,128))
            _panel(w,roof+u*.5+d*width*k/2,k*f,u,24,1,"station_edge",tag,0,uv=(768,128))
            for y in (-8,8):
                foot = p+d*k*(half+1.6)+f*y
                for axis,layer in ((d,NEAR),(f,NEAR),(d,FAR)):
                    _panel(w,foot+u*2.75,axis,u,.62,6.5,"pillar",tag,BOTH,layer,(20,208))
            for y in (-8,0,8):
                w.lamp(roof+d*k*half*.64+f*y-u*.32,(255,222,154),.29,LAMP_ROW,14,29,tag)
            # Separate apron wings leave the lane paint and driving mesh intact.
            edge = _verge(r,s,k)
            apron = p+d*k*(edge+3.5)-u*.035
            for y in (-10,-6,-2,2,6,10):
                _panel(w,apron+f*y,d,f,7,4,"station_floor",tag,WET,NEAR,(224,128))
            _panel(w,apron,d,f,7,24,"station_floor",tag,WET,FAR,(224,768))
        # On the chosen side the pumps stand in front of a glazed kiosk.
        flank = p+side*d*(half+6)
        box(w,flank+side*d*2+u*1.5,(10,4,4),f,("station_wall","block_roof"),tag,
            up=u,bottom=False)
        _panel(w,flank-side*d*.05+u*1.6,-side*f,u,8,3,"station_window",tag,0,NEAR,(256,128))
        for y in (-3,3):
            box(w,p+d*side*(half+1.7)+f*y+u*.95,(.75,1.3,2),f,
                ("station_edge","station_wall"),tag,NEAR,up=u,metre=64,bottom=False)
        mast = p+d*side*(half+4)-f*14
        _panel(w,mast+u*4,d,u,.62,10,"pillar",tag,BOTH,uv=(20,320))
        _panel(w,mast+u*14,d,u,5,10,"station_sign",tag)
        w.lamp(mast+u*16.5-f*.6,(255,175,68),.83,0,10,4,tag)
    finally:
        w.style = previous
    w.forecourts.append((r,s,style))
    w.thing("station",r,s,name=name,p=(number,int(dark),1200,round(half*100),style))
    return style
