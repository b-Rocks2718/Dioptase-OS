# Build, look around and play

Run these commands from `root/geode2`. The world builder uses Python 3 with
NumPy and Pillow. The host tools use GCC with `-m32` and the 32-bit runtime
at `/usr/lib32/libc.so.6` and `/usr/lib32/ld-linux.so.2`.

## Build a world

Start with [the sampler](worlds/sampler.py). Its `build()` returns a canvas.
The [world kit](worldkit/README.md) explains coordinates, carving, planting,
wiring, marks, sections and route checks. A larger world can be a package
like [Underwood](worlds/underwood/__init__.py).

```sh
python3 tools/build_world.py sampler --maps build/host/survey --check
make host
mkdir -p build/host/demo
```

The builder writes `data/sampler.geo` and updates `worlds.h`. The maps and
checks use that same canvas. Look for a clear route from the start in the
maps, then look along it at eye level.

## See a room, then walk into it

[The viewer](host/view.c) takes an eye position in blocks, then yaw and
pitch in degrees. East is 0, south is 90 and positive pitch looks up.
Here the player stands at height 35, with the eye 1.62 blocks higher.

```sh
build/host/view -world sampler -posts -zoom 1 data/sampler.geo \
  build/host/demo/bridge.png 85.5 36.62 120.5 0 0
printf 'hold w .5\ntell\nshot path\n' | build/host/play -world sampler \
  -save build/host/demo -pics build/host/demo -
```

Open `bridge.png` and `path.png` in `build/host/demo`. The second includes the
player's hands and the effects of movement. With `-` the [player](host/play.c)
reads commands from standard input. Its opening comment lists the controls.
To play a complete tour, replace the pipe and trailing `-` with a script.

```sh
build/host/play -world underwood -save build/host/demo -pics build/host/demo \
  tools/tours/underwood.txt
```

Keep test saves separate from any you want to keep. Starting a world or
playing a recording starts a fresh save.

## Check both machines

`make names` checks for duplicate definitions. `make tests` builds both tools,
runs the Python suite and plays every [tour](tours), keeping its saves and
pictures under `build/host/tours/NAME`. Run the two OS tests once with

```sh
(cd ../.. && make TEST_RUNS=1 geode2_guest.test geode2_sound.test)
```

The guest compares gameplay checkpoints from six short recordings and
checks assembly against C in fourteen views. The sound test checks the mixer
and device. Inspect `tests/geode2_guest.raw` in the OS directory for timings
and the first differing checkpoint. Use the same revision of code and data
for both machines. After an intentional change to play, run
`python3 tools/record.py` to rebuild the player, check the clips and replace
the files in `tests/geode2_guest.dir/records`. Run the guest again before
committing them. Investigate an unexplained mismatch before regenerating.
