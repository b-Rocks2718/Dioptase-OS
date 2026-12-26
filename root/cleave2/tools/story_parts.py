"""What the story adds to the regions: lights that are there once somebody has
been set free, lines of the log on walls, things to take along, places where
somebody has something to say. The regions themselves are built without knowing
any of it (realms/*.py); add() is called for each of them before it is written.

Events: 1..29 belong to the rooms, 30 and 31 are bells, 40 is a line of the log found, 41 a thing
taken along, 42..63 are raised here. What is said for them is in story_words.py.
"""
import re

import logbook
from realms.hub_sets import HERE_LIGHTS, HERE_SEAT, LAMPS
from links import ENDS

PARTS = {}
RETURNED = 4                         # bits of kernel_desk: MEMORY_RETURNED of world.h,
ENDED = 5                            # and MEMORY_ENDED
CONFESSED = 4                        # the first of them, of kernel_office: IDLE has said there what the lamp is

# In which region each of the eight things to take along lies; the regions place
# them themselves (Place.keep), as they do with their line of the log (Place.log).
KEPT_IN = {"ticket": "station_hall", "stamp": "s4_between_floors", "seed": "w2_other_peoples_doors",
           "bird": "wheel_porch", "tag": "hotel_lobby", "key": "h5_stairwell", "bulb": "k7_what_he_takes",
           "note": "kernel_desk"}


def part(name):
    """Register a function that adds to a region."""
    def note(f):
        PARTS[name] = f
        return f
    return note


def add(place):
    """Add its part of the story to a region, if there is one."""
    bells(place)
    if place.region in PARTS:
        PARTS[place.region](place)


BELL_STILL, BELL = 30, 31            # events: a bell of the station rung while time stands, and afterwards


def bells(c):
    """Every bell of the station can be rung. It makes a sound of a kind (turn_story in
    game.c), and a real one when somebody is awake to hear it."""
    rings = "prop at=(\\S+),(\\S+),(\\S+) p0=%d " % (c.model("station_bell") + 1)
    hung = [re.match(rings, line) for line in c.lines]
    hung = [tuple(map(float, m.groups())) for m in hung if m]
    if not hung:
        return
    c.known("heard", ENDS["station"])
    c.add("logic at=1,1,1 p0=0 in=!heard id=unheard")
    for x, y, z in hung:
        for signal, event in (("unheard", BELL_STILL), ("heard", BELL)):
            c.add("panel at=%g,%g,%g size=.7,.7,.8 ev=%d in=%s" % (x, y, z - .3, event, signal))


def gates(c, doors):
    """Give gates doors, which open when the region behind is there and all the
    signals named are on: number -> (side, x, y, z, width, signals, style); x, y,
    z is the middle of the door's foot."""
    for i, line in enumerate(c.lines):
        m = re.match(r"gate .* p0=(\d+)", line)
        if m and int(m.group(1)) in doors:
            c.lines[i] = re.sub(r" id=\S+", "", line) + " id=gate" + m.group(1)
    for number, (side, x, y, z, wide, signals, style) in doors.items():
        size = (wide, .3) if side in "ns" else (.3, wide)
        c.add("door at=%g,%g,%g size=%g,%g,3 in=%s p0=%d" % (
            x, y, z, *size, ",".join(["gate%d" % number] + signals), style))


def say(c, x, y, z, sx, sy, sz, event, signals="", more=""):
    """Somebody has something to say when one comes there."""
    c.add("trigger at=%g,%g,%g size=%g,%g,%g ev=%d %s %s" % (
        x, y, z, sx, sy, sz, event, "in=" + signals if signals else "", more))


# ---- IDLE's place

@part("idle_loop")
def loop(c):
    """The same room twice: before there is anything to do in it, and afterwards."""
    c.known("round", "p4_you_first")
    say(c, 9.5, 10.4, 4, 4, 2, 3, 1, "!round")
    say(c, 5.5, 9.5, 4, 2, 3, 3, 2, "!round")
    say(c, 13.5, 4.5, 4, 2, 3, 3, 5, "round")
    say(c, 10.4, 9.5, 4, 2.6, 3, 3, 6, "round")
    say(c, 15.5, 9.5, 6, 3, 4, 3, 7, "round")


@part("p4_you_first")
def you_first(c):
    """A word when the box has gone, and one at the end of the way."""
    c.add("logic at=1,1,1 p0=1 in=plate ev=1 id=went")
    say(c, 20.5, 10.5, 3, 2, 3, 3, 2)


