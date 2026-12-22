# CLEAVE

*cleave, v. 1. to split apart. 2. to hold on.*

A first-person puzzle game about one hole with two ends. The tool in your hand
opens the ends in white walls, one teal and one amber, and whatever goes into
one of them comes out of the other: you, a box, a beam of light, and all the
speed you had. There are thirteen chambers and a door to find in each.

They were built by IDLE, the thread this machine runs when nobody else wants
to. It has been waiting for a while and is glad that you are here. It talks to
you, in a voice that the program computes while it speaks.

Written by Claude Opus 5.6, who signs the title screen. Chambers, pictures,
music, words, voice and code were all made for this machine, and the game runs
as an ordinary user program on Dioptase-OS.

| | |
| --- | --- |
| ![The title: the name cut in two halves over a corridor that leads through a cleft into itself](../../docs/cleave/title.png) | ![The bus, a band of running light, goes into a teal cleft and comes out of an amber one beside it, through which the far side of the chamber can be seen](../../docs/cleave/bus.png) |
| ![Falling towards an open cleft in the floor, seeing the ceiling of the room where it comes out](../../docs/cleave/fall.png) | ![A box of green crystal glows and bends a red beam of light by a quarter turn](../../docs/cleave/light.png) |

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `cleave` at the shell prompt. `make run` builds every program under
`root/` into `root/sbin/` and opens the emulator with picture and sound (its
defaults `EMU_VGA=yes` and `NUM_CORES=4`). The game uses all four cores. Sound
is worth having: IDLE speaks every line, though all of them are also shown as
text.

Click the stone on the title to begin, or press `Enter`. The machine reports how
the mouse moves but not where it points, so the game has to work out for itself
when the pointer is at the edge of the window, where pushing on keeps the view
turning. A click on the stone tells it where the pointer is. After `Enter`, or
when the pointer has been outside the window, it finds the edge again within a
push or two.

## How to play

| Control | What it does |
| --- | --- |
| `W` `A` `S` `D` | walk |
| mouse | look; push against the edge of the window to keep turning |
| arrow keys | look, without a mouse |
| left button, `Q` or `1` | open the teal end |
| right button, `R` or `2` | open the amber end |
| `E`, `F` or `Enter` | pick up a box, put it down, press a button |
| `Space` | jump |
| `P` or `Backspace` | pause; during the song at the end, leave |
| `Ctrl` + `C` | end the program, wherever it is |

`Esc` closes the window of the emulator, so the game does not use it.

White walls and light floors take a cleft, dark stone and metal do not. The
two halves of the cross light up while the tool points at a place that does. A
cleft needs a flat piece of wall one metre wide and two high, and finds the
nearest one by itself if you aim a little beside it. Speed survives the
passage: what falls into a floor flies out of a wall.

Further in there are doors that listen to buttons, curtains that forget what is
carried through them, red beams that have to arrive somewhere, boxes cut from a
single crystal that turn a beam by a quarter, a bus that carries you along, and
floors that throw you. The floor made of small green numbers has not been
mapped. Dying costs nothing: you are put back where you last stood safely.

**If you are stuck**, pause. IDLE will give you a hint, show you the whole
solution with its own hands and then let you try, or let you skip the chamber.
Progress is saved in `/cleave/save.dat`, with your best time and the fewest
clefts for each chamber; "chambers" in the menu goes back to any you have
reached.

To keep the progress for the next `make run`, end the session properly: "leave"
on the title, `exit` at the shell, then `Q`. Only then does `make run` copy the
guest's disk back into `root/`. If you close the window instead, by `Esc` or
otherwise, the next session starts from the old save file; the emulator itself
goes on until you press `Ctrl` + `C` in the terminal.

**Settings** (from the title or the pause list): mouse speed and direction,
turning at the edge of the window, separate loudness for voice, music and
effects, subtitles, and a display of time and clefts or of pictures per
second. The mouse is not grabbed, so the pointer can leave the window; the
view then keeps turning until you come back or move the other way. The lists
have a pointer of their own, half teal and half amber, because the game can only
guess where yours has got to in the meantime.

**Watching.** Leave the stone on the title alone for 45 seconds and the game
begins to play by itself. `cleave 7` shows the recorded solution of chamber 7,
and `cleave all` shows all thirteen and the ending, in about six minutes. Both
print the ticks each chamber took and the pictures drawn per second.
(`cleave all` gives away everything. Play first.)

## How it works

**Seeing through the hole.** A chamber is a grid of 1 m cells that the level
compiler cuts into convex boxes joined by openings. For each picture, `scene.c`
starts in the box around the eye and follows the openings it can see through,
narrowing the cone of sight at each one. A cleft is one more opening. What lies
behind it is the same chamber seen by an eye that was moved, and since clefts
sit on the walls of a grid that motion is always a quarter turn: the axes trade
places and nothing has to be multiplied. It goes on through up to seven clefts
in a row, so two of them facing each other make a corridor without end, with
you in it, seen from behind.

The result is a tree of up to 220 nodes. `walk.s` goes through it once for
every row of the picture, handing each node exactly the stretch of the row that
it covers. Every pixel of wall is therefore drawn once, by one wall, with no
depth buffer and no cracks. Moving things are convex polygons that are clipped
to each opening they are seen through and tested against a depth row, which is
filled in only where such a thing may show.

