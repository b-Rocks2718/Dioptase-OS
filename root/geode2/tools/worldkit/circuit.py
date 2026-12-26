"""A ten-step-per-second electrical reference for builders. Contacts and
wires resolve together. An inverter supplies its previous output while it
samples the new input. Eyes sample the previous lamps. All public positions use x, y, z.
"""
from collections import deque
from copy import copy
import numpy as np
from blocks import BLOCKS
from .canvas import block, SIZE, HEIGHT
from .terrain import SOLID

TICKS = 10
PUSH_LIMIT = 6
DIR = ((1,0,0),(-1,0,0),(0,0,1),(0,0,-1),(0,1,0),(0,-1,0))
UP, DOWN = DIR[4:]
STATES = {"wire","plate","switch","eye","inverter","lamp"}
PART = np.array(["part" in b.flags for b in BLOCKS])


def add(p,d):
    """Offset one cell along a face normal."""
    return tuple(a+b for a,b in zip(p,d))


def adjacent(p):
    """Electrical contacts never pass through a corner."""
    return (add(p,d) for d in DIR)


def close(p,q,r):
    """Test centre distance, including the boundary of an eye's range."""
    return sum((a-b)**2 for a,b in zip(p,q)) <= r*r


def spread(seeds, cells):
    """Energize connected wire runs or open whole leaves of a gate."""
    found = set(seeds) & cells
    todo = deque(found)
    while todo:
        for q in adjacent(todo.popleft()):
            if q in cells and q not in found:
                found.add(q)
                todo.append(q)
    return found