@part("idle_garden")
def garden(c):
    """One line below the rim of the old pit, where only the ivy reads it. Whoever
    knows what the lamp is and sits down here all the same is told something; and
    after the end the row of pots goes on, until that one stands in a window."""
    c.log("-x", 5, 13, 3)
    c.known("confessed", "kernel_office", CONFESSED)
    c.known("ended", "kernel_desk", ENDED)
    c.known("here", "hub_here")
    for i, line in enumerate(c.lines):
        if line.startswith("bench "):
            c.lines[i] = line + " id=seated"
    c.add("logic at=1,1,1 in=seated,confessed,!ended p0=1 ev=6")
    c.add("logic at=1,1,1 in=ended,!here id=seventeen")
    c.prop("cutting_17", 11.32, 16.62, 3, 180, "scale=1 p6=1 in=seventeen")
    say(c, 9.5, 14, 3, 5, 7, 4, 7, "seventeen")


@part("idle_landing")
def landing(c):
    """What it has built ends, and what it knows."""
    c.log("-x", 9, 18, 7)
    say(c, 11.5, 21, 6, 3, 2, 3, 1)
    say(c, 11.5, 29, 6, 3, 2, 3, 2)


@part("station_hall")
def waiting_hall(c):
    """On the benches of the great hall HALT has a word of its own before the others."""
    first_word(c)


@part("station_waiting")
def waiting_room(c):
    """And on the one by the stove."""
    first_word(c)


def first_word(c):
    """Whoever sits down in this region hears its own line first (event 1), after a second."""
    for i, line in enumerate(c.lines):
        if line.startswith("bench "):
            c.lines[i] = line + " ev=1 p0=60"


# ---- somebody wakes up

def wake(c, signal, words, music=0, awake=0):
    """At the end of a realm, when `signal` comes on for the first time: its music
    begins (MUSIC_CLIMAX_*, which says there when what happens in it), its owner
    wakes, and says one thing after the other (events 56 and on). All times are
    ticks after the signal; words has one for each line."""
    def later(ticks, name):
        """A signal that comes on so many ticks after `signal`."""
        c.add("logic at=1,1,1 in=%s p0=3 p1=%d id=%s" % (signal, ticks, name))
        return name
    c.add("logic at=1,1,1 in=%s p0=1 p4=5 ev=54 id=woken" % (later(music, "tune") if music else signal))
    c.add("logic at=1,1,1 in=%s p0=1 p4=6 ev=55" % (later(awake, "awake") if awake else signal))
    for i, at in enumerate(words):
        c.add("logic at=1,1,1 in=%s p0=1 p4=%d ev=%d" % (later(at, "word%d" % i), 7 + i, 56 + i))


@part("s_call")
def call(c):
    """The call has been heard. A chord is held for seven seconds; then time goes on,
    all at once, and HALT with it."""
    wake(c, "arrived", (540, 900, 1620), awake=420)
    # Who goes in to it afterwards, and does not talk into what it is saying.
    c.add("logic at=1,1,1 in=word2 p0=3 p1=400 id=said")
    c.add("logic at=1,1,1 p0=0 in=arrived,!said id=speaking")
    say(c, 14.5, 44, 9, 2.4, 2.6, 3, 20, "freed,!speaking")


@part("h_last")
def last_room(c):
    """Somebody has gone first. It says so, and asks whether it might begin; and in
    the silence after that comes its first own note, 690 ticks into its music."""
    wake(c, "freed", (60, 300, 570), music=210)


@part("w_lock")
def lock_of_the_wheel(c):
    """Somebody has looked down. The music runs faster for eight seconds and stops
    dead; it is quiet for some time before the first word."""
    wake(c, "seen", (630, 870, 1140, 1380), awake=600)


# ---- the hall

# Who stands where on the line, and in which realm they are found.
LINE = {"idle": (18, 0), "yield": (22, 1), "spin": (26, 2), "halt": (30, 3)}
REALM = {"yield": "hotel", "spin": "wheel", "halt": "station"}

# Where the things lie that somebody has brought along, along the shelf.
KEEPS = ("ticket", "key", "bird", "seed", "stamp", "tag", "note", "bulb")

# Events of the hall, beside READ_LOG 53 and the BEAT_ ones of the game.
HALL_WINDOW, HALL_ONE, HALL_TWO, HALL_ALL, HALL_BENCH = 1, 11, 14, 17, 21
HALL_INSIDE, HALL_PAIR, HALL_PAIRS, HALL_REST = 18, 19, 20, 25


