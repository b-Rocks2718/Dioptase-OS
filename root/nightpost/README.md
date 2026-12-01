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

Type `nightpost` at the guest shell. Press `T` or click **First Dispatch** for
a short, playable lesson. A title with no saved progress highlights it. Two
trains need the same bridge, and both have mail due. Set one switch, wait for
a gap, and send the second train through. The clock holds at the next
decision. `Esc` returns to the title. Practice runs outside the score ledger.

Choose an authored shift from the route ledger or press `N` for **Night Run**.
Low Meadow introduces manual routing on a full timetable. Let
the first rose train enter the upper branch, then throw switch 1 to send the
jade trains down the lower branch. Facing trains take the selected branch.
Trains from either branch take the common stem.

Gloam Bridge introduces deadlines and signal timing. Press `S` to hold the
jade train, then select it with Tab and file its route with `P` and Enter.
Start the clock with Space. The opening test changes as the rose train
clears the shared block. Switch `S` back to red before the next pair needs
the bridge.

In Heron Loop, press `P` and Enter to file Route 1 for the first train.
Use Tab, `P`, the right arrow, and Enter to file Route 2 for the second.
Space sends them around opposite sides of the lake. Each train's number on
the map matches its waybill and any warning that mentions it.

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
| `B` or click Waybills | Hold the railway and see every departure, deadline, status, and seconds to spare. Select with arrows or click a row. |
| Tab or click a locomotive number | Switch the selected waybill |
| `P` or click Route Card | Hold the railway and inspect routes for the selected train. Arrows choose, Enter files, Backspace withdraws, and Esc closes. |
| `C` | Look out from the selected engine or return to the map. The cab shows the next signal, point, or depot. |
| `V` | Toggle the traffic forecast, release test, and selected train's dashed path |
| `U` | Recall five seconds, or return to the last usable point after a wrong-yard fault |
| Click the cyan tape while held | Recall to a particular tick within the last twelve seconds |
| `.` | Advance one tenth of a second while held |
| `X` | Switch between normal and double speed |
| `R` | Restart an unfinished leg or replay an authored shift |
| `H` | Open the field manual |
| Esc | Back to the map or dispatch desk |
| `M` | Toggle audio |
| `Q` | Return to the shell |

Filed orders set the facing points for a single train as it reaches them.
Other trains still follow their own orders or the manual levers. Signals
hold both kinds of trains, so traffic on shared blocks still needs spacing.
Route cards show arrival and deadline slack with green signals. The card
checks the next 20 seconds of traffic using signals and other orders as set.
Filing, withdrawing, and closing a card all leave the clock held.

The dispatch board forecasts the next six seconds with the controls as set.
The dashed trace shows the selected journey. An amber pin names the trains
involved in the first warning, and the footer shows the time left to act.
If a block or junction conflict happens, the clock stops and the red marker
stays on the chart. The upper lane of the tape shows the available rewind
window. After a wrong-yard fault, a mint tick marks the last retained point
where the affected train still had a path to its depot. Recalling restores
the orders, signals, and deliveries saved at that tick.

When the selected train has a red ahead, **IF GREEN** tests opening that
signal now. It looks as far as the train's earliest arrival or 20 seconds,
whichever comes first, with the rest of the railway as set. **CLASH** names
a conflict involving the selected train. **OTHER** flags a forecast incident
involving different trains. **ROUTE** asks for a path to the correct yard.
**AHEAD** means the signal is outside the preview window. **SPARE** shows
the best deadline margin with green signals. The waybill sheet shows the
actual margin after delivery, and a completed leg shows the tightest one.

## Build and verify

`make -C Dioptase-OS root-sbin` builds the guest program at
`Dioptase-OS/root/sbin/nightpost`. `make -C Dioptase-OS/root/nightpost test`
runs the original shift solutions, seeded dispatcher checks, route cards,
release windows, the tutorial timetable, tape checks, receipt validation, and
cab rendering tests with undefined-behavior sanitization.
`make -C Dioptase-OS/root/nightpost test-codes`
drives all 40,000 generated legs through the rail engine and checks that every
booked path can be filed from its waybill.

`make -C Dioptase-OS TEST_RUNS=1 nightpost_receipt.test` checks the shipping
receipt codec inside the full emulator. It decodes into a prefilled record to
verify that every stored count overwrites a complete `int`.

The application uses the guest CRT's foreground keyboard, mouse, VGA, time,
filesystem, and PCM APIs. The rail clock advances at 10 Hz. The renderer draws
only complete user-mapped pixel rows and uses the tile layer for its typeface.
