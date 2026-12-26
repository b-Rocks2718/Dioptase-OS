"""A route to learn by touch. Survey each turn at step and clap range,
including the narrow places where the floor changes underfoot.
"""
import worldkit as k
from . import shell, gallery, nave, reeds, choir

VIEWS = [(32,40,120,0,-25),(39,34,119,13,20),(48,34,111,-90,10),
         (49,34,85,0,7),(69,34,87,90,4),
         (43,34,105,-159,5),(71,34,98,180,2),(71,34,116,46,35),
         (72,35,123,0,-49),(87,34,113,-90,3),
         (87,34,69,-66,25),(98,34,70,-29,28),(89,34,44,0,11),
         (118,41,44,9,12),(145,47,44,0,9),
         (157,34,111,90,22),(139,34,188,-38,8),(126,34,182,190,1),
         (143,34,192,10,44),(170,34,181,-15,17),
         (119,34,153,-90,16),(120,34,140,-90,6),(116,35,130,-23,5),
         (127,34,120,180,12),(100,40,120,3,-12),
         (85,34,135,90,12)]
SECTIONS = [((0,120),(239,120)),((120,0),(120,239)),((0,44),(239,44)),
            ((88,0),(88,239)),((0,185),(239,185)),((69,0),(69,239))]


def build():
    """Install the halls in travel order before sealing the outer rind."""
    w = k.World("hush",seed=223)
    shell.build(w)
    gallery.build(w)
    nave.build(w)
    reeds.build(w)
    choir.build(w)
    k.seal(w)
    return w
