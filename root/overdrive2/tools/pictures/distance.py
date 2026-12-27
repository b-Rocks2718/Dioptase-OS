"""Night from the mountain roads. At two metres to a pixel the whole
city is a pattern of lamps. Only the main avenues are continuous.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, tile


# Follow the kink of the old quay with smaller streets on either bank.
# Each road that leaves the tile re-enters on the opposite side.
def valley():
    b = Brush(712)
    mask = Image.new('L',(128,128))
    d = ImageDraw.Draw(mask)
    for path in [
        [(0,27),(23,27),(46,18),(94,18),(112,27),(128,27)],
        [(0,91),(24,91),(54,74),(98,74),(115,91),(128,91)],
        [(24,0),(24,58),(36,84),(36,103),(24,115),(24,128)],
        [(87,0),(87,18),(60,47),(60,87),(87,114),(87,128)],
        [(24,58),(32,50),(60,50),(81,47),(93,35),(112,27)],
        [(98,74),(98,57),(105,50),(128,50)],
        [(0,50),(7,50),(17,58),(24,58)],
        [(60,87),(43,103),(36,103),(10,103),(4,109),(4,128)],
        [(4,0),(4,27)], [(115,91),(115,114),(87,114)]]:
        d.line(path,1)
    streets = np.asarray(mask)>0
    d.line([(0,65),(16,65),(30,71),(40,71),(81,30),(95,30),
            (115,50),(115,57),(123,65),(128,65)],2)
    d.line([(71,0),(71,18),(45,45),(45,70),(71,96),(71,128)],2)
    artery = np.asarray(mask)==2
    crossing = streets & artery
    orange = np.array([202,104,32])
    white = np.array([192,216,244])
    rgb = np.full((128,128,3),[2.,4.,9.])
    lamps = b.rng.random(X.shape)
    blocks = (b.n(8)>-.18)&(((X+Y)%9==2)|((X-Y)%11==4))
    windows = (lamps>.986)|(blocks&(lamps>.80))
    rgb[windows] = np.where((b.n()[windows]>.2)[:,None],orange,white)*.54
    rgb[streets] = (orange*(.21+.76*lamps[streets,None]))
    rgb[artery] = (white*(.43+.57*lamps[artery,None]))
    rgb[crossing] = (255,235,165)
    rgb += sum(np.roll(rgb,s,a) for a in (0,1) for s in (-1,1))*.059
    return tile('city_below',rgb,31)


# Nebulae in two arms divided by a dark rift. Work in sky angles,
# compensating for the different horizontal and vertical pixel scales.
def galaxy():
    rng = np.random.default_rng(1365)
    y,x = np.mgrid[:128,:512]
    ang = (x-102)*2*np.pi/512
    v = y - 73 + 42*np.cos(ang) + 7*np.sin(3*ang)

    # Leave an extra two knots at each side for the bicubic taps.
    # Longitude alone is periodic here.
    def gas(n):
        field = rng.normal(size=(n,2*n)).astype('f')
        pad = Image.fromarray(np.pad(field,((0,0),(2,2)),mode='wrap'))
        return np.asarray(pad.resize((512,128),Image.Resampling.BICUBIC,
                                     box=(2,0,2+2*n,n)))

    broad, knots, dust, flecks = [gas(i) for i in (10,22,49,97)]
    ridge = v + broad*4 + knots*2 + dust
    fall = np.minimum(1,np.minimum(y,127-y)/14)
    centre = np.exp(2.6*(np.cos(ang-.33)-1))
    width = 11+8*centre
    arm = np.exp(-.5*(ridge/width)**2)*fall
    split = np.exp(-.5*((ridge+2+4*knots+2*dust)/3.6)**2)
    density = arm*(.38+.72*centre)*(1-.87*split)
    density *= np.clip(1+.27*broad+.27*knots+.22*dust+.2*flecks,0,2)
    field = density[...,None]*[30,41,77]
    field += (density**1.6*centre)[...,None]*[62,34,9]
    # Sparse hot stars with a blue halo and many unresolved points.
    bright = rng.random(y.shape)
    points = np.maximum(0,1-bright/np.maximum(.00001,.14*density+.011*arm))
    field += points[...,None]**4*[114,135,178]
    stars = bright < .0038*arm
    field += sum(np.roll(stars.astype(float),s,a) for a in (0,1)
                 for s in (-1,1))[...,None]*[21,29,47]
    field[stars] = [254,244,216]
    holes = field.max(2)<rng.uniform(5,16,size=y.shape)
    for k in range(4):
        col = slice(k*128,k*128+128)
        yield tile(f'milky_{k}',field[:,col],31,holes[:,col])


# Append new night paintings without moving any of the original panoramas.
def paintings():
    yield valley()
    yield from galaxy()
    # One cut-out per pole, arm and lamp. A broad hood over the bulb
    # holds the silhouette together as the mip gets smaller.
    arm = (Y<9)&(X>=11)&(X<119)
    post = ((X>=108)&(X<119)&(Y>6))|((X>=104)&(X<123)&(Y>104))
    brace = (np.abs(X-3*Y-42)<6)&(Y<24)
    hood = (X<55)&(Y<14)
    glass = (Y>=10)&(Y<=14)&(X<48)&(X>=5)
    metal = np.where((X%9<4)[...,None],[48,50,60],[84,69,53])
    metal[glass] = [255,154,48]
    yield tile('quay_lamp',metal,glass*31,~(post|arm|brace|hood))
