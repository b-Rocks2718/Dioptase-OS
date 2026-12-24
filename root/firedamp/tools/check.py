#!/usr/bin/env python3
"""check.py [-j JOBS] [-quick] [-write] [NAME ...]

Plays the whole game on this machine and fails if anything in it is broken. The
checks, all of them by default:

  replays   every stratum from its entrance to its burning hearth, with the keys
            only (tools/walk*.txt)
  whole     the same, one after the other in one game, from the title to the end
  goes      the same game in many goes: the program ends behind every lamp, and the
            next one goes on from what has been saved
  sides     what lies beside those ways, and what has to stay shut: every line of
            tools/side*.txt and tools/shut*.txt, each a script of its own
  reach     nothing on any map lies where no way leads
  gates     no way leads past a gate that is shut, or over it
  edges     Wick gets over the edges of shelves, ledges and walls as the keys say
  bots      players that press anything, in every stratum, the deep shaft and the
            crucible, in a build that stops at a bad memory access
  shafts    the autopilot goes down many shafts, floor by floor
  promises  on every floor of many shafts there is what was said of it on the landing
            above, and of two ways none is better in every respect
  stories   all pictures between the strata, the prologue and the morning
  worlds    the numbers that tests/firedamp_guest expects of the machine the game
            is for are those of this one (tools/host/worlds.c). They change with
            the first map and its pictures: -write puts the new ones there
  torn      a machine that stops at any moment while it saves a game loses at most
            what has happened since the last time (tools/host/torn.c)
  wagers    a wager of the shift that is won in the deep shaft is paid at once and
            stays won, and what the others have earned goes along on the next run
  voice     data/voice.dat has a recording of every piece of Marl's advice in the
            maps (the lines "say goal-N ...") and of every line of tools/script.py,
            each made from exactly that text: if not, run tools/sound/voice.py

At most JOBS programs (3) run at a time. -quick tries fewer of everything.
"""
import glob
import os
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

from play import build, game, here

FLOOR = 'walk lift 0 tap use wait 120 landing wait 120 '


def run(program, stratum, script, scratch, seconds=900, save=None):
    """Play a script, with a saved game of its own if none is named. Returns what the program printed, and what is
    wrong or None."""
    out = tempfile.mkdtemp(dir=scratch)
    env = dict(os.environ, FIREDAMP_SAVE=save or os.path.join(out, 'save'))
    try:
        p = subprocess.run([program, game, out, str(stratum), script], capture_output=True, text=True, timeout=seconds, env=env)
    except subprocess.TimeoutExpired:
        return '', f'did not end within {seconds} s'
    text = p.stdout + p.stderr
    if p.returncode:
        lines = text.strip().split('\n')
        bad = [l for l in lines if re.search(r'NO WAY|ERROR|runtime error|play: ', l)] or lines[-1:]
        return text, f'ended with {p.returncode}: {bad[0]}'
    return text, None


def replays(quick):
    """The way through each stratum, from its entrance to its burning hearth."""
    for f in sorted(glob.glob(os.path.join(here, 'walk*.txt'))):
        n = int(re.search(r'\d+', os.path.basename(f)).group())
        yield f'stratum {n} from the entrance to the hearth', False, n, open(f).read(), None


def sides(quick):
    """What has to stay as it is in a stratum, though no walk comes past it."""
    for f in sorted(glob.glob(os.path.join(here, 'shut*.txt')) + glob.glob(os.path.join(here, 'side*.txt'))):
        name = os.path.basename(f)
        for i, line in enumerate(open(f)):
            if line.strip() and line[0] != '#':
                yield f'line {i + 1} of tools/{name}', False, int(re.search(r'\d+', name).group()), line, None


NEW_GAME = 'story 1 wait 150 tap enter wait 150 tap back wait 200 '           # from the title to the first stratum


def walks():
    """The number of each stratum, and the words of the way through it."""
    for f in sorted(glob.glob(os.path.join(here, 'walk*.txt'))):
        yield int(re.search(r'\d+', os.path.basename(f)).group()), re.sub('#.*', '', open(f).read())


