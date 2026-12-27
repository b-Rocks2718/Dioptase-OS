# Replaying a fight

Run from the game directory on the development machine. Use an empty results directory per build. The program loads the real region once per sample and runs one child at a time with a fresh copy of game state. It uses the 32-bit host build and its linker. No target code or saved game is required.

```sh
sh tools/host/fight.sh "$OUT/fight"
python3 tools/host/fights.py "$OUT/fight" "$OUT/trials" > "$OUT/table.md"
python3 tools/host/fights.py "$OUT/fight" "$OUT/trials" --beds > "$OUT/walks.csv"
```

The default run covers seeds 1 through 60. Use `--only bigdog bin` for a subset, `--players 21` for careful and middling, or `--report` to print all logs in the directory again. A subset replaces only the named rows. Keep walks and other CSV files outside the trial directory.

## Duels during walks

In a tour, use `duel bigdog 3 1`, `duel precentor 3 1`, `duel bigfish 3 1` or `duel sun 3 1` after reaching the arena and waking its occupant. The numbers are the profile (0 to 3) and the desired ending (0 force, 1 kind). The tours take profile 3: whether the game can be walked through must not depend on luck. The House keeps its own player. The laboratory and the four tours use the same player, who sees the poses and sign strokes, hears the effects, and presses ordinary keys. Each tour duel starts the hand at seed 1. The walk supplies the player's position, health, vocabulary and world clock. An absent opponent, death, wrong ending or five-minute timeout fails the command.

## Bedside rematches

```sh
python3 tools/host/fights.py "$OUT/fight" "$OUT/dreams" --nightmare > "$OUT/dreams.md"
"$OUT/fight" --nightmare bigdog "$OUT" 3 0 1 1 1
```

These runs share the game's arena setup and use 76 crystals in every region, half of the 153 available when the trials were tuned. They cover the four eligible creatures and profiles 3, 2, 1 and 0 by default. The players adjust the timing of a sidestep to the new crouch and wave cues. Reaction delays, errors and damage accounting stay the same. The bedside tour checks waking and saved progress separately.

## Reading the table

Each great creature has separate force and kind trials. In ordinary encounters the number after × counts visible group members near the starting point. The remaining inhabitants stay in the room and can intervene. A group clears once all original members die, depart or become calm. Escaping alone does not score.

Seconds are median elapsed time among wins, including time spent writing. Flames are the mean left on wins. Lost is mean incoming damage across **all** attempts in whole-flame units. It includes the full value of a fatal blow, so it can exceed the initial supply. Only accepted wounds count. The referee identifies melee attackers directly and other blows by their knockback and region. Check this mapping when adding an attack or reusing a knockback value.

Each raw record gives encounter, kind route flag, profile, seed, group size, result, elapsed beats, remaining quarters, incoming quarters, last wound beat, fatal blow, and hit counts. Results are 1 for a win, 0 for five minutes, −1 for death, −2 for the other ending and −3 for leaving a dream arena.

|Profile|Reaction in beats|Seconds per stroke|Wrong direction|Habit|
|---|---:|---:|---:|---|
|0 careless|30|0.34|18%|Stands and shoots|
|1 middling|20|0.24|8%|Tries for another shot|
|2 careful|13|0.17|2%|Keeps clear and answers|
|3 perfect|0|0.10|0%|Checks for avoidable hits|
|4 sparks|13|–|–|Careful movement, no signs|

All players know the tactics for the chosen route. These runs measure execution once the player understands a cue. They cannot estimate how long it takes a new player to recognise one. Sight uses a cone and a ray to the body centre. Sound uses the effect, gain and approximate bearing before mixing. Poses, visible strokes and marked areas enter a delayed queue. The player can remember the room and its exits. The referee alone reads the outcome. Crystal counts approximate half the supply through each region, with 21, 36, 57, 70 and 88 in travel order.

## Checking a hit

```sh
"$OUT/fight" bigdog "$OUT" 1 0 1 1 1 1187 1253
```

After the encounter and scratch directory come profile, kind flag, first seed, number of trials, trace flag, first picture beat and last picture beat. The trace contains private state for diagnosis. Pictures use the game renderer every sixth beat. Use a count of zero to list beds and inhabitants.

The walks file gives encounter, best successful bed walk in whole seconds rounded up and shortest complete navigation path in metres. A −1 means the test did not find one. Paths can omit jumps and special doors. Walks use the ordinary controls and require a living arrival within three metres. The script tries navigation, direct approaches and selected turns from the tours. It restores the opened gate for the hut and the screen for the Halls on the return route. It does not replay an entire prior save.