class Circuit:
    """Own a private canvas and sparse part index. Edit it with put between
    ticks. snapshot returns a separate world ready for routes or the viewer.
    """
    def __init__(self,w):
        """Import every circuit, directional mark and brass walker in the world."""
        self.world = copy(w)
        self.world.type = w.type.copy()
        self.parts = {}
        self.dirs = {}
        self.clerks = []
        self.posts = {}
        self.contacts = {}
        self.flow = set()
        self.lit = set()
        self.on = set()
        self.open = set()
        self.events = []
        self.drilling = {}
        self.tick = 0
        for x,z,y in np.argwhere(PART[w.type]).tolist():
            p = (x,y,z)
            name = self.get(p)
            self.parts[p] = "mover" if name=="mover_out" else name.removesuffix("_on")
            if name.endswith("_on") or name=="mover_out":
                self.on.add(p)
        for m in w.marks:
            p = (int(m.x),int(m.y),int(m.z))
            if m.kind=="seed":
                self.dirs[p] = DIR[m.params[0]]
            if m.kind=="creature" and m.params[0]==5:
                self.clerks.append((p,(round(np.cos(np.radians(m.yaw))),0,round(np.sin(np.radians(m.yaw))))))
            if m.kind=="lamp":
                self.posts[m.params[0]] = p
            if m.kind=="signal" and m.params[0] in (41,42,43):
                self.contacts[m.params[0]] = p
        if hasattr(w,"_flow"):
            self.flow = {(x,y,z) for x,z,y in np.argwhere(w._flow).tolist()}

    def get(self,p):
        """Read a cell by name. The outer boundary cannot be pushed or drilled."""
        x,y,z = p
        if not (0<=x<SIZE and 0<=z<SIZE and 0<=y<HEIGHT):
            return "rind_black"
        return BLOCKS[self.world.type[x,z,y]].name

    def put(self,p,name,direction=None):
        """Install or remove a part, resetting any stored charge at this point."""
        x,y,z = p
        if not (0<=x<SIZE and 0<=z<SIZE and 0<=y<HEIGHT):
            raise ValueError(f"circuit cannot place {name} outside world at {p}")
        n = block(name)
        name = BLOCKS[n].name
        if direction is not None and direction not in range(6):
            raise ValueError(f"circuit direction at {p} must be 0..5, got {direction}")
        self.world.type[x,z,y] = n
        self.parts.pop(p,None)
        self.dirs.pop(p,None)
        self.on.discard(p)
        self.open.discard(p)
        self.drilling.pop(p,None)
        if PART[n]:
            self.parts[p] = "mover" if name=="mover_out" else name.removesuffix("_on")
        if name.endswith("_on") or name=="mover_out":
            self.on.add(p)
        if direction is not None:
            self.dirs[p] = DIR[direction]

    def toggle(self,p):
        """Latch a hand switch until the next use."""
        if self.parts.get(p)!="switch":
            raise ValueError(f"expected switch at {p}, found {self.get(p)}")
        self.put(p,"switch" if p in self.on else "switch_on")

    def advance(self):
        """Move each clerk one tile. Prefer straight travel, turn at a bend,
        reverse at a barrier and stay put if the return is also blocked.
        """
        for i,(p,d) in enumerate(self.clerks):
            back = tuple(-v for v in d)
            ahead = add(p,d)
            blocked = ahead not in self.open and SOLID[block(self.get(ahead))]
            options = [back] if blocked else [d,(-d[2],0,d[0]),(d[2],0,-d[0]),back]
            for direction in options:
                q = add(p,direction)
                if self.get(add(q,DOWN)) not in ("brass","plate","plate_on"):
                    continue
                if q not in self.open and SOLID[block(self.get(q))]:
                    continue
                self.clerks[i] = q,direction
                break

    def _sources(self,player,light):
        """Evaluate source conditions against the previous resolved state."""
        feet = {p for p,d in self.clerks}
        if player is not None:
            feet.add(player)
        lamps = [p for p in self.on if self.parts.get(p)=="lamp"]
        for p,name in self.parts.items():
            if name=="spark" or (name=="switch" and p in self.on):
                yield p
            elif name=="plate" and (add(p,UP) in feet or SOLID[block(self.get(add(p,UP)))]):
                yield p
            elif name=="eye" and ((light and player is not None and close(p,player,5)) or
                                  any(close(p,self.posts[i],8) for i in self.lit) or
                                  any(close(p,q,6) for q in lamps)):
                yield p
            elif name=="wheel" and any(q in self.flow or self.get(q)=="fall" for q in adjacent(p)):
                yield p
            elif name=="inverter" and p in self.on:
                yield p

    def _push(self,p):
        """Move the row atomically on a rising edge. An obstructed stroke
        leaves every block where it was, including the pusher itself.
        """
        d = self.dirs[p]
        row = []
        q = add(p,d)
        while SOLID[block(self.get(q))]:
            name = self.get(q)
            b = BLOCKS[block(name)]
            if len(row)>=PUSH_LIMIT or b.dig in ("none","hard","shell") or "still" in b.flags:
                return
            row.append((q,name,self.dirs.get(q)))
            q = add(q,d)
        for pos,name,direction in reversed(row):
            self.put(add(pos,d),name,None if direction is None else DIR.index(direction))
        self.put(add(p,d),"mover_head")
        self.world.type[p[0],p[2],p[1]] = block("mover_out")
        self.events.append(("push",p))

    def step(self,player=None,light=True):
        """Resolve one tenth of a second. Fans, bells and blasts emit events.
        The caller supplies a player's foot cell and the lit post numbers.
        """
        self.tick += 1
        self.events = []
        sources = set(self._sources(player,light))
        powered = {q for p in sources for q in adjacent(p)
                   if self.parts[p]!="inverter" or q!=add(p,DOWN)}
        wires = spread(powered,{p for p,v in self.parts.items() if v=="wire"})
        powered.update(q for p in wires for q in adjacent(p))
        gates = {p for p,v in self.parts.items() if v=="gate"}
        self.open = spread(powered,gates)
        live = sources | wires | self.open
        for p,name in self.parts.items():
            # Latch the next output only after propagating the previous one.
            # A cold inverter cannot drive a receiver on its very first tick.
            if name=="inverter":
                below = add(p,DOWN)
                live.discard(p)
                if self.parts.get(below)=="wire" and below not in wires:
                    live.add(p)
            elif p in powered and (name in ("drill","lamp","fan","blast","mover") or name.startswith("bell")):
                live.add(p)
        old = self.on
        self.on = live
        for p,name in sorted(self.parts.items()):
            if self.parts.get(p)!=name:
                continue
            x,y,z = p
            if name in STATES:
                self.world.type[x,z,y] = block(name+("_on" if p in live else ""))
            if name in ("mover","drill","fan") and p not in self.dirs:
                raise ValueError(f"{name} at {p} needs a seed direction mark")
            if name=="mover":
                if p in live and p not in old:
                    self._push(p)
                elif p not in live and self.get(p)=="mover_out":
                    target = add(p,self.dirs[p])
                    if self.get(target)=="mover_head":
                        self.put(target,"air")
                    self.world.type[x,z,y] = block("mover")
            elif name=="drill":
                self.drilling[p] = self.drilling.get(p,0)+1 if p in live else 0
                if self.drilling[p] == TICKS:
                    self.drilling[p] = 0
                    q = add(p,self.dirs[p])
                    if BLOCKS[block(self.get(q))].dig not in ("none","hard","shell"):
                        self.put(q,"air")
                        self.events.append(("dig",q))
            elif p in live and (name=="fan" or (p not in old and (name=="blast" or name.startswith("bell")))):
                self.events.append((name,p))
        return {n for n,p in self.contacts.items() if p in self.on and self.parts.get(p)=="wire"}

    def snapshot(self):
        """Remove open gate cells only in the exported collision volume."""
        w = copy(self.world)
        w.type = self.world.type.copy()
        for x,y,z in self.open:
            w.type[x,z,y] = 0
        return w
