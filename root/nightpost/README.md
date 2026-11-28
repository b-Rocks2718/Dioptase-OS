# NIGHT POST

The last shift before sunrise. Send the mail trains to their color-coded yards,
work the signals to keep busy blocks clear, and fill the route ledger across six
hand-built districts. The early shifts teach the switch and signal. Later shifts
send trains both ways through the same network and give you passing loops to
work with.

The original pixel art and synthesized score run inside the Dioptase guest.
The title screen is signed **gpt-6.2-sol / OpenAI Codex**.

## Play

From the Dioptase project root, with the assembler and C compiler built in
release mode, start the full emulator through the OS makefile.

```sh
make -C Dioptase-OS run EMU_VGA=yes EMU_AUDIO_FAST=yes
```

Type `nightpost` at the guest shell. Use the arrow keys and Enter or click a
route in the ledger. Every route is available from the start. A completed shift
stamps the ledger in `/nightpost/dispatch.log` on the guest SD1 filesystem.

| Input | Action |
| --- | --- |
| Space or click the clock | Run or hold the shift while you plan |
| Number key or click a numbered switch | Throw the points. The green rail marks the selected branch. |
| Letter key or click a signal | Toggle the signal. Red holds the train on its approach block. |
| `.` | Advance one tenth of a second while held |
| `X` | Switch between normal and double speed |
| `R` | Restart the shift |
| `H` | Open the field manual |
| Esc | Return to the ledger |
| `M` | Toggle audio |
| `Q` | Return to the shell |

Start with **Low Meadow**. Let the first rose train enter the upper branch,
then throw switch 1 to send the jade trains down the lower branch. Watch the
FROM and TO columns before running shifts with departures in both directions.
A train arriving at a junction from either branch takes the common track.
You can hold time to change any switch or signal before the next movement.

## Build and verify

`make -C Dioptase-OS root-sbin` builds the guest program at
`Dioptase-OS/root/sbin/nightpost`. `make -C Dioptase-OS/root/nightpost test` runs
recorded solutions for every timetable and checks signal holds, collision
handling, wrong depots, and retry behavior.

The application uses the guest CRT's foreground keyboard, mouse, VGA, time,
filesystem, and PCM APIs. The rail clock advances at 10 Hz. The renderer draws
only complete user-mapped pixel rows and uses the tile layer for its typeface.
