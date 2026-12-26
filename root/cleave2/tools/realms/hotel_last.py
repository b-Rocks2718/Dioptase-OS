"""The same lobby again, at half the size, three times over. Whoever lives here is
always at the next door and goes through it when one comes in. One follows by being
as small as the lobby, and each lobby has what it needs for that at half the size of
the last: the largest a coarse and a plain panel, the next a plain and a fine one,
the third a fine one only, and the last none.

  1 The door mat of the first lobby only feels giants. So one becomes large, and the
    door opens, but the door behind it is not made for giants. What fits through the
    open door is a shot: out of the large panel here into the small one there.
  2 The same again, from here into the third lobby: but there one stands before a
    mouse hole, once too large. The second time one becomes small first.
  4 Nothing to cut, nothing to carry. The light steps back when one comes near the
    last door, and comes forward when one goes away. It goes when one sits and waits.

 The carpet and paper keep their
proportions to the clocks and chairs. Only the marble on the east wall keeps
its real dimensions. All four doors share a line of sight to a last amber lamp.
"""
from carve import Place, numbers
from kits import bounds, gate, patch, yarn
from materials import material
from regions import region

AXIS, FLOOR = 12, 2
# South wall, scale of the furniture, width and height of the north recess.
LOBBIES = ((4, 1, 4, 6), (22, 0, 2, 3), (31, -1, 1, 2), (36, -2, 1, 1))


def finishes(scale):
    """Use the existing pictures at 256 texels across each of the four rooms."""
    names = {}
    for cloth in ("wallpaper", "walnut", "ceiling", "carpet"):
        name = f"last_{cloth}_{1-scale}"
        material(name, tex="hotel_"+cloth, dens=-scale)
        names[cloth] = name
    return names


FINISH = {scale: finishes(scale) for _, scale, _, _ in LOBBIES}