@part("hub_hall")
def hall(c):
    """The four places fill, the board lights up, doors open that need two or
    three of the four."""
    for who, realm in REALM.items():
        c.known(who, ENDS[realm])
    c.known("idle", "kernel_desk", ENDED)
    c.known("vacant", "kernel_desk", ENDED)
    for who, (x, number) in LINE.items():
        c.add("soul at=%g,24.5,3.3 to=%g,24.7,3.6 p3=.12 p4=30 p5=%d p6=1 in=%s" % (x, x, number, who))

    gates(c, {
        1: ("n", 24, 42.8, 2, 3, [], 3), 2: ("e", 42.8, 25, 2, 3, [], 1),
        3: ("s", 21, 5.2, 2, 3, [], 0), 4: ("w", 5.2, 32, 2, 3, [], 2),
        5: ("w", 6.5, 26.5, 10, 3, ["yield", "spin"], 4), 6: ("w", 6.5, 30.5, 10, 3, ["spin", "halt"], 4),
        7: ("w", 6.5, 34.5, 10, 3, ["halt", "yield"], 4), 8: ("w", 6.5, 38.5, 10, 3, ["yield", "spin", "halt"], 4),
        9: ("e", 41.5, 33.5, 2, 3, ["yield"], 1), 10: ("w", 6.5, 26.5, 2, 3, ["spin"], 2),
        11: ("n", 14.5, 41.5, 2, 3, ["halt"], 3), 12: ("n", 36.5, 34.8, 17, 3, ["idle"], 4),
        13: ("e", 41.5, 39.5, 2, 3, ["everything"], 0)})

    board(c, 41, 20, 9.65)
    c.prop("brass_plate", 39.7, 14, 2, 180)
    c.add("panel at=39.7,14,2 size=.8,.9,1.4 ev=53")

    # Whoever has brought them all along finds the last door open.
    x, middle, height = LAMPS
    for i, name in enumerate(KEEPS):
        c.known("has_" + name, KEPT_IN[name], 3)
        c.prop("keep_" + name, 40.68, 37.7 - i * .34, 2.95, 180, "p6=1 in=has_" + name)
        c.prop("last_lamp", x, middle + (3.5-i)*.35, height, 180, "in=has_" + name)
    for k in (0, 1):
        c.add("logic at=1,1,1 in=%s id=half%d" % (",".join("has_" + name for name in KEEPS[4*k:4*k+4]), k))
    c.add("logic at=1,1,1 in=half0,half1 id=everything")

    mouse_hole(c)
    say(c, 24, 20, 2, 12, 8, 4, HALL_WINDOW)
    # The first words of each of them here, of any two, and of all.
    for i, who in enumerate(REALM):
        others = [w for w in REALM if w != who]
        say(c, 24, 20, 2, 20, 12, 4, HALL_ONE + i, ",".join([who] + ["!" + w for w in others]))
        say(c, 24, 20, 2, 20, 12, 4, HALL_TWO + i, ",".join(["!" + who] + others))
    say(c, 24, 20, 2, 20, 12, 4, HALL_ALL, "yield,spin,halt,!idle")
    # Up on the gallery: what it makes of the others' talks, and of the last door.
    for name in ("rose", "green", "ice"):
        c.known("met_" + name, "b_" + name)
    c.add("logic at=1,1,1 p0=2 in=met_rose,met_green,met_ice id=met_some")
    say(c, 8.5, 31, 10, 3, 12, 3, HALL_PAIR, "met_some,!idle")
    say(c, 8.5, 31, 10, 3, 12, 3, HALL_PAIRS, "met_rose,met_green,met_ice,!idle")
    say(c, 8.5, 38.5, 10, 3, 5, 3, HALL_INSIDE, "yield,spin,halt,!idle")
    # On the bench.
    for i, line in enumerate(c.lines):
        if line.startswith("bench "):
            c.lines[i] = line + " ev=%d p1=4 p0=1080 p5=1 id=on_bench" % HALL_BENCH
    # And when all four are there they wonder about whoever still sits down.
    c.add("logic at=1,1,1 in=on_bench,idle p0=3 p1=240 id=rests")
    c.add("logic at=1,1,1 in=rests p0=1 ev=%d" % HALL_REST)
    # Up there, afterwards: the song.
    say(c, 37, 34, 17, 5, 1.6, 3, 51, "idle")
    # At the end so the four lights keep their phase while the hall is dark.
    c.prop("west_lamps", 15.5, 26, 9.3, 180, "while=woven")
    c.prop("east_lamps", 32.5, 26, 9.3, 0, "while=woven")
    c.prop("balcony_lights", 36.5, 30.9, 21.98, 0, "while=woven")