def whole(quick):
    """The whole story in one game with one saved game, from the title through the prologue and all seven strata to the
    morning: each walk goes on with what the ones before it have found, and with the heat that the embers of the way pay
    for."""
    script = NEW_GAME
    for n, walk in walks():
        script += f'expect stratum {n} set heat {n - 1} full {walk} wait 400 tap back wait 60 '
        # After the last hearth the morning, its names, the title, and from there back to that hearth.
        script += f'onward {n + 1} ' if n < 7 else 'atleast finished 1 wait 400 tap enter wait 200 expect stratum 0 tap enter wait 200 expect stratum 7 '
    yield 'the whole story in one go', False, 0, script, None


def pieces(walk):
    """A walk, cut behind each lamp that it lights, but never inside of brackets."""
    cut, start, depth = [], 0, 0
    for m in re.finditer(r'\(|\)|walk lamp \d+', walk):
        depth += (m[0] == '(') - (m[0] == ')')
        if m[0].startswith('walk') and not depth:
            cut.append(walk[start:m.end()] + ' wait 200 ')
            start = m.end()
    return cut + [walk[start:]]


def goes(scratch):
    """The whole story once more, but behind each lamp the program ends, as if somebody had switched the machine off. What
    a stratum needs from then on has to be saved, or come back by itself. Returns what is wrong or None."""
    start = NEW_GAME
    for n, walk in walks():
        end = f'onward {n + 1}' if n < 7 else 'atleast finished 1'
        cut = pieces(f'set heat {n - 1} full {walk} wait 400 tap back wait 60 {end}')
        for k, piece in enumerate(cut):
            text, wrong = run(build(False), 0, f'{start} expect stratum {n} {piece}', scratch, save=os.path.join(scratch, 'goes'))
            if wrong:
                return f'stratum {n}, go {k + 1} of {len(cut)}: {wrong}'
            start = 'story 1 wait 60 tap enter wait 300'               # on from the saved game
    return None


# What a stratum cannot be finished without, or is worth looking for.
WANTED = {'lamp', 'gate', 'hearth', 'way', 'altar', 'shrine', 'gift', 'tally', 'heart', 'cache', 'tablet', 'tube', 'lever', 'coil', 'bowl'}


# The salts that Wick has by the end of each stratum, a bit for each hue.
SALTS = {1: 0x03, 2: 0x07, 3: 0x1f, 4: 0x5f, 5: 0x7f, 6: 0xff, 7: 0xff}


def reach(quick):
    """What lies on a map can be got at with what one has there. Tags and warm stones that cannot, before Wick has the
    salts of a stratum further down, say so on the map with their second number (what a lamp tells of them depends on it)."""
    def judge(text):
        for l in text.split('\n'):
            m = re.match(r'reach (\S+) .* at .* (\w+) \d+$', l)
            if not m or m[1] not in WANTED:
                continue
            if m[2] == 'wall':
                return l
            if m[1] in ('tally', 'heart') and (m[2] == 'later') != (l.split()[4] == '1'):
                return l + (': the map does not say so' if m[2] == 'later' else ': the map says that it is for later')
        return None
    for f in sorted(glob.glob(os.path.join(game, 'data', '[1-7].map'))):
        n = int(os.path.basename(f)[0])
        yield f'all things of stratum {n}', False, n, f'set salts {SALTS[n]} reach', judge


def gates(quick):
    """Wick, with all that he can ever have but the lamps, is set down beside each gate and sent to its other side."""
    for f in sorted(glob.glob(os.path.join(game, 'data', '[1-7].map'))):
        n = int(os.path.basename(f)[0])
        lines = open(f).read().split('\n')
        grid = lines[lines.index('grid') + 1:lines.index('things')]
        for l in lines:
            kind, *at = l.split() or ['']
            if kind != 'gate' or at[2:] == ['3']:                       # the third kind is open
                continue
            x, y = float(at[0]), float(at[1])
            row = grid[int(y)]
            for side, way in (('left', 1), ('right', -1)):
                ends = [(x - way * k, x + way * k) for k in (3, 4, 5, 2.5, 2, 1.5)]
                ends = [e for e in ends if max(e) < len(row) and row[int(e[0])] in '.,;' and row[int(e[1])] in '.,;']
                if ends:
                    a, b = ends[0]
                    yield (f'the gate at {x:g}, {y:g} of stratum {n} from the {side}', False, n,
                           f'set salts 255 set forms 63 set gifts 15 set lamps 0 again wait 60 god 1 alone 1 goto {a} {y} wait 40 noway {b} {y}', None)


