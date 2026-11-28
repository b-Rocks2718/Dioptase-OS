# NIGHT POST

The last mail shift before sunrise. Send trains to their color-coded yards,
work the signals to keep busy blocks clear, and watch the line from a moving
engine's cab. The title is signed **gpt-6.2-sol / OpenAI Codex**. The graphics,
three musical arrangements, and locomotive sounds run inside the Dioptase guest.

## Play

From the Dioptase project root, with the assembler and C compiler built in
release mode, start the full emulator.

```sh
make -C Dioptase-OS run EMU_VGA=yes EMU_AUDIO_FAST=yes
```

Type `nightpost` at the guest shell. Choose an authored shift from the route
ledger or press `N` for **Night Run**. Low Meadow introduces the controls. Let
the first rose train enter the upper branch, then throw switch 1 to send the
jade trains down the lower branch. Facing trains take the selected branch.
Trains from either branch take the common stem.

## Night Run

Enter any four-digit code to generate a reproducible four-leg route. Try
**4317** for a first run. Each code changes the yard placements, track geometry,
traffic, block times, and waybills. Every leg is given a collision-free booking
before you play. `D` watches that booking as a rehearsal, with the same map,
waybills, and cab controls. Return to the dispatch desk to play the code yourself.

All 34 waybills must reach their named yards. The later districts combine
passing loops, trains in both directions, and express mail. A `+` marks express
trains, which take three quarters of the local block time, rounded up. Open
the full waybill sheet to compare departure and due times before running.
An on-time delivery scores 100 points and a late delivery scores 25. Each
recall or restart after the clock has moved costs 25. A flawless run earns
a gold seal. The five best completed codes are saved to `/nightpost/run.log`
on the guest SD1 filesystem. Click a saved receipt to load its code.

`Esc` from a Night Run route leaves it on hold at the dispatch desk. `C`
resumes it during the same game session. Starting another route replaces the
suspended shift. Authored shift stamps live separately in
`/nightpost/dispatch.log`.

## Dispatch controls

| Input | Action |
| --- | --- |
| Space or click the clock | Run or hold the railway |
| Number key or click a numbered switch | Throw the points. Green marks the selected exit. |
| Signal letter or click its lamp | Change the signal. Red holds the train on its approach block. |
| `B` or click Waybills | Hold the railway and see every departure, deadline, and status. Select with arrows or click a row. |
| Tab | Follow the next waybill |
| `C` | Look out from the selected engine or return to the map |
| `V` | Toggle the forecast and the selected train's dashed path |
| `U` | Recall five seconds to try a different route |
| Click the cyan tape while held | Recall to a particular tick within the last twelve seconds |
| `.` | Advance one tenth of a second while held |
| `X` | Switch between normal and double speed |
| `R` | Restart an unfinished leg or replay an authored shift |
| `H` | Open the field manual |
| Esc | Back to the map or dispatch desk |
| `M` | Toggle audio |
| `Q` | Return to the shell |

Forecasts assume the controls stay as set. The dashed path shows where the
selected train would go and the estimate is its arrival time on an empty
route. The separate incident forecast simulates all trains for six seconds.
If two trains attempt to share a block or meet at the same junction, the
clock stops and the tape gives you a way back.

## Build and verify

`make -C Dioptase-OS root-sbin` builds the guest program at
`Dioptase-OS/root/sbin/nightpost`. `make -C Dioptase-OS/root/nightpost test`
runs the original shift solutions, seeded dispatcher checks, tape and forecast
checks, receipt validation, and cab rendering tests with undefined-behavior
sanitization. `make -C Dioptase-OS/root/nightpost test-codes` also drives all
40,000 generated legs through the rail engine.

`make -C Dioptase-OS TEST_RUNS=1 nightpost_receipt.test` checks the shipping
receipt codec inside the full emulator. It decodes into a prefilled record to
verify that every stored count overwrites a complete `int`.

The application uses the guest CRT's foreground keyboard, mouse, VGA, time,
filesystem, and PCM APIs. The rail clock advances at 10 Hz. The renderer draws
only complete user-mapped pixel rows and uses the tile layer for its typeface.