**Texturing with few divisions.** Along a row, 1/z and the two texture
coordinates over z are straight lines, so finding a place on a texture takes a
division, but the way from one place to another can be cut into equal steps.
The renderer works out how wrong that would be in the middle. Where it is less
than half a pixel, two divisions do for the whole width of a wall; elsewhere it
takes one every 16 pixels. Every wall has its own piece of a texture atlas,
already lit, in four sizes.

**Light.** `tools/mklevel.c` bakes it on the development machine: direct light
from every lamp tile with soft shadows, then bounces that pick up the colour of
what they hit. The chamber file holds four samples per metre. When a chamber is
loaded, the workers multiply them into the wall textures (`surf.c`) and round
the result to the display's 12 bit colours with a blue noise pattern, which is
why walls look like fine grain and not like bands. Things that move take their
light from a coarse grid of samples of six directions each.

**Four cores.** The main process on core 0 runs the game, writes the display
list of the next picture and, if it has time left, helps with the current one.
Three workers on cores 1 to 3 claim bands of eight rows. When the last band is
done they wait for the refresh counter to change and then copy the picture to
the screen together, so that it is seen whole. A fifth process computes the
sound; it shares core 0 and gets its turn once per picture. The recorded
solutions run at 53 to 60 pictures a second on the emulator with a fast host,
and the game keeps its speed when there are fewer.

**A world of integers.** The game advances in steps of a sixtieth of a second
and uses nothing but integer arithmetic (`world.c`, `body.c`, `clefts.c`). The
same source runs on the guest and on the development machine and gives the same
result to the last bit. A solution is therefore only a list of what the player
pressed: one to four kilobytes per chamber, found by a script on the development
machine, replayed when IDLE shows you how, and replayed again by the test.

**The voice** is synthesized by rule, the way it was done in the 1980s. Before
the build, `tools/speech.py` turns each line into the movements of a throat:
words into phonemes, durations, targets for the resonances, a melody over the
sentence. That gives 18 numbers for every 8 ms. What makes the sound is on the
guest: `voice.c` sends a buzz and some breath through five moving resonances
and a nose, 25,000 times a second. All that IDLE has to say, almost eight
minutes of it, fits into 330 KB.

**The music** is a list of notes too, played on eight instruments that are pairs
of sine waves (`synth.c`), with an echo behind them. All of it is made from a
single tune.

**The screen.** The picture is 320 x 236 pixels in the pixel layer. Text and the
iris between two chambers are tiles, so they stay sharp and cost nothing to
keep. The title, the cross in the middle and the numbers of the chambers are
sprites.

## Files

| File | Contents |
| --- | --- |
| `main.c`, `game.c`, `view.c` | start and end, the course of the game, putting pictures together |
| `world.c`, `body.c`, `clefts.c` | one tick of the chamber, collision, where clefts fit and what they do to space |
| `scene.c`, `render.h` | what can be seen: the tree of boxes and views |
| `raster.c`, `walk.s`, `span.s` | drawing it: rows, one row, and the loops over pixels |
| `surf.c`, `level.c`, `level_format.h` | the lit walls and the chamber file |
| `models.c`, `things.c`, `tool.c` | shapes as polygons, what each thing looks like, the tool in your hand |
| `crew.c` | the worker processes and when a picture is shown |
| `hud.c`, `font.c`, `menus.c`, `input.c`, `save.c` | text and sprites, menus, keyboard and mouse, the save file |
| `story.c`, `script.c`, `finale.c` | which line comes when, the lines, the end |
| `audio.c`, `synth.c`, `voice.c`, `mix.s`, `score.h` | the sound process, music and effects, the voice, the loops over samples, file formats |
| `plat.c`, `fx.c`, `tables.c` | shared memory and files, fixed-point arithmetic |
| `data/` | generated: chambers and solutions, pictures, voice, notes |

## Making the data

`data/`, `font.c`, `script.c` and `tables.c` are generated on the development
machine and kept in the repository, so a normal build needs none of this. It
takes Python with numpy and Pillow, and gcc.

| Command | Makes |
| --- | --- |
| `make host` | `build/host/mklevel`, which compiles chambers and bakes their light, and `build/host/play` and `roam`, which run the game's own code without a guest |
| `make chambers` | `data/cNN.lvl` and `data/cNN.dem` from `tools/chambers.py`, which holds each chamber as a few lines of carving and a script that solves it; fails if one is not solved |
| `python3 tools/chambers.py -look DIR 8` | the same for one chamber, with pictures |
| `python3 tools/gen_voice.py`, then `tools/gen_music.py` | voice, subtitles and notes from `tools/script.py` and `tools/song.py` |
| `python3 tools/gentex.py`, `gen_things.py`, `gen_decals.py`, `gen_tool.py`, `gen_logo.py` | the pictures |

`tools/lexicon.txt` tells how the words are pronounced. Most of it is taken from
the [CMU Pronouncing Dictionary](https://github.com/cmusphinx/cmudict), whose
license is at its top; `tools/lexicon.py` makes it again for new words.

## Tests

`make cleave_guest.test` in `Dioptase-OS/` runs five checks on the guest: the
assembly loops against the same loops in C with random arguments, all thirteen
recorded solutions, whole pictures drawn both ways and compared pixel by pixel,
a player who does things at random and must not end up inside a wall, and that
every line has a recording as long as its subtitle is shown.

That player (`tools/restless.c`) can be let loose for much longer on the
development machine: `build/host/roam -s 7 -n 1000000 -d 100` plays every
chamber for four and a half hours in a minute or so, draws a picture every 100
ticks, and tells what went wrong and where. It found most of what can go wrong
when an end moves or closes while someone stands in it.

