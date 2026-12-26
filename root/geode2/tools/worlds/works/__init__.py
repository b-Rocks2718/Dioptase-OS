"""Three dockside shops around a sunken glass hall. The camera survey
records where the player stands, including the lower inspection galleries.
"""
import worldkit as k
from . import iron, yard, counting, foundry, engine, places, light

VIEWS = [(120,30,224,-90,18),(120,30,207,-90,16),(118,30,200,-70,-43),
         (150,30,161,-128,31),(80,30,86,42,20),
         (114,30,208,-90,5),(104,30,198,-74,9),(93,30,189,-90,-8),(95,39,174,-90,1),(97,40,166,180,10),
         (60,30,136,-101,35),(55,30,116,-50,33),(55,40,112,-90,44),(43,60,93,0,10),(26,30,120,180,7),
         (161,30,81,23,25),(179,30,101,-124,27),(171,36,115,-13,-14),(178,36,114,-4,38),(186,30,126,57,6),
         (116,30,158,-61,12),(110,30,146,-72,15),(126,12,137,-104,37),(120,12,129,-90,9),(138,12,112,-72,32),
         (126,57,190,-96,9),(120,30,197,-90,26),(118,30,173,-87,35),(82,30,171,90,21)]
SECTIONS = [((0,120),(239,120)),((120,0),(120,239)),((0,175),(239,175)),
            ((0,104),(239,104)),((53,0),(53,239)),((185,0),(185,239))]


def build():
    """Set the natural rim, the common frame, then the working machinery."""
    w = k.World("works",seed=181)
    w.mark("start",120.5,30,224.5,yaw=-110)
    iron.basin(w)
    iron.counter(w)
    iron.arrival(w)
    yard.build(w)
    counting.build(w)
    foundry.build(w)
    engine.build(w)
    places.build(w)
    light.build(w)
    k.seal(w)
    return w
