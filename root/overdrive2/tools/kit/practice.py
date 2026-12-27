"""The isolated steel training lanes appended to the small test circuit.
Place the car by edge name to try each manoeuvre in the script player.
"""
from .world import World, LAMP_ROW
from .build import surface, pipe


def practice():
    """Exercise a wall, a full twist, a turning ramp pair and a pipe seam."""
    w = World("practice")
    twist = w.road("twist",[(1500,0,20),(1500,200,20),("roll",360,192),(1500,560,20)],
                   width=10,lanes=1,ground="steel",bank=0)
    twist.bank(20,180,90,48)
    deck = w.road("deck",[(1700,0,20),(1700,260,20,150),(1770,460,20,150),(1770,720,20)],
                  width=10,lanes=1,ground="steel",bank=0)
    under = w.under(deck,216,496,14,ramp=128)
    for r in (twist,deck,under,*under.ramps):
        surface(w,r,kind="steel_deck",step=4,far=12)
        if r is not deck:
            for s in range(6,int(r.length),18):
                side = 1 if s%36==6 else -1
                w.lamp(r.place(s,side*4.8,1.6),(85,184,255),.26,LAMP_ROW,22,42)
                w.lamp(r.place(s,0,5),(96,155,255),reach=22,power=42,glow=False)
    tube = w.road("pipe",[(2000,0,20),(2000,112,20)],width=50.26548246,lanes=1,ground="steel")
    pipe(w,tube,radius=8)
    return w