def edges(quick):
    """What keys lead where on shelves, ledges and walls of all sizes, in a room hewn for it. Cells count from
    the middle of the room; `upon X Y R BACK` says where he has to be, and what he has to hold on to."""
    room = 'god 1 alone 1 goto 40 20 origin block -150 -110 300 220 0 wait 5 '

    def wall(x, y, w, h):
        return f'block {x} {y} {w} {h} 35 '                             # METAL of cell.h

    def case(title, blocks, moves):
        return title, False, 1, room + blocks + 'wait 4 ' + moves, None

    by_wall = 'put -34 60 -400 0 wait 5 upon -36 60 8 right '           # on the right side of a wall that ends at x = -40
    for thick in (6, 16, 32, 60):
        under = f'put 10 {thick + 6} 0 -400 wait 6 upon 10 {thick + 4} 6 down '
        shelf = wall(-40, 0, 80, thick)
        yield case(f'right from under a shelf {thick} thick', shelf, under + 'right 90 upon 36 -5 8 up')
        yield case(f'left from under a shelf {thick} thick', shelf, under + 'left 100 upon -36 -5 8 up')
        yield case(f'right and up from under a shelf {thick} thick', shelf, under + 'right+up 90 upon 36 -5 8 up')
    for out in (6, 12, 20, 32):
        for thick in (6, 12, 24, 40):
            shelf = wall(-60, 0, 20, 100) + wall(-40, 0, out, thick)
            yield case(f'up a wall and over a shelf {out} wide and {thick} thick', shelf, by_wall + f'up 110 upon {out // 2 - 46} -5 20 up')
            yield case(f'pushing up a wall and over a shelf {out} wide and {thick} thick', shelf,
                       by_wall + f'left {(70 + out) * 4 // 9 + 7} upon {out // 2 - 50} -5 {out // 2 + 14} up')
    floor = wall(-40, 0, 200, 40)
    ceiling = 'put -40 26 0 -400 wait 5 upon -40 24 8 down '
    yield case('right off a ledge', wall(-40, 0, 80, 10), 'put 0 -5 0 300 wait 10 right 30 upon 56 4 16 air')
    for thick in (2, 3, 4, 5):
        for x in (-4, -2, 0, 2):
            yield case(f'right off a board {thick} thick from {x}', wall(-40, 0, 80, thick), f'put {x} -5 0 300 wait 10 right 40 upon 70 14 24 air')
    yield case('right and down round a ledge', wall(-40, 0, 80, 60), 'put 20 -5 0 300 wait 10 right+down 20 upon 45 20 24 right')
    yield case('away from a wall', wall(-60, -60, 20, 160), by_wall + 'right 20 upon -16 66 30 air')
    yield case('down off a ceiling', wall(-100, 0, 200, 20), ceiling + 'down 20 upon -40 50 26 air')
    closed = wall(-60, 0, 180, 20) + wall(-60, 20, 20, 80) + wall(100, 20, 20, 80) + wall(-60, 100, 180, 20)
    yield case('up under the ceiling of a closed room', closed, 'put 30 26 0 -400 wait 5 up 60 upon 30 24 4 down')
    yield case('up a wall of a closed room to its ceiling', closed, by_wall + 'up 90 upon -30 26 12 down')
    for out in (60, 100, 150):
        yield case(f'up a wall and over a board {out} wide', wall(-60, 0, 20, 100) + wall(-40, 0, out, 12), by_wall + f'up {50 + out // 2} upon {out - 44} -5 8 up')
    yield case('pushing up a wall to a board 60 wide', wall(-60, 0, 20, 100) + wall(-40, 0, 60, 12), by_wall + 'left 90 upon -30 18 12 down')
    under = 'put 2 22 0 -400 wait 6 right 6 upon 10 20 6 down '
    board = wall(-110, 0, 220, 16)
    yield case('up from under the middle of a long board', board, under + 'up 80 upon 106 -5 8 up')
    yield case('up from under a long board, looking left', board, under + 'left 6 up 80 upon -106 -5 8 up')
    yield case('up to an end behind that is much closer', wall(-20, 0, 170, 16), under + 'up 40 upon -16 -5 8 up')
    yield case('up past what hangs from a long board', board + wall(40, 16, 20, 5) + 'block 70 10 12 6 0 ', under + 'up 90 upon 106 -5 8 up')
    yield case('up past a post under a long board', board + wall(50, 16, 8, 60), under + 'up 90 upon -106 -5 8 up')
    yield case('up from between two posts under a long board', board + wall(50, 16, 8, 60) + wall(-50, 16, 8, 60), under + 'up 140 upon 106 -5 8 up')
    yield case('up a wall into the corner behind a post', wall(-60, 0, 20, 100) + wall(-40, 0, 110, 12) + wall(-20, 12, 8, 40), by_wall + 'up 150 upon 66 -5 8 up')
    yield case('up between two posts that stand on the ground', wall(-150, 0, 300, 16) + wall(50, 16, 8, 60) + wall(-50, 16, 8, 60) + wall(-150, 76, 300, 20),
               under + 'up 60 upon 10 20 4 down')
    yield case('up a post', wall(-40, 0, 16, 100), 'put -18 60 -400 0 wait 5 upon -20 60 8 right up 110 upon -32 -5 12 up')
    yield case('up a post and on up the wall beside it', wall(-60, -60, 20, 160) + wall(-40, 0, 16, 100),
               'put -18 60 -400 0 wait 5 upon -20 60 8 right up 110 upon -50 -65 14 up')
    yield case('on to the right when only the aiming ends', floor, 'put -20 -5 0 300 wait 5 brace+right 30 upon -20 -5 6 up right 30 upon 40 -5 26 up')
    yield case('right over a step', floor + wall(0, -8, 160, 8), 'put -20 -5 0 300 wait 5 right 40 upon 64 -13 26 up')
    yield case('right against a wall and over it', floor + wall(20, -80, 20, 80), 'put -20 -5 0 300 wait 5 right 63 upon 34 -85 26 up')
    yield case('down a wall to the floor', floor + wall(-60, -80, 20, 120), 'put -34 -50 -400 0 wait 5 down 60 upon -28 -6 14 up')
    for thick in (3, 5, 12):
        yield case(f'down, held on a board {thick} thick, off its nearer end', wall(-40, 0, 80, thick), 'put 20 -5 0 300 wait 20 down 50 upon 40 60 44 air')
        yield case(f'the same to the left on one {thick} thick', wall(-40, 0, 80, thick), 'put -20 -5 0 300 wait 20 down 50 upon -40 60 44 air')
    yield case('down, held on a ledge, over its edge and down its side', wall(-40, 0, 80, 90), 'put 20 -5 0 300 wait 20 down 40 upon 45 26 24 right')
    yield case('down, only touched on a board', wall(-40, 0, 80, 5), 'put 20 -5 0 300 wait 20 down 8 wait 20 upon 20 -5 4 up')
    yield case('down, held far from any edge', wall(-140, 0, 280, 40), 'put 0 -5 0 300 wait 20 down 60 upon 0 -5 4 up')
    yield case('down, held beside a gap too narrow to fall through', wall(-140, 0, 150, 40) + wall(14, 0, 130, 40), 'put 0 -5 0 300 wait 20 down 60 upon 0 -5 4 up')
    yield case('down, held between two walls', wall(-140, 0, 280, 40) + wall(-20, -40, 10, 40) + wall(16, -40, 10, 40), 'put 0 -5 0 300 wait 20 down 60 upon 0 -5 6 up')
    yield case('down and fire on a board', wall(-40, 0, 80, 5), 'put 20 -5 0 300 wait 20 down+fire 60 upon 20 -5 16 up')
    yield case('down, held in a hollow near an edge', wall(-100, 0, 200, 90) + 'block 40 0 30 12 0 ', 'put 55 6 0 300 wait 20 down 60 upon 105 40 34 right')
    yield case('down, held in a hollow too deep to climb out of for that', wall(-100, 0, 200, 90) + 'block 40 0 30 34 0 ', 'put 55 28 0 300 wait 20 down 60 upon 55 29 12 up')
    yield case('down, held before a gap below something that hangs', wall(-140, 0, 140, 90) + wall(6, -44, 60, 36), 'put -10 -5 0 300 wait 20 down 50 upon 6 40 40 any')
    hung = wall(-60, -60, 60, 60)
    yield case('down a wall, and pushed against it above its lower end: round that', hung, 'put 6 -40 -400 0 wait 5 down 15 left 30 upon -30 5 20 down')
    yield case('pushed against a wall above its lower end, but not come down it: up', hung, 'put 6 -14 -400 0 wait 5 left 45 upon -20 -65 20 up')
    slanted = wall(-40, -30, 30, 30) + wall(-10, -36, 30, 30) + wall(20, -42, 30, 30) + wall(50, -42, 20, 100) + wall(-40, 60, 110, 20)
    yield case('up, held in a pocket whose roof rises away from the way out', slanted, 'put 30 -8 0 -400 wait 6 up 120 upon -30 -35 16 up')
    earth = 'set gifts 5 ' + wall(-100, 0, 200, 40) + 'block 0 0 16 40 30 '                # DIRT in METAL
    for x in (-8, -4, 3, 13, 20, 24):
        yield case(f'digging down into earth from {x if x < 0 else x - 16} beside it' if not 0 <= x < 16 else f'digging down into earth {x} from its edge', earth,
                   f'put {x} -5 0 300 wait 20 down+dash 40 upon 8 80 40 any')
    soil = 'set gifts 5 block {} 0 {} {} 30 '
    yield case('a dash that would end just before the end of the earth', soil.format(-100, 200, 66), 'put 0 -5 0 300 wait 20 down+dash 40 upon 0 110 45 any')
    yield case('a dash into earth of which more is left than a crust', soil.format(-100, 200, 100), 'put 0 -5 0 300 wait 20 down+dash 40 upon 0 52 12 any')
    yield case('a dash beside the open, with a skin of earth between', soil.format(-100, 110, 120), 'put 0 -5 0 300 wait 20 down+dash 30 right 20 upon 40 70 40 air')
    yield case('a dash beside the open, with a skin of stone between', soil.format(-100, 105, 120) + 'block 5 0 5 120 28 ', 'put 0 -5 0 300 wait 20 down+dash 30 right 20 upon 40 70 40 air')
    yield case('a dash beside the open, with a wall between', soil.format(-100, 105, 120) + 'block 5 0 14 120 28 ', 'put 0 -5 0 300 wait 20 down+dash 30 right 20 upon 0 45 24 any')
    post = floor + 'block 40 -108 14 108 44 '                          # BURNING, from the ground to the roof
    yield case('waiting before a post that burns', post, 'put 20 -5 0 300 wait 5 right 20 upon 32 -5 6 up')
    yield case('through a post that has burnt', post, 'put 20 -5 0 300 wait 5 right 300 upon 500 60 470 any')
    yield case('right over moss that burns', floor + 'block 20 -4 40 4 44 ', 'put 0 -5 0 300 wait 5 right 40 upon 84 -5 30 up')
    standing = 'put 0 -5 0 300 wait 5 upon 0 -5 4 up '
    wax = 'block {} {} {} {} 42 '                                       # TALLOW
    yield case('a leap through a drop of wax', floor + wax.format(-1, -24, 2, 2), standing + 'jump 16 upon 0 -54 16 air')
    yield case('from under a drop of wax that hangs too low', floor + wax.format(0, -3, 1, 1), 'put 0 -1 0 0 wait 10 right 40 upon 60 -5 40 up')
    for gap in (2, 3, 4, 5, 6):
        crack = floor + wall(-20, -gap - 10, 40, 10)
        yield case(f'right out of a crack {gap} high', crack, 'put 0 -1 0 0 wait 10 right 60 upon 80 -5 56 up')
        yield case(f'left out of a crack {gap} high', crack, 'put 0 -1 0 0 wait 10 left 45 upon -56 10 32 any')
        yield case(f'up out of a cleft {gap} wide', floor + wall(-20, -30, 20, 30) + wall(gap, -30, 20, 30), 'put 1 -8 0 0 wait 10 up 90 upon 0 -35 24 any')
    for hole in (1, 2, 4):
        shell = wall(-40, -40, 80, 30) + wall(-40, -10, 40, 10) + wall(hole, -10, 40 - hole, 10) + wall(-40, -10, 80, 10 - hole) + floor
        yield case(f'out of iron that has set around him, {hole} wide', shell, f'put 0 -1 0 0 wait 10 right 100 jump 10 right 100 upon 30 -5 60 any')
    yield case('right along a ceiling with a step up', wall(-100, 0, 100, 20) + wall(0, -10, 100, 20), ceiling + 'right 50 upon 50 16 30 down')
    yield case('right along a ceiling with a step down', wall(-100, 0, 100, 20) + wall(0, 0, 100, 32), ceiling + 'right 50 upon 50 36 30 down')


