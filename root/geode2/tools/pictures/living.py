"""One-block mechanisms get a simple silhouette in a dark recess. Brass
conductors become lemon when live. Bells and brittle glass share pitch marks.
"""
import numpy as np
from .paint import grid,paint,over,octagon,wood,cells,beds

# Eight pitch positions run clockwise from the crown. Matching glass repeats
# the position, with a fracture running through the centre.
def resonator(name,a,b,r):
    pitch = int(name[-1])
    angle = pitch*np.pi/4
    p = a*np.sin(angle)-b*np.cos(angle)
    q = a*np.cos(angle)+b*np.sin(angle)
    ramp = ("purple","azure","jade","gold","cap","pink","aqua","lime")[pitch]
    glass = name.startswith("brittle")
    face = paint("iris" if glass else "brass",np.select([r>7,r>6,r>5],[0,3,1],0))
    if glass:
        crack = abs(q+.45*p+np.where(p>1,-1,1))<.85
        face = paint("iris",np.where(crack,4,2),np.where((np.maximum(abs(a),abs(b))>7)|crack,0,-1))
    else:
        face = over(face,(r<4)&(r>2),"brass",3)
        face = over(face,r<1.5,"bone",3)
    return over(face,(p>1)&(p<7)&(abs(q)<2),"purple" if glass else ramp,np.where(p>4,3,2),2)

# Express machine parts in local coordinates about the axle.
def draw(name,n):
    if name.startswith("glowcap_out"):
        # The same mushroom once its light has been eaten: grey, nothing shines.
        rgb,light = draw(name.replace("_out",""),n)
        grey = rgb.mean(axis=2,keepdims=True)
        return grey*.55+rgb*.12+.05,np.zeros_like(light)
    x,y,u,v = grid(n)
    if name.startswith("root"):
        return wood("olive",x,y,u,v,name=="root_end")
    if name=="ice":
        d,e = cells(x+y,y)
        return paint("ice",np.select([e-d<1.2,beds(u,v)>1.2],[4,1],2))
    a,b = x-8,y-8
    A,B = abs(a),abs(b)
    r = octagon(a,b)
    edge = np.maximum(A,B)
    spoke = np.minimum(np.minimum(A,B),abs(A-B)*.71)
    angle = np.arctan2(b,a)
    face = paint("slate",np.select([edge>7,r>8,r>6],[0,3,2],0))
    if name.startswith(("bell","brittle")):
        return resonator(name,a,b,r)
    if name.startswith("seed"):
        d = np.hypot(a*.94,b*.79)+.21*b
        face = paint("earth",np.where(d>6,1,2))
        face = over(face,d<5,"lime",np.where(A<1,1,2+(d<4)))
        bud = (A+abs(b+2)<3.5) if name=="seed_top" else ((A<1)&(b<2)&(b>-6))
        return over(face,bud,"lime",4,3)
    if name.startswith("glowcap"):
        if name.endswith("bottom"):
            return paint("aqua",np.where(spoke<1,1,3),np.where(r<2,2,0))
        face = paint("jade",np.where(r<6,2,1))
        if name.endswith("top"):
            return over(face,(abs(r-5)<1)&(spoke<1.4),"aqua",4,3)
        hem = b-.28*A
        face = over(face,hem>1,"teal",np.where(A<3,3,0))
        return over(face,abs(hem)<1.2,"aqua",4,3)
    if name.startswith("lantern"):
        face = over(face,(r>5)&(r<7),"brass",2)
        if name!="lantern":
            return over(face,r<3,"gold",np.where(B<3,4,2),3)
        # Panes between thin bars, and a flame in the middle of them.
        pane = (A<6)&(B<6)&(abs(A-3.5)>.6)&(abs(b+3.5)>.6)
        flame = A+np.where(b<1.5,.42*(1.5-b),1.1*(b-1.5))<2.6
        return over(face,pane,"gold",np.where(flame,4,np.where(A<3.5,2,1)),3)
    if name=="spring":
        face = over(face,r<7,"sea",np.where(r<5,0,2))
        drop = np.where(b<1,A+(.45*(1-b)),np.hypot(a,b-1))
        return over(face,drop<3.7,"surf",np.where(drop<2,4,2),2)
    if name=="float":
        face = paint("iris",np.where(r>7,1,3))
        return over(face,(A<6)&(abs(b-.75*A+3)<1.3),"ice",4,3)
    if name=="ballast":
        return over(face,(A<5)&(abs(b+.75*A-3)<2),"flint",2)
    if name in ("fan","wheel","helm"):

        if name=="fan":
            blade = np.cos(4*angle+r*.55)>-.1
        elif name=="wheel":
            blade = (np.minimum(A,B)<1)|(abs(r-5)<1)
        else:
            blade = (spoke<.72)|(abs(r-4)<1)
        face = over(face,(r<7)&blade,"fog" if name=="fan" else "oak",3)
        return over(face,r<2,"gold",2)
    if name in ("helm_top","helm_side","fan_side","wheel_top"):
        if name=="helm_side":
            face = over(face,A<4,"oak",2)
            return over(face,(A<5)&(B>4),"brass",3)
        if name=="helm_top":
            return over(face,(A<5)&(abs(b-.9*A+3)<1.4),"cap",3)
        return over(face,(A<6)&(B%4<2),"oak" if name!="fan_side" else "fog",2)
    if name=="ember":
        flame = np.hypot(a,b-2)+.27*b+.72*np.sin(u*2+v)
        face = over(face,flame<5,"cap",2)
        return over(face,flame<3.6,"fire",np.where(flame<2,4,2),2)
    if name.startswith("blast"):
        face = over(face,edge<6,"cap",2)
        cross = abs(A-B)<1.5 if name=="blast" else abs(r-3)<1.2
        return over(face,cross&(edge<5),"bone",3)
    if name.startswith("gate"):
        bars = A%4<2 if name=="gate" else B%4<2
        return over(face,bars,"flint",np.where(B>5,1,3))
    if name.startswith(("mover","drill")):
        pattern = {"mover_front":(r<6)&(r>2),"mover_side":(B>4)|(A<2),
                   "mover_back":(r<4),"mover_rod":A<3,
                   "drill_front":(r<7)&(np.cos(angle*2+r*1.55)>0)}
        return over(face,pattern[name],"brass",np.where(r<3,4,2))
    on = name.endswith("_on") or name.startswith("spark")
    key = name.removesuffix("_on")
    if key=="wire":
        trace = (np.minimum(A,B)<1)|(r<3)
    elif key=="switch":
        face = over(face,(A<4)&(B<6),"flint",2)
        trace = (A<3)&(abs(b+(3 if on else -3))<2)
    elif key=="plate_side":
        return over(face,B>5,"copper",2)
    elif key=="plate":
        face = over(face,r<5,"flint",2)
        trace = abs(r-5)<1
    elif key=="eye":
        face = over(face,A+1.45*B<7,"bone",3)
        trace = (A<2)&(B<3)
    elif key=="inverter":
        trace = ((a<1)&(a>-5)&(B<2-.65*a))|(np.hypot(a-4,b)<2)
    elif key=="lamp":
        trace = (r<5)&(A>1)&(B>1)
    elif key=="spark":
        trace = (abs(a+.62*b)<1.45)&(B<6)|(B<1)&(A<4)
    elif key=="spark_top":
        trace = (r<6)&(np.minimum(A,B)<1)
    else:
        raise ValueError(f"Unknown mechanism {name}")
    return over(face,trace,"gold" if on else "copper",3 if on else 2,2 if on else 0)