def queue(c, y, scale):
    """The queue on the wall above the red chair ends at a tiny door too."""
    unit = 2**scale
    x, z = AXIS-2.68*unit, FLOOR+2.3*unit
    if scale >= 0:
        for i in range(4):
            u = x + ((i % 2) - .5)*unit
            v = z + ((i // 2) - .5)*unit
            c.add(f"decal +y {312+i} {u:g} {y} {v:g} scale={unit}")
    else:
        # The third frame has slipped. Nobody has come to set it straight.
        pic = 317 if scale == -1 else 316
        c.add(f"decal +y {pic} {x:g} {y} {z:g} scale={2*unit:g}")


def light(c, x, y, z, unit, night, welcome):
    """Scale power with area, allowing for the fixed radius of the sampler
    as the shades get very small. The night porter keeps only the sconces
    and a little pearl light overhead. Gold follows the guest through.
    """
    for power, tint, suffix in ((night, (1, .86, .78), ""), (welcome, (1, .72, .34), " 2")):
        if power:
            strength = power * (unit*unit + .06)
            rgb = " ".join(f"{v*strength:g}" for v in tint)
            c.add(f"glow {x:g} {y:g} {z:g} {rgb}{suffix}")


def rail(c, box, scale):
    """Carry the chair rail round the half and quarter lobbies. Skip the
    doorways and every cell that will take a cut.
    """
    x, y, _, end, north, _ = box
    width = 2 * 2**scale
    z = FLOOR + width/2
    # The four bays run west to east on the ends and south to north on
    # the sides. On the east wall the gaps are the marble sample panels.
    if scale == -1:
        east, front, back = (0, 1, 3), (0, 1, 3), (0, 3)
    else:
        east, front, back = (0, 1, 2, 3), (0, 1), (0, 1)
    for i in range(4):
        u = x+(i+.5)*width
        v = y+(i+.5)*width
        c.add(f"decal -x 318 {x} {v} {z} scale={width}")
        if i in east:
            c.add(f"decal +x 318 {end} {v} {z} scale={width}")
        if i in front:
            c.add(f"decal +y 318 {u} {north} {z} scale={width}")
        if i in back:
            c.add(f"decal -y 318 {u} {y} {z} scale={width}")


def lounge(c, south, scale):
    """Repeat the furniture in local coordinates. A guest may sit opposite
    the marble samples in every room, including the last one.
    """
    unit = 2**scale
    half = round(4*unit)
    north = south + 2*half
    box = (AXIS-half, south, FLOOR, AXIS+half, north, FLOOR+half)
    paper = FINISH[scale]
    c.room(*box, walls=paper["wallpaper"], floor=paper["carpet"], ceil=paper["ceiling"])
    if scale >= 0:
        for side in "nesw":
            u, _, end, _ = bounds(box, side)
            patch(c, box, side, u, FLOOR, end, FLOOR+unit, paper["walnut"])
    else:
        rail(c, box, scale)
    queue(c, north, scale)
    for sign in (-1, 1):
        x, y, z = AXIS+sign*(half-.01), north-1.48*unit, FLOOR+2.32*unit
        c.prop("wall_lamp", x, y, z, 180 if sign > 0 else 0, f"scale={scale}")
        light(c, x-sign*.38*unit, y, z+.43*unit, unit, .81, 3)
        light(c, AXIS+sign*1.75*unit, south+2.2*unit, FLOOR+3.65*unit, unit, .53, 3.7)
    light(c, AXIS, north-2.4*unit, FLOOR+3.58*unit, unit, .4, 5.6)
    # One can sit in the armchair, too: an unseen bench is its body. In the last room
    # that counts as much as the seat, and somebody has moved it there, beside the other
    # one: from both one looks at the door (p2), and at whoever goes through it.
    x, y, yaw = (AXIS-2.6*unit, north-1.02*unit, 306) if scale > -2 else (11.3, 36.72, 61)
    c.prop("armchair", x, y, FLOOR, yaw, f"scale={scale}")
    chair = f"at={x:g},{y:g},{FLOOR} size={numbers((.94*unit, .96*unit, 1.1*unit))} scale={scale} p6=1"
    if scale > -2:
        c.add(f"bench {chair} dir=-y p0=600 ev={2-scale}")
    else:
        c.add(f"bench {chair} dir=+y p2=-29 p0=330 p1=3 ev=4 p5=1 id=seated")
    c.prop("grandfather_clock", AXIS+3.35*unit, north-.46*unit, FLOOR, 270,
           f"scale={scale} size={numbers((.72*unit, .55*unit, 2.24*unit))} p7=1")
    if scale > -2:
        seat = numbers((.58*unit, 2.36*unit, .91*unit))
        c.add(f"bench at={AXIS-3.6*unit:g},{south+4*unit:g},{FLOOR} dir=+x "
              f"size={seat} scale={scale} p7=1 p0=600 ev={2-scale}")
    else:
        # Somebody has turned this one round, to face the door, and has sat here often.
        c.add(f"""
bench at=11.52,36.1,{FLOOR} dir=+y p2=-19 size=.59,.145,.2275 scale=-2 p7=1 p0=330 p1=3 ev=4 p5=1 id=seated
""")
    return box


def samples(c, box, scale):
    """The marble on the east wall, set into walnut: a large panel five parts of the
    room from the entrance and a small one three parts, both as large as the room is.
    Nobody makes anything finer than fine, so the third lobby has one, the last none.
    """
    y = box[1]
    timber = FINISH[scale]["walnut"]
    if scale == 1:
        patch(c, box, "e", y+5, FLOOR, y+13, FLOOR+5, timber)
        patch(c, box, "e", y+10, FLOOR, y+12, FLOOR+4, "hotel_coarse")
        patch(c, box, "e", y+6, FLOOR, y+7, FLOOR+2, "hotel_plain")
    elif scale == 0:
        patch(c, box, "e", y+2, FLOOR, y+7, FLOOR+3, timber)
        patch(c, box, "e", y+5, FLOOR, y+6, FLOOR+2, "hotel_plain")
        patch(c, box, "e", y+3, FLOOR, y+4, FLOOR+1, "hotel_fine")
    elif scale == -1:
        patch(c, box, "e", y+2, FLOOR, y+3, FLOOR+1, "hotel_fine")


def arch(c, box, scale, wide, high):
    """A full height reveal with a green transom over the shorter room.
    The odd openings take the cell to the east of the centre line.
    """
    y = box[4]
    x = AXIS - wide//2
    end = y + (2 if scale == 1 else 1)
    finish = FINISH[scale]
    # The doors all open when the last one goes through. Let a stripe of
    # light spill across each carpet, even under the lifted mouse hole.
    unit = 2**scale
    light(c, x+wide/2, y+.1, FLOOR+.46*unit, unit, 0, 2.9)
    if scale >= 0:
        patch(c, box, "n", x-1, FLOOR, x+wide+1, FLOOR+high+1, finish["walnut"])
    c.room(x, y, FLOOR, x+wide, end, FLOOR+high, floor=finish["carpet"],
           walls=finish["walnut"], ceil="hotel_brass", n="hotel_green")
    if scale >= -1:
        top = FLOOR+high
        transom = max(1, 2**scale)
        c.add(f"decal +y 117 {x+wide/2:g} {end} {top-transom/2:g} scale={transom}")
    else:
        # The sliding leaves use actual metre dimensions. A gate instead
        # scales its nominal two-by-three opening together with its traveller.
        c.paint(x, end, FLOOR, x+1, end+1, FLOOR+1, "-y", "idle_dark")
        c.add(f"""
decal +y 319 {x+.5} {end} {FLOOR+.5}
door at={x+.5},{end-.1},{FLOOR} size=.5,.08,.75 scale=-2 p0=1 in=leaf id=wide
gate at={x+.5},{end},{FLOOR+.375} dir=+y p0=2 p1=@nowhere p2=0 p3=1 size=2,3,0 scale=-2
glow {x+.5} {end-.32} {FLOOR+.81} .55 .24 .035
""")


def machines(c):
    """The doors between the lobbies, and the light that is always at the next one.

    Until it has gone through, every door stands open and one sees through all four
    rooms. From then on a door opens to whoever stands on the mat before it, and to
    everybody on its far side, so that nobody is ever shut in.

    In the last room the light waits at the door. When one comes there it goes and sits
    down on the seat, and when one goes away it comes back: so it shows the seat to
    whoever chases it. As soon as somebody sits, the door twitches now and then."""
    c.add(f"""
plate at=12,18.5,{FLOOR} scale=1 id=mat1
plate at=12,29.35,{FLOOR} scale=-1 id=mat2
trigger at=12,21.6,{FLOOR} size=4,2,6 id=back1
trigger at=12,31.05,{FLOOR} size=2,1.3,3 id=back2
logic at=1,1,1 in=!shut1 id=ajar1
logic at=1,1,1 in=!shut2 id=ajar2
logic at=1,1,1 p0=2 in=mat1,back1,ajar1,freed id=open1
logic at=1,1,1 p0=2 in=mat2,back2,ajar2,freed id=open2
door at=12,20.4,{FLOOR} size=4,.3,6 scale=1 p0=1 in=open1
door at=12,30.25,{FLOOR} size=2,.2,3 p0=1 in=open2
door at=12.5,35.3,2.6 size=1,.12,1.4 p0=1 in=freed

trigger at=12,7.4,{FLOOR} size=15.6,4.4,6 p0=1 id=in1
trigger at=12,26,{FLOOR} size=7.8,7.8,3 p0=1 id=was2 ev=10
trigger at=12,33.2,{FLOOR} size=3.8,3.4,1.8 p0=1 id=was3 ev=11
trigger at=12,37,{FLOOR} size=1.9,1.9,.9 p0=1 id=in4 ev=12
logic at=1,1,1 p0=2 in=was3,in4 id=in3
logic at=1,1,1 p0=2 in=was2,in3 id=in2

logic at=1,1,1 in=!in2,!freed id=in_lobby1
logic at=1,1,1 in=in2,!in3 id=in_lobby2
logic at=1,1,1 in=in3,!in4 id=in_lobby3
logic at=1,1,1 in=in4,!checkout id=in_lobby4
soul at=12.7,19,4.6 to=12.5,29.2,3.6 p3=6.0 p5=1 scale=1 while=in_lobby1 in=in1 id=there2
soul at=12.5,29.2,3.6 to=12.5,34.7,2.55 p3=3.2 p5=1 while=in_lobby2 in=in2 id=there3
soul at=12.5,34.7,2.55 to=12.5,38.4,2.27 p3=1.6 p5=1 scale=-1 while=in_lobby3 in=in3
logic at=1,1,1 p0=1 in=there2 id=shut1
logic at=1,1,1 p0=1 in=there3 id=shut2

trigger at=12,37.95,{FLOOR} size=2,1.9,.9 id=near ev=7
logic at=1,1,1 in=!near id=far
logic at=1,1,1 p0=2 in=far,seated,insists id=comes
soul at=11.72,36.14,2.24 to=12.5,38.4,2.27 p3=.9 p5=1 scale=-2 while=in_lobby4 in=comes id=there4
logic at=1,1,1 p0=3 p1=990 in=seated id=rested
logic at=1,1,1 p0=1 in=rested id=insists
logic at=1,1,1 p0=1 in=insists,there4 id=goes
logic at=1,1,1 p0=2 in=goes,freed id=checkout
logic at=1,1,1 p0=4 p1=150 p2=8 in=seated id=twitch
logic at=1,1,1 p0=2 in=checkout,twitch id=leaf
soul at=12.5,38.4,2.27 to=12.5,39.4,2.3 p3=.4 p5=1 scale=-2 while=checkout in=wide id=first
logic at=1,1,1 p0=1 p4=1 in=first id=freed
done at=12.5,38.6,{FLOOR} size=.9,.6,.9 p0=1 p1=1 in=freed id=over
""")


@region("h_last", "THE LAST ROOM")
def last():
    """The long perspective, the doors in it, and a seat before the smallest."""
    c = Place("THE LAST ROOM", 24, 41, 12, exposure=1.26, detail=-1, ambient=(.019, .022, .035))
    c.lit_by("freed")
    # Two 256-texel carpets with their borders cannot share one 512-texel
    # atlas row. Split along panel edges so the smaller pieces can pack.
    for y in (28, 34, 37):
        c.add(f"split y {y}")
    for south, scale, wide, high in LOBBIES:
        box = lounge(c, south, scale)
        samples(c, box, scale)
        arch(c, box, scale, wide, high)
    machines(c)
    gate(c, 11, 4, FLOOR, "s", 1, "nowhere", 0, "hotel_walnut", "hotel_curtain",
         wide=3, door=(1, "hotel_lamp"))
    c.add("start at=12.5,4.25,2 p0=90 p1=4")
    # Only beyond the last puzzle, tucked at the little visitor's feet.
    yarn(c, "yield", [(12.5, 36.5, 2), (12.5, 37.5, 2), (11.5, 37.5, 2)], end=True)
    return c, """
cam coil 12.62 36.35 2.82 127 -27
wait 60
shot arrival
film goes 150 18
go 12.2 11
wait 20
shot shut
go 13.6 12
aim 20 10.5 3
fire 0
aim 20 15 4
fire 1
expect linked
go 17 10.5
slide 21 10.5
until ground
expect size 1
turn 160 -5
shot large
go 11.4 18.3
turn 65 -10
wait 30
expect sig open1
shot mat
aim 16 27.5 3
fire 0
expect linked
go 16 15.2
turn 0 0
wait 20
shot between
slide 21 15
until ground
expect size 0
expect near 15 27.5 2 1
turn 180 0
shot second
# the same again: once too large for the hole
go 11.9 29.2
turn 60 -10
wait 30
expect sig open2
shot mat2
aim 14 33.5 2.5
fire 1
expect linked
go 14 27.5
slide 17 27.5
until ground
expect size -1
turn 180 0
shot third
go 12.5 34.6
turn 90 -20
shot hole
# back, and a half before the second time
go 13.5 33.5
slide 15 33.5
until ground
expect size 0
go 14.4 27
aim 16 25.5 2.5
fire 1
go 14.6 27.5
slide 17 27.5
until ground
expect size -1
go 12.02 29.3
turn 60 -10
wait 30
expect sig open2
aim 14 33.5 2.5
fire 1
expect linked
go 14.6 27.5
slide 17 27.5
until ground
expect size -2
go 12.5 34.6
turn 90 0
shot door4
go 12.5 36.4
turn 90 0
wait 40
shot four
film steps 200 25
go 12.5 38
wait 60
go 12.5 36.6
wait 60
go 11.7 36.5
aim 11.52 36.1 2.13
use
wait 60
shot seat
cam night 12.5 5.5 3.7 92 4
cam second_night 12.3 22.5 3.19 92 4
cam third_night 12.44 31.3 2.68 95 4
film leaves 1200 60
wait 1200
expect sig freed
expect done
shot dawn
cam uncoil 12.62 36.35 2.82 127 -27
cam day 12.5 5.5 3.7 92 4
cam second_day 12.3 22.5 3.19 92 4
cam third_day 12.44 31.3 2.68 95 4
go 12.5 38.7
"""
