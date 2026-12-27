"""Kinds of things a region can hold, and what their six numbers mean.

    r.thing("lamp", (2, 3, 2.4), 0, 1, 0, 0, name="Lamp3", target="gate")

p0 .. p5 follow the yaw. `name` ties a thing to the piece, the light or the figure of the
same name; `target` is the name of whatever is told when something happens to it: another
thing, a piece, or a word the region's own code listens to. Lengths among the numbers are
centimetres, times seconds, unless it says otherwise. What is not given is 0.

Numbers of kinds only grow: append, never renumber. Run this module after a change; it
writes root/delve2/things.h.

 1 start      p0 number of the entry (0: where the game begins here); yaw: where one looks
 2 dog        a creature, short for beast 1
 3 bed        p0 number (1, 2 ... in this region, each once), p1 what it is: 0 cot, 1 pallet,
              2 stone, 3 child's, 4 the very small one, -1 nothing drawn. One wakes beside it,
              looking along yaw
 4 crystal    p0 worth (0 counts as 1; 5 for a cluster)
 5 door       name: the piece of its leaf (with moves=True). p0 its number in the portal, or -1;
              p1 how it opens: 0 up, 1 down, 2 aside along yaw, 3 turns about its pivot,
              4 falls over along yaw; p2 lock: 0 opens to the sign, 1 only when told, 2 the
              sign works from the side that yaw points to, 3 already open; p3 made of: 0 wood
              (burns), 1 iron, 2 stone, 3 something very large; p4 how far, cm or degrees
              (0: its own size, or 95); p5 1: closes again behind one
 6 lamp       name: its light (style="own"). p0 what one sees: 0 nothing, 1 lantern, 2 candle-
              stick, 3 chandelier, 4 standing lamp, 5 brazier, 6 a crystal; p1 1: burns from
              the start; p2 what lights it: 0 LIGHT or FIRE, 1 only FIRE, 2 only when told,
              3 it lights itself when one comes near and goes out behind one; p3 goes out
              after so many seconds. Tells target on and off
 7 sign       a carved sign. p0 number: 0 LIGHT, 1 DARK, 2 PUSH, 3 PULL, 4 OPEN, 5 CLOSE, 6 FIRE,
              7 COLD, 8 WAKE, 9 SLEEP, 10 RISE, 11 FALL, 12 AFTER, 13 BEFORE, 14 HELLO,
              15 GOODBYE; p1 height; p2 0 cut in stone, a light runs along it when one is near,
              1 chalk, 2 shines always, 3 chalk, standing on its head. yaw: out of the wall.
              Learnt by standing before it
 8 figure     name: a figure of figures.h in small letters. p0 movement, p1 pose or -1 to let it
              move, p2 size in percent (0: 100), p3 radius of what one runs into (0: nothing),
              p4 its height (0: as made)
 9 chest      p0 crystals in it; opens to OPEN
10 wheel      name: a piece that turns. PUSH or WAKE: on, PULL or SLEEP: off; p0 turns back
              after so many seconds; p1 1: only signs of sleep and waking move it
11 bell       p0 note 0 .. 7; rings when pushed or struck; tells target each time
12 ring       PULL draws one to it; p0 reach in m (0: 18)
13 lift       name: its piece. RISE and FALL; p0 .. p3 heights of its stops (from where it was
              built, going up; unused ones 0), p4 the stop where it begins, p5 cm a second
14 exit       p0 region: 0 home, 1 shaft, 2 mine, 3 halls, 4 sea, 5 wood, 6 house, 7 small;
              p1 number of the entry there; p2 reach; p3 1: only after it has been told
15 beast      p0 1 dog, 2 porridge, 3 bird, 4 moon, 5 fish, 6 soldier, 7 horse, 8 tree, 9 guest,
              10 gown, 11 answerer, 12 bigdog, 13 precentor, 14 bigfish, 15 sun, 16 mother,
              17 gooddog, 18 verger, 19 lamplighter; p1 0 stands about, 1 asleep, 2 walks to
              the things named after it (NAME_1, NAME_2 ...), 3 waits until told; p2 the sign
              on its breast or that it writes (number + 1), p3 size in percent, p4 how many,
              p5 1: does not come back once it is gone. Tells target when it is out of the way
16 loose      p0 1 crate, 2 barrel, 3 ball, 4 wheel, 5 cart (on rails along yaw), 6 stone
17 burn       name: a piece that burns away: p0 0 web, 1 roots, 2 timber
18 ruin       name: a piece, broken; NAME_whole: the same, whole (hidden). BEFORE makes it whole,
              AFTER breaks it; p0 1: whole at first; p1 stays whole so many seconds (0: for good)
19 crack      name: a piece of wall that breaks: p0 0 easily (a thrown wheel, AFTER, a great
              word), 1 only by a great word
20 seed       AFTER: a tree. p0 0 a hand lying flat (a step), 1 a hand that reaches along yaw (a
              bridge), 2 a hand that lifts whoever stands on it; p1 height, p2 length;
              name: its piece (hidden) if it is not to be a figure
21 fall       name: a piece of falling water; NAME_ice: the same frozen (hidden), can be climbed;
              p0 seconds it stays frozen (0: 40)
22 plate      name: its piece; pressed by whoever or whatever stands on it: p0 how heavy (0 any-
              body, 2 a crate, 4 a cart); tells target on and off
23 face       a stone face that says a sign: p0 which, p1 how far it hears (m), p2 ticks a stroke
              (0: 30), p3 strength; tells target when it has been answered
24 picture    a mural or drawing worth finding: p0 0 .. 11 chalk_01 .. chalk_12, 12 .. 21
              mural_01 .. mural_10
25 scene      a silent scene (story.md): p0 its number, p1 reach. yaw turns it
26 goal       where HELLO leads: p0 order; done as soon as `target` has been told on, or, without
              a target, when one has been there
27 logic      told on by p0 different things named in their targets: then tells its own target;
              p1 1: stays on
28 area       p0, p1, p2 half its width along x, y, z; p3 0 tells target once when one gets in,
              1 while one is in it, 2 (void) one falls, loses a flame and is put back
29 sound      p0 HUM_* of audio.h, p1 how loud 0 .. 255, p2 reach in m
30 room       for the zone it stands in: p0 ROOM_* of audio.h
31 title      the name of the place comes up when one gets here for the first time: name: the text
32 ice        name: a piece of ice that FIRE melts
33 hint       p0 0 write, 1 say, 2 jump, 3 dash, 4 crouch, 5 book, 6 walk, 7 spark; p1 reach
34 talk       p0 number of the line (hud.c), p1 reach
35 hanging    name: a piece that FALL (or a blow) brings down; p0 how far it falls
36 mover      name: a piece that goes p0, p1, p2 along x, y, z when told on, in p3 tenths of a
              second (0: 20), and back when told off; p4 1: goes to and fro by itself
37 spawn      when told: p0 a beast (as 15), p1 how many, p2 seconds between them
38 way        a place for creatures that walk about (15, p1 = 2)
39 climb      p0 half its width, p1 its height: a wall one can climb (roots, ladder), yaw out of it
40 light      name: a light (style="own") that is told on and off, or p0 1: on from the start
"""
from pathlib import Path

