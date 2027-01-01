#!/usr/bin/env python3
"""goods.py SEED STEPS: a script (play.c) of somebody who does everything at random that moves things about: digs and
builds, pours from stack to stack, into a chest and out of it, puts blocks on a raft, dies, travels, goes back a step, and
saves at any moment, also just before the power fails. Of three kinds of cloth, a spear and a coat, none of which one finds
anywhere, and of some furniture, it is known how many there are; after every step there have to be as many, wherever they are: nothing may be
lost, and nothing may be there twice."""
import random
import sys

# Yellow, green and violet cloth, a spear and a coat of star metal; lamp posts, kilns, beds and doors.
GOODS = {139: 180, 140: 99, 142: 57, 304: 1, 321: 1, 222: 4, 224: 3, 227: 3, 229: 4}
HOME = "realm 0 551 -181 59"
DEEP = "fill 210 %d 210 239 %d 239 %s"
PITCH = 19                                     # of the places for things (s_ui.h), and where they begin (s_pack.c)


def pack_place(r, chest):
    """Somewhere on the page, but not on what makes things."""
    kind = r.random()
    if chest and kind < .45: return 196 + r.randrange(6) * PITCH + 9, 60 + r.randrange(4) * PITCH + 9
    if chest and kind < .5: return 196 + r.choice((4, 5)) * PITCH + 9, 45
    if kind < .7: return 11 + r.randrange(9) * PITCH + 9, 158 + 9
    if kind < .95: return 11 + r.randrange(9) * PITCH + 9, 87 + r.randrange(3) * PITCH + 9
    return 11 + r.choice((0, 1, 2, 8)) * PITCH + 9, 45


def begins(r):
    """A save begins. So that it takes a while, a tile deep in the ground, where nobody comes, has been dug over."""
    deep = [DEEP % (y, y, r.choice(("stone", "planks", "stonebrick"))) for y in range(4, 9)]
    return (deep if r.random() < .7 else []) + ["autosave"]


def ends(r, often):
    """The power fails, and somebody goes on from what has been saved."""
    return ["sandload", "sandset tools 5"] if r.random() < often else []


def clicks(r, chest):
    """Things are poured about on a page; often while a save is under way."""
    n = r.randrange(3, 9)
    when = r.randrange(n) if r.random() < .4 else -1
    out = []
    for k in range(n):
        x, y = pack_place(r, chest)
        if k == when: out += begins(r)
        out.append("click %d %d%s" % (x, y, r.choice(("", "", " shift", " shift", " right"))))
        if r.random() < .05: out.append("key %d" % r.randrange(1, 10))
    out.append("shut")
    if when >= 0: out += ["hold - %.3f" % (r.random() * .5)] + ends(r, .7)
    return out


def save(r):
    """The world is saved, all of it, half of it or hardly at all, and meanwhile the hands go on."""
    out = begins(r)
    if r.random() < .6: out.append("hold %s %.3f" % (r.choice("lp"), r.random() * .5))
    elif r.random() < .7: out.append("hold - %.3f" % (r.random() ** 3 * .5))
    return out + ends(r, .5)


def hands(r, seconds):
    """Dig, build and walk, with whatever is in the hand."""
    out = ["key %d" % r.choice((1, 2, 3, 4, 7, 8, 9, 7, 8, 9))] if r.random() < .6 else []
    out.append("face %d %d" % (r.randrange(360), r.choice((-80, -65, -55, -45, -30, 0))))
    keys = r.choice(("", "w", "s", "a", "d", "wj")) + r.choice("lpp")
    out.append("hold %s %.2f" % (keys, r.random() * seconds))
    return out + save(r) if r.random() < .25 else out


def step(r):
    what = r.random()
    if what < .27: return hands(r, .9)
    if what < .36: return ["key b"] + clicks(r, False)
    if what < .50: return [HOME, "at 135.5 60.4 119.5", "tap e"] + clicks(r, True)
    if what < .64:                              # on the raft and off it
        out = ["realm 0 551 -181 83", "key %d" % r.choice((1, 1, 2, 3, 4)), "at %.1f 82.4 119.5" % r.choice((134.5, 135.5, 136.5))]
        out.append("hold %s %.2f" % (r.choice(("p", "p", "p", "l", "wp")), r.random() * .8))
        if r.random() < .3: out += ["realm 0 %d 700" % r.randrange(-900, 900), "realm 0 551 -181 83", "hold - 1.2"]
        return out + save(r) if r.random() < .25 else out
    if what < .69: return ["die", "tograve", "hold - 1"]
    if what < .74: return ["die"]
    if what < .80: return [r.choice(("goto %d %d" % (r.randrange(-900, 900), r.randrange(-900, 900)), "realm 1 %d %d" % (r.randrange(200), r.randrange(200)), "realm 0 551 -181"))]
    if what < .84: return ["have stone 3564"] + hands(r, .9)     # what is dug now finds no room
    if what < .88: return ["key %s" % r.choice("uuy")]
    if what < .93: return save(r)
    if what < .97: return ["sandload", "sandset tools 5"]
    return ["leave", "sandload"]


def main():
    seed, steps = int(sys.argv[1]), int(sys.argv[2])
    r = random.Random(seed)
    print("alone 1\nsandset tools 5\n" + DEEP % (4, 8, "stone"))              # first, so that a save writes it first
    print("block 135 59 119 stonebrick\nblock 135 60 119 chest")
    print("fill 129 78 112 145 82 125 stonebrick\nfill 129 83 112 145 88 125 air\nfill 133 81 113 144 82 124 water")
    print("place 131.5 83 119.5 0\nhave 343 1\nat 135.5 82.5 119.5\ntap p\nhold - .5\nexpect bodies 1 4\n" + HOME)
    for item, count in GOODS.items():
        for k in range(count // 60 + 1): print("have %d %d" % (item, count // (count // 60 + 1)))
    # what does not divide
    goods = {i: n // (n // 60 + 1) * (n // 60 + 1) for i, n in GOODS.items()}
    if r.random() < .5: print("gift stone %d" % (99 * r.randrange(20, 34)))      # a pack that is nearly full
    print("sandsave\nhold - .5")
    check = "\n".join("expect goods %d %d" % x for x in goods.items())
    print(check)
    for n in range(steps):
        print("# step %d" % n)
        print("\n".join(step(r)))
        print(check)
    print(HOME + "\nplace 132.5 59 119.5 0\ncut 135 59 119\nhold - 1\n" + check)


main()