def mouse_hole(c):
    """Under the balcony, in the dark: a niche with a hole for somebody half as tall,
    and two white stones beside it that say how. Who has not been to the hotel yet
    may find it out here. What stands on the wall behind it is not meant for them."""
    # The niche has walls of its own: on the great wall the small tiles would cost
    # four times as many texels everywhere.
    c.room(32, 41, 2, 40, 42, 5, floor="hub_stone", walls="hub_stone", ceil="hub_stone")
    c.fill(33, 42, 2, 34, 43, 3, ".")
    c.room(32, 43, 2, 36, 46, 4, floor="hub_stone", walls="hub_stone", ceil="hub_stone")
    c.side(38, 41, 2, 39, 42, 4, "n", "plain")
    c.side(35, 41, 2, 36, 42, 3, "n", "hub_fine")
    c.add("glow 36.5 40.7 4.3 .5 .62 .6")
    c.add("glow 33.5 42.7 2.6 .5 .32 .1")
    c.add("glow 34 45 3.5 1.1 .74 .3")
    c.log("+y", 32, 46, 3, reach=1.5)


def board(c, x, y, z):
    """The log on the wall in the east, too far away to be read: a row lights up
    for each line that has been found. One is being written all the time."""
    c.add("logic at=1,1,1 p0=4 p1=90 p2=60 id=writes")
    for i, (_, text, where) in enumerate(logbook.LINES):
        signal = "read%d" % i
        if where == logbook.NOW:
            signal = "writes"
        elif where == logbook.END:
            signal = "idle"
        elif where == logbook.HERE:
            c.known(signal, "hub_here")
        elif where != logbook.START:
            c.known(signal, where, 2)
        pieces = [(3, 0)] + [(k % 2, 2 + 2 * k) for k in range(len(text) // 16)] + [(2, 2 + 2 * (len(text) // 16))]
        for pic, along in pieces:
            at = "%g %g %g" % (x, y - 1 - along, z - i * .1875)
            c.add("decal +x %d %s scale=2" % (320 + pic, at))
            c.add("decal +x %d %s scale=2%s" % (324 + pic, at, "" if where == logbook.START else " when=" + signal))


@part("hub_here")
def here(c):
    """Everybody has a place. Whoever takes the last one hears four words, and may
    stay as long as they like."""
    for number, (_, _, x, y, _) in enumerate(HERE_LIGHTS):
        c.add(f"soul at={x},{y},3.18 to={x},{y},3.29 p3=.1 p4=40 p5={number}")
    x, y, z = HERE_SEAT
    c.add(f"bench at={x},{y},{z} dir=+y size=.5,.5,.5 p6=1 ev=1 p1=4 p0=280 id=seated")
    c.add("logic at=1,1,1 in=seated p0=1 p4=1 id=solved")


# ---- the desk

WORDS = 5                            # as many cubes with a word on them, see box p3


def lock(c, number, signals):
    """The door before a gate that a kit has made opens only with these signals, too."""
    for i, line in enumerate(c.lines):
        if line.startswith("door ") and line.endswith(" in=ready%d" % number):
            c.lines[i] = line + "," + signals


@part("kernel_desk")
def desk(c):
    """Somebody sits there. The words lie along the wall, one of them goes on the
    plate by the arch; who comes back is the one on the chair."""
    c.known("returned", "kernel_desk", RETURNED)
    # The prologue borrows the chair too. Only the ending lights the hall below.
    c.known("together", "kernel_desk", ENDED)
    chair = "7.09,8.58,5"
    c.prop("sitter", 7.09, 8.58, 5, 82, "in=returned")
    c.add("bench at=%s dir=+y size=.5,.5,.5 p6=1 in=returned" % chair)
    c.add("logic at=1,1,1 p0=0 in=!returned id=before")
    for i in range(WORDS):
        c.add("box at=11.3,%g,5 scale=-1 p2=1 p3=%d in=before" % (5.1 + i * .62, i + 1))
    c.fill(8, 4, 5, 9, 5, 6, "steel")
    c.add("""
plate at=8.5,4.5,6 scale=-1 id=word
join at=10,4.45,5 size=1.2,.5,2.2 p0=1 p1=1 in=word,before ev=50
keep at=6.3,9.6,5.78 p0=%d p1=280 size=.5,.5,.4 in=returned ev=41
""" % (c.model("keep_note") + 1))
    lock(c, 2, "returned")


@part("kernel_office")
def office(c):
    """Here IDLE says it. The Maker's last line stands over the cot."""
    c.log("-x", 4, 13, 4)
    say(c, 7, 8, 2, 6, 2, 3, 1)
    say(c, 7, 11.5, 2, 6, 2, 3, 2)
    say(c, 7, 15, 2, 6, 2, 3, 3, more="id=told")
    c.add("logic at=1,1,1 in=told p0=1 p4=%d" % CONFESSED)
