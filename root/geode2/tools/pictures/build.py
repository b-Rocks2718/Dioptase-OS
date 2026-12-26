"""Sawn timbers, plain brickwork and dyed twill for player-built houses.
Small fittings use strong enclosed shapes against the quieter wall materials.
"""
import numpy as np
from .paint import grid,paint,over,courses,wood,beds

DYES = dict(white="chalk",red="cap",orange="fire",yellow="gold",
            green="leaf",blue="azure",violet="purple",black="night")

# Use the same weave on every dye so fabrics join across colour changes.
def draw(name,n):
    x,y,u,v = grid(n)
    if name.startswith("cloth_"):
        return paint(DYES[name[6:]],np.where((x+y)%8<3,3,2))
    if name=="beam_end":
        return wood("bark",x,y,u,v,True)
    if name=="beam":
        grain = (x+.76*np.sin(v)+.54*np.sin(u+v))%8
        return paint("bark",np.select([x%16<2,grain<2],[0,1],2))
    if name=="planks":
        line = (y+.48*np.sin(u*2+v))%8
        return paint("earth",np.select([y%8<1,(line<3)&(np.cos(u+v)>0)],[1,3],2))
    if name in ("stonebrick","redbrick"):
        depth,shift = courses(x,y,16,8)
        return paint("brick" if name=="redbrick" else "flint",np.where(depth<1,0,2+shift))
    if name=="plaster":
        return paint("chalk",np.where(beds(u,v)>1.2,2,3))
    edge = np.maximum(abs(x-8),abs(y-8))
    if name=="glass":
        streak = ((x+y==12)|(x+y==15))&(x>2)&(x<10)
        return paint("surf",np.where(edge>7,2,4),np.where((edge>7)|streak,0,-1))
    if name=="crate":
        return paint("oak",np.select([edge>7,edge>5,abs(x-y)<2,x%4<1],[0,3,3,1],2))
    if name=="shelf":
        face = paint("bark",np.where(y%8<2,3,0))
        for i,ramp in enumerate(("wine","moss","honey","dusk","cap")):
            slot = (x+np.floor(y/8)*6)%16
            face = over(face,(slot>=3*i)&(slot<3*i+2)&(y%8>2+i%2),ramp,2)
        return face
    raise ValueError(f"Unknown building face {name}")