def bots(quick):
    """Any keys at all, in all places, with checks of memory and of the rules."""
    ticks = 3000 if quick else 12000
    for f in sorted(glob.glob(os.path.join(game, 'data', '[1-7].map'))):
        n = int(os.path.basename(f)[0])
        for seed in range(1, 2 if quick else 4):
            yield f'player {seed} in stratum {n}', True, n, f'bot {seed} {ticks}', None
    for floor in (1, 6, 11, 16, 21, 26, 31):
        yield f'a player in the deep shaft from floor {floor}', True, 1, f'wait 60 deep {floor * 7} {floor} wait 60 bot {floor} {ticks}', None
    for seed in range(1, 2 if quick else 4):
        yield f'player {seed} at the crucible', True, 8, f'wait 60 bot {seed} {ticks}', None


def shafts(quick):
    """Four floors at a time, from several depths."""
    for first in (1, 6, 11, 16, 21, 26, 31):
        for k in range(1 if quick else 4):
            shaft = first * 100 + k
            yield f'shaft {shaft} from floor {first}', False, 1, f'wait 60 set level 1 deep {shaft} {first} wait 150 ' + FLOOR * 4, None


def promises(quick):
    """What is said of the ways down, for somebody who knows all strata, one, two or none."""
    for hearths in (7, 1, 2, 0):
        yield f'the ways down with {hearths} hearths', False, 1, f'wait 60 set level 1 hearths {hearths} promises {10 if quick else 60} 30', None


