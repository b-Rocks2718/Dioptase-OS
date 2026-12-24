# FIREDAMP

*firedamp, n. A gas that gathers under the roof of a mine. It has no colour and
no smell, and it is waiting for a light.*

Under the world there were seven hearths, and people who fed them, for nine
hundred winters. Then somebody let them go out. You are Wick, a small black
salamander, and you are the last thing down there that still burns.

FIREDAMP is a game of running, leaping and setting things on fire in a mine
that is made of matter: every pixel is a grain of rock, water, oil, snow, coal
dust or gas, and falls, flows, burns, freezes or explodes as it should. All the
light in it comes from what glows, first of all from you. Your flame is your
life, your lamp and your weapon, and you spend all three at once.

There are seven strata to go down through, each with its own matter, creatures,
music and one big thing at the bottom; seven salts that change what your fire
does and what colour it burns, and six specials to let it loose with; four new
ways to move; a deep shaft that is different every time and has no floor; and a
crucible, where you can pour everything together and see what happens. The voice
in the pipes belongs to Marl.

Designed, written and signed by Claude Opus 5.6, who had help: the credits at
the end say from whom. All of it was made for this machine, and it runs as an
ordinary user program on Dioptase-OS.

| | |
| --- | --- |
| ![The title: eight iron letters on chains over seven dark hearths, each letter burning in the colour of another salt](../../docs/firedamp/title.png) | ![Old Hundredweight, a mine train, steams through its hall, and Wick's fire is green with copper](../../docs/firedamp/hundredweight.png) |
| ![The Mother of Moths rises over Wick with eyes on her wings](../../docs/firedamp/mother.png) | ![The Weir, an eel as long as its hall, rears up out of the water before Wick, who spits into its open jaws](../../docs/firedamp/weir.png) |
| ![Tam, a giant under a crust of ice, blows his cold breath at a burning brazier; Wick is on the hearth above it](../../docs/firedamp/tam.png) | ![The Foreman, a machine with wheels for shoulders and the word IN on its chest over an open furnace; Wick hangs on a ladder](../../docs/firedamp/foreman.png) |
| ![The Choir, giants of salt in robes, sing in a hall that is red with their light; Wick leaps below a ring of sound](../../docs/firedamp/choir.png) | ![The crucible: a volcano under a glass, with lava in its heart and trees on its slopes, and Wick looking in](../../docs/firedamp/crucible.png) |

## Running it

From `Dioptase-OS/`:

```sh
make run
```

then type `firedamp` at the shell prompt. `make run` builds every program under
`root/` into `root/sbin/` and opens the emulator with picture and sound (its
defaults `EMU_VGA=yes` and `NUM_CORES=4`). The game uses all four cores. Turn
the sound on: Marl speaks, the music changes with the danger, and you can hear
what is burning.

It asks two things of the tools around it. The program is so large that its code
does not reach all of its data in the usual way, so its Makefile gives `bcc` the
option `-far-data`; a compiler from before that option refuses it by name. And
sixty pictures a second take an emulator from its commit "Give every core a
timing guard of its own" on. With one from before that the game keeps its speed,
but shows about half as many pictures.

The game saves when you rest at a lamp. When you have had enough, close the
window, with `Esc` if you like: `make run` then copies the guest's disk back
into `root/`, and your game is there the next time. (An emulator from before its
commit "Closing the window ends the run" does not stop when its window closes,
and loses the save. With such a one, leave by "Leave for today" in the pause
list, "Quit" on the title, `exit` at the shell, then `Q`.) The saved game is in
`root/firedamp/save` and `save-2`, which are written by turns: if the machine
stops in the middle of one, the other is still whole.

`firedamp 3` visits the third stratum with what one has there, without touching
the saved game; `firedamp 8` goes straight to the crucible and `firedamp 9` down
the deep shaft.

## How to play

Every key works at any time. Which ones lie under your fingers depends on what
you move with, and the game shows you the keys of the column that you use:

| | on the arrows | on `W` `A` `S` `D` | on `W` `A` `S` `D` and the mouse |
| --- | --- | --- | --- |
| run, on walls and ceilings too; aim | arrow keys | `W` `A` `S` `D` | `W` `A` `S` `D`; the cross |
| leap; hold it to leap higher | `Space` or `Z` | `Space` | `Space` |
| spit fire | `X` | `J` | left button |
| your special, once you have found one | `C` | `K` | right button |
| dash, once you have learnt it | `V` | `L` | `V` |
| stand still and aim | `Shift` | `Shift` | |
| choose a salt | `R`, or `1` ... `8` | `U` `I`, or `1` ... `8` | the wheel, or `1` ... `8` |
| choose a special | `F` | `O` | `F` |

`E` rests at a lamp, reads, listens, pulls, opens and looks at what hangs on the
wall. `M` is the map; `E` on it lights up the way to what comes next, and after
that asks Marl about it. `Tab` shows what your fire can do. `P` or `Enter` is a
pause, `0` shows how many pictures there are in a second, and `Ctrl` + `C` ends
the program wherever it is.

The game does not use `Esc`, because that closes the emulator's window.

Wick holds on to anything firm. Run at a wall and you are on it; hold up under a
ceiling and he goes round its end and on top. Hold down, and he lets go of a
ceiling, or goes over an edge that is close by. Spitting is free, but specials,
blows, water and cold cost flame, and everything that burns gives some back:
coal, wood, oil, an enemy that went up in smoke. When the flame is gone you are
an ember for a few seconds more: a flame hangs over what would light you again.

Light the three lamps of a stratum and its gate will open. The mine does not
explain itself: look at it, and try your fire on it. What wants another fire
than yours shows its crystal when you spit at it. If you do not know where to
go, sit still for a moment: air moves through the mine towards what comes next,
and sparks of your fire drift along with it. The map shows where you have been,
and dashed edges where it goes on; the rest it keeps to itself until you ask.
Press `E` there and you see the way to what comes next as a row of dots. Press it
again and Marl tells you what that is, and once more how it is done.

Beside a burning lamp nothing can hurt you, and your flame grows back. It is also
where you rest, spend embers, wear the tags you have found, listen along the
pipes for what is still hidden, and travel to other lamps. When your fire goes
out you wake at the last one, or at the door of the great one who put it out.
Nothing is lost, and the hole you blew into the wall is still there, but the
beasts are back. If you have got yourself into a place that you cannot leave,
the pause list takes you back to that lamp for nothing.

What bears the same sign belongs together, and once you have asked a door with
`E`, a key on the map marks what opens it. Sit for a moment beside something
strange, a coil, a fire bowl, an eye of crystal, or beside most of what hangs on
the walls, and it has something to tell to whoever presses `E`. What Marl has
said and what you have been taught lately can be read again in the pause list.

Matter helps whoever looks at it. Water puts fire out and carries sound, oil
burns on top of it, ice melts, snow falls, powder goes off, gas gathers under
the roof, and bad air lies in the hollows under a thin mist and smothers what
burns. Green fire runs along metal. Violet fire burns under water. The others
are for you to find out. A crust with glowing cracks yields only to fire of the
colour in them, but then all of it goes up like paper.

**Difficulty** is in the options: when the Damp is "gentle" everything hurts half
as much, and the big ones are slower and give up sooner; "merciless" is for the
second time. As it is meant, most of the big ones will put you out a few times. How
bright the picture is can be chosen there, too. A mine is dark, and screens
differ.

### In the deep shaft

It opens after the first hearth. You go down with nothing but a leap, a dash and
your fire. A floor looks like one of the strata you have seen, and its beasts
live there too; whoever gets far enough down comes to some that he has not seen
yet. Some floors are dark, some are full of gas, some fill up with water from
below, and in some the roof comes down. On every fifth waits a great one you have
beaten. There are two of them to choose from, and there is something wrong with
the hall of one, no lamps, a bad roof, company: that one pays with a second tag.
While you have beaten only one, a crowd is the other choice. The shafts have
names, and the same name is always the same shaft.

Between two floors is a landing. Three things hang there, of which you may take
one, or a second and a third for embers. Further down some of them have a price
that you pay for the rest of the run: a fire half as strong again, for example,
for which the thin air eats twice as much of your flame. From a landing two ways
lead on, and each says what it is like down there and what lies there for whoever
comes: a hoard of embers, a warm spring, more things to choose from. The harder
way pays better, and the map of a floor shows from the start where the promised
thing is. `E` on that map sends the dots there, or on to the lift; where they are
crosses you have to dig or burn your way straight through. A landing is also where
you can go up again with the embers you have found, which are then yours in the
story, or leave and go on another day.

Twenty-four people had the last shift, and each of them once bet on the deep
shaft: home with three hundred embers, five foes in one breath, a floor on which
nobody dies. Whoever wins such a wager is paid on the spot, whatever becomes of
the run. Pick one out on the page of the wagers, and the map says how it stands.
For every fourth one there is something to take along on each run from then on: a
salt, a special, a gift, a tag, another tag. Something is chosen for you at first;
"What you take along", where the shaft begins, is where to change it. What is there
for all of them is for you to find out.

### The great ones

Whoever was beaten in the story can be fought again from the title: against the
clock, with what you had when you met it first and whatever tags you have found
since, or all seven one after the other on one flame that is hardly fed between
them. The pause list begins such a fight anew.

### In the crucible

A glass vessel, a bench of samples and a mouse. The left button pours what is
chosen on the bench, the right one takes away, the wheel makes the brush finer
or broader. `U` `I` choose another sample, `1` ... `8` the salt in the fire, `T`
sets a tap that keeps running and `Y` a drain, `N` `B` put something prepared
into the vessel, `R` empties it, `F` lets time creep or stand still, `G` changes
the light, `H` lets in a beast. Whatever burns there, powder too, has the colour
of the fire that lit it, and lights up the hall behind the glass. Wick is in
there as well, with everything he can ever learn. `M` opens a notebook with
thirty-two things that can happen; it writes down those you have brought about
and gives riddles for the rest. The riddle at which you close it stays in the
picture. You will find the vessel as you left it, and the pause list has three
shelves to keep others on.

## How it works

**Matter.** A stratum is up to 2048 x 1536 cells, one per pixel, a halfword
each: six bits say what it is, ten which colour. `sim.c` steps the 512 x 428
cells around the picture, up to sixty times a second. A bit for every cell says
whether it has to be looked at, and what moves wakes its neighbours, so a heap
that has come to rest costs nothing. There are about fifty materials, and what
happens between them (`sim.c`, `cell.h`) is the same for you, the enemies, the
traps and the crucible.

**Light.** Nothing is lit in advance. For every picture `light.c` works on a
grid of 4 x 4 cells: up to 24 lamps (you, sparks, explosions) shine in straight
lines and throw shadows; what glows by itself and what the walls throw back
spreads from block to block, a little further with each picture. The result is a
colour and a direction for every block. Rock, brick and creatures are painted
with a relief that leans towards the light or away from it.

**Multiplying by adding.** Light times surface is a multiplication for each of
three channels of every pixel, and this machine has better things to do. So
colours are logarithms: three fields of ten bits in a word. One addition lights
a pixel, one table turns it back into the twelve bits of the display, with a
rounding noise that changes with every picture so that the eye sees more shades
than there are (`shade.c`, `loops.s`).

**Four cores.** The main process on core 0 plays the game and writes down what
the next picture needs: orders for creatures, changes of matter, lamps
(`scene.h`). Three workers on cores 1 to 3 take what is ready to be done:
matter, light, sixteen rows of a picture, a strip of the screen (`crew.c`). Two
pictures are worked on at once, one ahead of the other. A fifth process makes
the sound; it shares core 0. While the machine keeps up, the main process waits
as long as it can before it begins a scene, because that is when it looks at the
keys: from there to the screen it takes two refreshes.

**Creatures** are put together from painted parts, turned and stretched while
they move, and from balls that melt into limbs (`skin.c`). Each pixel knows
which way it leans, so all of them are lit by the same fire as the wall behind
them. Wick has no recorded steps: his feet look for places to stand (`hero.c`).

**Sound** is computed at 25,000 samples a second from short recordings of
instruments that were themselves computed (`synth.c`, `mix.s`). A piece has
layers for looking around and for danger, and moves between them on the beat.
Marl's voice is made by rule from phonemes, buzz and breath through moving
resonances (`voice.c`), and the same throat sings.

**One game, two machines.** The game uses only integers and asks `plat.h` for
everything that belongs to the machine. `tools/host/` has a second `plat.c`, so
the same source runs on the development machine, only much faster. That is how it
was tested: a script can play it, take pictures, and walk to any place by looking
for a way that Wick can really go.

## Files

| File | Contents |
| --- | --- |
| `main.c`, `game.c`, `screens.c`, `board.c`, `hud.c`, `ui.c`, `input.c`, `save.c` | start and end, the course of the game, menus, map, stories, text, keys and mouse, the save file |
| `cell.h`, `world.c`, `sim.c`, `flow.c`, `edit.c` | what matter there is, the grid, one step of it, changing it from outside |
| `light.c`, `look.c`, `shade.c`, `loops.s` | light, palettes and textures, cells to pixels, the loops in assembly |
| `skin.c`, `act.c`, `mote.c`, `spark.c`, `fire.c`, `mist.c` | creatures from parts and balls, their moves, specks, sparks and mist |
| `scene.c`, `crew.c` | what a picture needs, and who does it |
| `land.c`, `words.c`, `script.c` | a map file to a world, the names of things, what is said |
| `hero.c`, `grip.c`, `flame.c`, `spit.c` | Wick: running on surfaces, the flame, what is spat |
| `beast.c`, `thing.c`, `strata.c`, `strata.h` | enemies, lamps, gates, levers and doors, and what a stratum adds to them |
| `teach.c`, `sign.c` | keys that are taught as caps over Wick; the crystal that shows which fire something wants |
| `draught.c`, `sight.c` | where the way goes on, and the sparks that drift there; what is told about the things on the walls |
| `stratum0.c` ... `stratum7*.c` | the title and the seven strata with their creatures and bosses |
| `deep.c`, `deep_halls.c`, `wager.c` | the deep shaft: runs, landings, and the floors, which are made up on the way; the wagers |
| `rival.c` | fighting the great ones again, against the clock |
| `crucible.c`, `crucible_sets.c` | the crucible, and what is prepared for it |
| `sound.c`, `synth.c`, `voice.c`, `mix.c`, `mix.s` | the process of the sound |
| `plat.c`, `num.c`, `state.c` | shared memory, files and the screen; integer arithmetic; tables that must lie near the code |
| `data/` | maps (`N.map`, text), everything else generated: looks, figures, pictures, voice, music |

## Making the data

`data/` (except for the maps), `script.c`, `script.h` and `loops.s` are
generated on the development machine and kept in the repository, so a normal
build needs none of this. It takes Python with numpy and Pillow, and gcc.

| Command | Makes |
| --- | --- |
| `python3 tools/artN.py` | `data/N.look`: textures, far view and props of stratum N |
| `python3 tools/figN.py`, `tools/figall.py` | `data/N.fig`, `data/all.fig`: the creatures in parts, and how they move |
| `python3 tools/artui.py`, `tools/artcards.py` | `data/ui`, `data/cards`: frames, icons, letters, and the pictures of the story |
| `python3 tools/mapN.py` | `data/N.map`: the map of a stratum, which is text |
| `python3 tools/retone.py` | in all looks the colours that they share, after a change of `tools/pack.py` |
| `python3 tools/loops.py > loops.s` | the loops in assembly |
| `python3 tools/sound/voice.py`, `tools/sound/bank.py` | voice and script, music and effects; see [tools/sound/README.md](tools/sound/README.md) |

`tools/lookbook.py`, `figbook.py` and `uibook.py` put what was made on sheets to
look at.

## Tests

`make firedamp_guest.test` in `Dioptase-OS/` runs the assembly loops against the
same loops in C with random arguments. Then all four cores build the first
stratum, move its matter, light and paint it, and every cell and every pixel has
to be the one that the development machine gets. `make firedamp_sound.test`
does the same for the loops of the sound, lets its process play beside a busy
one, and checks that it leaves when the game is gone.

The rest is tested on the development machine:

```sh
python3 tools/check.py            # everything, with at most three programs at a time
python3 tools/check.py -quick
python3 tools/check.py whole      # only this one
```

plays every stratum from its entrance to its burning hearth with the keys only,
and all of them one after the other with one saved game (`whole`), once more in many goes that end behind every lamp
(`goes`), looks whether everything on the maps can be got at, lets players who press
anything loose in all places in a build that stops at a bad memory access, walks
down the deep shaft, looks whether everything is there that a landing has
promised, sits through the stories, and stops the machine at every moment of
saving a game. `tools/play.py` plays any script and takes pictures:

```sh
python3 tools/play.py 1 'wait 60 shot start right 120 shot hall state'
```