KINDS = {
    "start": 1, "dog": 2, "bed": 3, "crystal": 4, "door": 5,
    "lamp": 6, "sign": 7, "figure": 8, "chest": 9, "wheel": 10,
    "bell": 11, "ring": 12, "lift": 13, "exit": 14, "beast": 15,
    "loose": 16, "burn": 17, "ruin": 18, "crack": 19, "seed": 20,
    "fall": 21, "plate": 22, "face": 23, "picture": 24, "scene": 25,
    "goal": 26, "logic": 27, "area": 28, "sound": 29, "room": 30,
    "title": 31, "ice": 32, "hint": 33, "talk": 34, "hanging": 35,
    "mover": 36, "spawn": 37, "way": 38, "climb": 39, "light": 40,
}


def header():
    """Generate matching C constants and reject accidental aliases."""
    if len(set(KINDS.values())) != len(KINDS):
        raise ValueError("two thing kinds share a number")
    lines = ["/* Kinds of things, generated by tools/kit/kinds.py, which says what they are. */",
             "#ifndef THINGS_H", "#define THINGS_H", ""]
    lines.extend(f"#define THING_{name.upper()} {number}" for name, number in KINDS.items())
    return "\n".join(lines + ["", "#endif", ""])


if __name__ == "__main__":
    (Path(__file__).resolve().parents[2] / "things.h").write_text(header())
