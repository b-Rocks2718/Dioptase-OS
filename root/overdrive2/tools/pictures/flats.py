"""A low, sparse horizon for the salt pans. The two surfaces share the
same raised flakes of crust, so the boundary of a pool is a change of
colour inside a cell rather than a change in the pattern of the cracks.
"""
import numpy as np
from PIL import ImageDraw
from .paint import Brush, X, Y, mix, ramp, tone, tile, wrap
from . import rings as r


# Warp the junctions gently, then break the bones of the cells with grit.
def crust(b):
    v,edge,_,_ = b.stone(6,6,X+b.n(10)*.85+b.n()*.28,Y+b.n(10)*.85+b.n()*.28)
    high = edge<.094
    low = edge<.026
    base = tone([172,184,200],v*25+b.n(8)*7+b.n()*5)
    dry = tone(base,high*38-low*64)
    yield tile('salt',dry)
    depth = np.clip(b.n(4)*.3+.81,0,1)
    wet = mix(base,[47,65,94],depth)
    yield tile('salt_wet',tone(wet,high*29-low*35+b.n(10,62)*3))


# Riveted duralumin, with the paint worn off around the windows.
def wreck(b):
    u,v = wrap(X-32,64),Y-50
    pane = (u/13)**4+(v/18)**4
    rivet = ((wrap(X,64)**2+wrap(Y,8)**2)<3)|((wrap(X,8)**2+wrap(Y,64)**2)<3)
    seam = (X%64==0)|(Y%64==0)
    rgb = tone([190,184,167],b.n(37,4)*6+b.n()*4-30*seam-59*rivet)
    rgb[(Y>77)&(Y<95)] = (150,44,24)
    rgb[(Y>98)&(Y<105)] = (45,78,105)
    rgb[pane<2.5] = (112,115,113)
    rgb[pane<1] = (23,36,55)
    yield tile('plane_skin',rgb)
    pole = abs(X-64)<6
    wire = ((abs(Y-24)<3)&(abs(X-64)<49))|((abs(Y-34)<2)&(abs(X-64)<31))
    cap = ((abs(abs(X-64)-43)<4)&(abs(Y-19)<5))
    timber = tone([118,81,56],b.n(68,4)*10)
    timber[cap] = (125,184,169)
    stripe = (Y>91)&(Y<99)
    timber[stripe] = (222,132,38)
    yield tile('pole',timber,stripe*12,~(pole|wire|cap))


# Use almost no height. Lamps in perspective, two masts and an aqueduct
# interrupt a long level line, with open black salt between the clusters.
def skyline():
    far,near = r.layers()
    r.ridge(far,[(0,4),(93,9),(206,2),(405,2),(509,7),(601,4),(805,2)],r.BLUE,19)
    d = ImageDraw.Draw(near)
    d.line((0,63,1023,63),r.INK)
    for x in (87,303,718):
        h = x%17+11
        d.line((x,63,x,63-h),r.INK)
        for y in range(63-h,61,8):
            d.point((x,y),r.RED)
    for x in (118,216,318,561,794,928):
        for k in range(10):
            u = x+round(1.05**k*k*3)
            d.point((u,61-k//6),r.AMBER if k<8 else r.WHITE)
    for x in range(408,504,12):
        d.line((x,53,x,63),r.INK,2)
        d.arc((x,53,x+12,66),180,360,r.INK,2)
    d.line((408,52,504,52),r.INK,2)
    yield from r.panorama('flats',far,near)


# Share only the two salt surfaces' noise, independent of other regions.
def paintings():
    b = Brush(219)
    yield from crust(b)
    yield from wreck(b)
    yield from skyline()