def stories(quick):
    """Every part of every story comes and goes by itself."""
    for n in range(1, 8):
        yield f'story {n}', True, 1, f'wait 60 tale {n} wait {9500 if n == 7 else 1200}', None


EXPECTED = os.path.join(game, '..', '..', 'tests', 'firedamp_guest.ok')


def worlds(write):
    """What the guest test has to print about the first stratum. Returns what is wrong or None."""
    p = subprocess.run([build(False, 'alike'), game, '1', '1'], capture_output=True, text=True)
    if p.returncode or not p.stdout.startswith('*** world 1: '):
        return (p.stdout + p.stderr).strip()
    lines = open(EXPECTED).read().split('\n')
    if p.stdout.strip() in lines:
        return None
    if not write:
        return f'tests/firedamp_guest.ok does not have the line "{p.stdout.strip()}"'
    lines = [p.stdout.strip() if l.startswith('*** world 1: ') else l for l in lines]
    open(EXPECTED, 'w').write('\n'.join(lines))
    print('  written to tests/firedamp_guest.ok')
    return None


def torn(scratch):
    """What is left of a saved game that was cut short. Returns what is wrong or None."""
    p = subprocess.run([build(False, 'torn'), game, os.path.join(scratch, 'torn')], capture_output=True, text=True)
    return (p.stdout + p.stderr).strip() if p.returncode else None


