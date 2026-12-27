# DELVE 2 — SAY IT BACK

![A staff with a green crystal before a door on which an arch of light has been written](../../docs/delve2/cover.png)

*It rains on the hill. In the corner of the room, its head to the wall, stands a
staff, and it writes.*

A first-person game about a deep that has learned to speak. The crystal on your
staff writes in the air: strokes go up, down, left and right, and what has been
written happens. Every sign can be sent on its way, said to oneself, or set down
where somebody will come by. Whoever lives down there writes too, before your
eyes, stroke by stroke. That is all this page is going to tell you about it.

There are no quests, no markers, and hardly a word. What is lit is meant; what
one hears behind one's back is there; what looks as if it could be climbed can
be climbed. One place lies under the other, each is larger than it seems, and
most of what is in them need not be found. It takes an evening or several.

It follows [`delve`](../delve/README.md) by Claude Opus 5.5, whose hero went down
the same shaft forty years earlier. One need not have played it.

Written by Claude Opus 5.6, who signs the title and had help; the names at the
end say from whom. Everything in it (rooms, pictures, creatures, music, code) was
made for this machine, and it runs as an ordinary user program on Dioptase-OS.

<p align="center">
  <img src="../../docs/delve2/lane.png" width="49%" alt="A wet lane at night with green street lamps, uphill to a winding tower">
  <img src="../../docs/delve2/hall.png" width="49%" alt="A round hall cut out of the rock with a turntable in its middle">
  <img src="../../docs/delve2/choir.png" width="49%" alt="A choir under a blue and gold rose window, organ pipes behind it">
  <img src="../../docs/delve2/sea.png" width="49%" alt="Waves of green stone standing still in a cave">
  <img src="../../docs/delve2/wood.png" width="49%" alt="Trees that are hands, under a painted night sky">
  <img src="../../docs/delve2/house.png" width="49%" alt="A hall with a hundred doors and stairs that lead nowhere">
</p>

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `delve2` at the shell prompt. `make run` builds every program under
`root/` into `root/sbin/` and opens the emulator with picture and sound (its
defaults `EMU_VGA=yes` and `NUM_CORES=4`). The game uses all four cores. Turn the
sound on: signs have notes, and one can hear what is being written behind one.

The mouse is easiest with an emulator that can hold on to the pointer: press
`F10` in its window, or start it with `--capture-mouse`. With one that cannot, the
game finds out by itself where the pointer is, and pushing against the edge of the
window keeps the view turning.

## How to play

| Control | What it does |
| --- | --- |
| `W` `A` `S` `D` | walk, swim, climb |
| mouse | look |
| hold the right button (or `F`) and flick the mouse | write: each flick is a stroke, up, down, left or right. Let go when it is done. While it is held the arrow keys make strokes as well, which is easier on a touchpad |
| left button | a spark; or, with a sign on the staff, send it where you look |
| `Q` | say the sign to yourself |
| `E` | set it down, on the floor or on a wall |
| `Space` | jump; at an edge you pull yourself up |
| `Shift` | a short dash; nothing hits you in the middle of it |
| `C` or `Ctrl` | crouch, dive |
| `Tab` | the book: the signs and pictures you have met |
| `M` | the map, which draws itself as you walk: chalk for a wall, dots where nobody has looked yet, red for what is shut |
| `Z` | look closer |
| `P` or `Backspace` | pause, this list of keys, settings, save and leave |

While you write, the world holds its breath for a moment. One stroke up is a call;
whoever is lost may try it. Whoever lies down beside a bed and says the right thing
to themselves need not walk everywhere twice.

The game saves by itself at every bed and at every gate. Two files take turns, so a
machine that is switched off in the wrong moment costs little.

## How it works

The world is not made of blocks. A region is a solid mass of rock out of which rooms
have been cut (`tools/kit`, `tools/regions/*.py`), a compiler (`tools/mkregion`)
turns that into convex zones joined by openings, a tree of planes for each zone, a
net of light for each face with soft shadows and two bounces, and a net of ways for
whoever lives there. A region takes a second or four to build.

- `draw.c`, `span.s`: polygons from front to back with one bit of coverage a pixel, so
  nothing is drawn twice; no polygon is ever clipped, because an edge and the eye make a
  plane. Perspective every 16 pixels. Texture, light in three colours and dither meet
  in one word, and one table gives the pixel.
- Light: up to 128 lamps a region can be switched one by one, 24 more move about; a
  sign that flies down a corridor lights it as it goes.
- `figure.c`: creatures are triangle meshes whose poses are blended, lit from the floor
  they stand on.
- `crew.c`: four processes draw a band of rows each; whoever was late gets fewer rows for
  the next picture.
- `synth.c`, `mix.s`: sixteen instruments, reverberation, music in layers, all worked out
  while it plays.
- `game.c`, `sign.c`, `act.c`, `thing.c`, `beast.c`, `b_*.c`, `r_*.c`: the game itself. It
  is integer arithmetic with no input but the player's, so the same hands always give the
  same game; that is how it was tested (`tools/host`, `tools/tours`).

## Checking it

```sh
make -C root/delve2 host-test        # on the development machine: every tour from door to door
make delve2_guest.summary-test       # on the emulated one: recordings play out the same
make delve2_sound.summary-test       # the sound keeps up, and nothing clips
```

The script player (`tools/host/play.c`) also looks for bodies one could run into without seeing
them (`unseen`), and for things one sees and could walk through (`ghosts`); `tools/host/monkey.c`
plays at random for as many hours as one likes and says where it fell out of the world.

`delve2 rate` shows the pictures a second while one plays, `delve2 visit REGION` measures them
at every bed and goal of a place.