# From the title into the deep shaft, and out of a run again to the title. To leave is the last entry of the pause list,
# and Down stays there: so the way does not depend on how many there are, as long as they are not more than ten.
DOWN = 'wait 8 tap down '
INTO_SHAFT = 'wait 60 ' + DOWN * 2 + 'tap use wait 40 tap use wait 300 '
OUT = 'tap pause wait 30 ' + DOWN * 9 + 'tap use wait 150 '


def wagers(scratch):
    """The wagers from one start of the program to the next. Returns what is wrong or None."""
    new = 'wait 60 tap enter wait 200 tap back wait 400 hearths 1 %sto lamp 0 wait 700 ' + OUT     # the lamp saves it
    plays = (
        # Tam's is about a flame of 200 points. The run is left, and goes on after another start.
        ('one', 'a new game', new % ''),
        ('one', 'a wager is won', INTO_SHAFT + 'expect wagers 0 set most 200 wait 100 expect wagers 1 ' + OUT + 'expect wagers 1 expect embers 40'),
        ('one', 'it stays won', INTO_SHAFT + 'expect wagers 1 ' + OUT + 'expect wagers 1 expect embers 40'),
        # Whoever has won twelve takes a salt, a special and a gift along: strontium, the bomb, the sail.
        ('two', 'a game with twelve won', new % 'set wagers 4095 set along0 2 set along1 9 set along2 19 '),
        ('two', 'what they earned goes along', INTO_SHAFT + 'expect wagers 4095 expect salts 5 atleast forms 2 atleast gifts 8'),
        # With the fourth there is something to take along, and it is chosen without being asked for: copper. The run
        # that was left on its first floor goes on without it, and it has to be given up on purpose for another one.
        ('three', 'a game with three won', new % 'set wagers 14 set salts 3 '),
        ('three', 'the fourth is won', INTO_SHAFT + 'set most 200 wait 100 expect wagers 15 ' + OUT + 'expect along0 1'),
        ('three', 'the run goes on as it was', INTO_SHAFT + 'expect salts 1 ' + OUT),
        ('three', 'the next begins with copper', 'wait 60 ' + DOWN * 2 + 'tap use wait 40 ' + DOWN + 'tap use wait 40 tap use wait 300 expect salts 3 expect most 100'))
    for save, title, script in plays:
        text, wrong = run(build(False), 0, script, scratch, save=os.path.join(scratch, save))
        if wrong:
            return f'{title}: {wrong}'
    return None


VOICE_MAGIC = 0x3452414D             # "MAR4" (voice.h)
VOICE_MAPS = 8                       # data/0.map .. data/7.map (voice.h)


def text_sum(text):
    """num_sum of num.c, the 32-bit FNV-1a of the bytes of a text: the game asks for advice by this number."""
    h = 0x811C9DC5
    for b in text:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def parted(text):
    """Marl's advice in the two parts that the map screen asks for, one after the other (word_sentence in words.c)."""
    m = re.match(rb'.*?[.?!](?= )', text, re.S)
    return [m.group(0), text[m.end() + 1:]] if m else [text]


def map_says(data):
    """The lines "say NAME TEXT" of a map as land.c reads them (land_read, read_say): only after the line "things",
    words between spaces, a name of at most 15 letters, the text from its first letter to the end of the line or a
    carriage return. Returns (line number, name, text) with the text as bytes."""
    out = []
    things = False
    for number, line in enumerate(data.split(b'\n'), 1):
        words = line.split(b'\r')[0].split(b' ')
        first = next((w for w in words if w), b'')
        if not things:
            things = first == b'things'
            continue
        if first != b'say':
            continue
        rest = line.split(b'\r')[0].lstrip(b' ')[3:].lstrip(b' ')
        name, _, text = rest.partition(b' ')
        out.append((number, name[:15].decode('latin-1'), text.lstrip(b' ')))
    return out


def voice(scratch):
    """Whether every piece of advice and every line of the tubes has its recording. Returns what is wrong or None."""
    import struct
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import script
    path = os.path.join(game, 'data', 'voice.dat')
    data = open(path, 'rb').read()
    head = 16 + 8 * VOICE_MAPS
    magic, count, spoken, sung = struct.unpack_from('<iiii', data)
    if magic != VOICE_MAGIC or len(data) < head + 12 * count:
        return f'data/voice.dat begins with {magic:#x} and not with VOICE_MAGIC {VOICE_MAGIC:#x} of voice.h, or is too short'
    ranges = [struct.unpack_from('<ii', data, 16 + 8 * n) for n in range(VOICE_MAPS)]
    sums = [struct.unpack_from('<iiI', data, head + 12 * r)[2] for r in range(count)]
    wrong = []
    if spoken != len(script.LINES):
        wrong.append(f'data/voice.dat has {spoken} lines of the tubes and tools/script.py {len(script.LINES)}')
    for r, (name, _, text) in enumerate(script.LINES[:spoken]):
        if sums[r] != text_sum(text.encode()):
            wrong.append(f'the line {name} of tools/script.py was recorded from another text')
    for path in sorted(glob.glob(os.path.join(game, 'data', '*.map'))):
        number = int(re.search(r'(\d+)\.map$', path).group(1))
        advice = [(line, name, text) for line, name, text in map_says(open(path, 'rb').read()) if name.startswith('goal-') and text]
        if not advice:
            continue
        if number >= VOICE_MAPS:
            wrong.append(f'data/{number}.map has advice, but voice.h (VOICE_MAPS) has room for that of data/0.map .. data/{VOICE_MAPS - 1}.map only')
            continue
        first, many = ranges[number]
        if first < spoken + sung or many < 0 or first + many > count:
            wrong.append(f'the advice of data/{number}.map lies outside data/voice.dat')
            continue
        theirs = sums[first:first + many]
        for line, name, text in advice:
            for part in parted(text):
                if text_sum(part) not in theirs:
                    wrong.append(f'data/{number}.map line {line}: no recording was made from exactly this text of {name}: "{part.decode("utf-8", "replace")}"')
        for s in set(theirs):
            if theirs.count(s) > 1:
                wrong.append(f'two pieces of advice of data/{number}.map have the same sum {s:#010x}: one of them would be said for the other')
    if wrong:
        more = f' (and {len(wrong) - 3} more)' if len(wrong) > 3 else ''
        return '; '.join(wrong[:3]) + more + ': run python3 tools/sound/voice.py'
    return None


CHECKS = dict(replays=replays, whole=whole, sides=sides, reach=reach, gates=gates, edges=edges, bots=bots, shafts=shafts, promises=promises,
              stories=stories)
ALONE = dict(goes=goes, worlds=worlds, torn=torn, wagers=wagers, voice=voice)          # each a single one


def main():
    jobs, quick, write, names = 3, False, False, []
    sys.stdout.reconfigure(line_buffering=True)            # so that a file it goes to shows how far it is
    args = sys.argv[1:]
    while args:
        a = args.pop(0)
        if a == '-j':
            jobs = int(args.pop(0))
        elif a == '-quick':
            quick = True
        elif a == '-write':
            write = True
        elif a in CHECKS or a in ALONE:
            names.append(a)
        else:
            sys.exit(__doc__)
    if any(name in CHECKS for name in names or CHECKS):
        plain, watched = build(False), build(True)
    failed = 0
    with tempfile.TemporaryDirectory() as scratch, ThreadPoolExecutor(jobs) as pool:
        for name in names or [*CHECKS, *ALONE]:
            began = time.time()
            if name in ALONE:
                wrong = worlds(write) if name == 'worlds' else ALONE[name](scratch)
                print(f'  FAILED {wrong}\n{name}: 0 of 1 passed' if wrong else f'{name}: 1 of 1 passed')
                failed += bool(wrong)
                continue
            tasks = []
            for title, careful, stratum, script, judge in CHECKS[name](quick):
                tasks.append((title, judge, pool.submit(run, watched if careful else plain, stratum, script, scratch)))
            bad = 0
            for title, judge, task in tasks:
                text, wrong = task.result()
                wrong = wrong or (judge(text) if judge else None)
                if wrong:
                    bad += 1
                    print(f'  FAILED {title}: {wrong}')
            print(f'{name}: {len(tasks) - bad} of {len(tasks)} passed, {time.time() - began:.0f} s')
            failed += bad
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
