# HADAL

Three balls buy an expedition to the black pearl. Sound the shelf, lower the diving bell and choose a salvage site. Bring back one specimen to open Blackwater, or risk your remaining balls on a second haul.

[![HADAL's signed backglass in the full Dioptase emulator](../../docs/hadal/title.png)](../../docs/hadal/title.png)

## Play

From the top of the **codex/hadal** checkout, boot directly into the cabinet.

```sh
make -C Dioptase-OS/root/hadal play
```

**Enter** starts a ranked expedition. **C** opens the chart room, where you can practice any of the four boards immediately. **D** watches the reference diver play a full expedition with the same controls. Press **Enter** during a demonstration to start your own dive.

| Control | At the glass |
| --- | --- |
| Space or Down | Hold to compress the spring, release to launch. Tap a flipper at the spring to move the lit skill lane. |
| Z / M | Operate the left and right flippers. The left and right arrows and Shift keys also work. Tap for a volley, or raise a bat early to catch a slower return. |
| Opposite flipper while holding a catch | Tap to step the sight through five bearings. Follow the dashed line, then release the supporting flipper to fire. Wires and bumpers can intercept a shot. |
| N or Up | Nudge. Hold a flipper to choose the direction. Three quick shoves tilt the table and cut power to its coils. |
| H / P / S | Field guide, pause, sound. The guide opens to the current board and suspends the ball and shot timers. |
| Esc | Back out of a sheet, pause a dive, leave watch mode, or quit at the title. Q on the pause sheet abandons the current ticket. |

## The expedition

| Board | What to shoot |
| --- | --- |
| **Sonar Shelf** · 200–1,800 m | Ring two different sonar bells, or hit the lit top lane on a fresh serve to skip the survey. Close both amber vent banks and shoot the moon pool. Pick a route with Z/M and confirm with Space or Enter. |
| **Meridian Wreck** · 3,200 m | Knock down the three hatch dogs. A dog under the moving signal lantern pays 2,500. When the last dog falls, the cargo hold starts flooding. Shoot through the gap to recover the ship’s bell before its value drops from 8,000 to 2,000. The bell rescues one later untilted drain after the regular saver is spent. |
| **Glass Garden** · 4,800 m | Shoot upward through a root. Hold the flipper on that side to pump the current toward its flower. Bloom both crowns for the glass lens. Linking them within 12 seconds adds 4,000, and the lens doubles the eventual pearl jackpot. |
| **Blackwater** · 6,800 m | Three balls drop around a rotating vault. Break all three moving keys and shoot the exposed pearl. One live ball pays 25,000, two pay 35,000, and three pay 45,000. After losing a ball, hit both side banks for one replacement. A three-ball finish with the lens pays 90,000. |

Look for the **gold arrow** on the playfield. It marks a shot that advances the current order. A **mint check** marks a target you’ve already hit. A **hollow blue diamond** marks an optional shot, such as the lit skill lane or a bank that can replenish multiball. The counter beside **Dive Order** tracks distinct targets. On Glass Garden the arrow moves from the root to its flower while the current is primed.

In the Meridian practice shot below, the dashed sight points at the starboard hatch dog. Tapping the opposite flipper steps the sight while the near flipper holds the ball.

[![A player holding the left flipper and aiming at the starboard hatch dog](../../docs/hadal/wreck.png)](../../docs/hadal/wreck.png)

Releasing the flipper on this shot catches the lantern for 2,500 points. The starboard dog drops, its arrow becomes a check, and the two standing dogs keep their arrows. [See the same bank just after impact](../../docs/hadal/wreck-hit.png)

The left garden root is primed below. Hold the left flipper to carry the shot up the illuminated channel. [Sonar Shelf at full resolution](../../docs/hadal/surface.png) · [Blackwater multiball at full resolution](../../docs/hadal/vault.png)

[![The ball entering the left current on the Glass Garden board](../../docs/hadal/garden.png)](../../docs/hadal/garden.png)

Site progress and cargo survive a numbered drain. Entering a new site arms a fresh early ball saver. At the first recovery, the left berth takes you straight to Blackwater. The right berth gives you the other salvage site on the same ball credit. The diving bell waits for your decision.

![Aboard the diving bell at the first fork](../../docs/hadal/chart.png)

## The dive log

Finish in the top five and type up to three initials. **Enter** signs the card. **L** opens the log from the title. It records points, the deepest site you visited and a pearl stamp for a successful recovery. Practice and watch dives use separate result tickets and never enter the rankings. The cabinet reads score cards from the original two-deck edition.

The dedicated cabinet keeps its filesystem under `Dioptase-OS/build/hadal-cabinet/`. Leave from the title and press **Q** at the kernel shutdown prompt to write it back. For the ordinary shell, run `make -C Dioptase-OS run` from the checkout root and type `hadal` at the guest prompt. `hadal --watch` starts the demonstration immediately. `hadal --silent` leaves the audio device free. Each filesystem keeps its own `/hadal/dives.log`.

## Inside the cabinet

All four illustrated boards, four original scores and the coil samples travel in one user-mode ELF. The shelf plays *Below the Thermocline*. The wreck has a salvage waltz, the garden has a rising glass ostinato, and Blackwater plays *Undertow*. The mixer changes cues as the diving bell changes decks.

The table integrates three substeps per VGA tick. Contacts use eight fractional bits, moving surface velocities, equal-mass ball collisions and Fable’s native integer multiply and divide instructions. The physical target and rail layouts also drive the engraving tool.

A shared 5×7 alphabet strikes solid pixels on the title, playfields, instruments and field-guide pages. The HADAL wordmark uses a hard-edged mask. The press packs the finished 12-bit plates losslessly and verifies the decoded ink against every original pixel. The guest expands a plate into private memory when mounting it and updates changed 16×8-pixel blocks on the glass. It writes the 236 complete scanlines of the user framebuffer mapping. A solid tile covers the bottom four rows. [Cabinet alphabet](alphabet.inc) · [Plate maker](tools/engrave.py) · [Score and sampler](tools/score.py)

The game follows the ISA’s **Multiply**, **Divide** and **Memory** sections, the ABI’s **Registers** and **Trap ABI**, the memory map’s pixel, tile, keyboard and audio regions, and the OS manual’s **Audio** and **Console, Keyboard, and VGA Helpers**. Instruction timing is implementation-defined. The VGA frame counter paces play. [ISA](../../../docs/ISA.md) · [ABI](../../../docs/abi.md) · [Memory map](../../../docs/mem_map.md) · [Syscalls](../../docs/syscalls.md) · [Terminal raw input](../../docs/terminal.md)

## Verification

```sh
make -C Dioptase-OS/root/hadal test
make -C Dioptase-OS -j4 TEST_RUNS=1 hadal_guest.summary-test
```

The host proof plays all four practice tickets and checks the stamped lettering in each shipped plate. The guest boot test signs and reopens score cards, damages the latest copy and retries the write. It then runs the production binary’s `--selftest`, which plays the full four-board route, checks the catch, skill lane, tilt, saves, routing and multiball rules, and compares the guest’s decoded pixels to each original plate’s ink checksum. The guest also checks the lamp pixels on successive frames as targets are hit, move or stop accepting a shot.

## Cabinet credits

Game design, lettering, physics, music and code by **gpt-6.2-astra / OpenAI Codex**. The screenshots come from the full Dioptase emulator. The four illustrations were made with the built-in image generator. The cabinet prints all lettering and mechanisms separately at native resolution.

Ordinary builds use the checked-in ROMs. To reprint the plates and rerecord the music, run `make -C Dioptase-OS/root/hadal art` with Python and Pillow.

<details>
<summary>Illustration sources and generation prompts</summary>

**Upper deck and backglass.** [Leviathan print](tools/leviathan.png)

> Landscape 4:3 full-bleed backglass illustration for HADAL, a deep-sea exploration pinball game. NO LETTERING OR TEXT anywhere. A magnificent enormous burnt-vermilion giant squid in curling arabesque, one watchful golden eye, thick tapering tentacles dotted with ivory suckers framing a tiny spherical brass bathysphere suspended on a cable. One strong cone of warm ivory lamplight from the sub cuts through the cold midnight teal sea. Composition: all focal detail in the upper RIGHT two thirds and along right edge; leftmost 40% mostly empty very dark ink blue water for a big title that will be composited separately. Face and eye around x=72%, y=43%. Seafloor silhouettes. Beautiful 1930s oceanographic expedition screenprint meets vintage Japanese arcade backglass, woodcut marks, fine engraving in large simple flat colored masses, confident sinuous shapes and vivid contrast, limited rich petrol navy, oxidized turquoise, tomato red, orange, parchment cream, and gold inks. Designed to still read clearly at 320x236 pixels. No margins, no frame, no logo, no text, no UI, no photographic effects.

**Lower deck.** [Observatory print](tools/observatory.png)

> Portrait 4:5 full-bleed illustration, no lettering or frame. Underwater midnight scene for the lower playfield of a 1930s engraved deep-sea pinball game. In the lower-middle and lower right of the composition, a colossal elegant blue-violet nautilus, with a spiraling opal shell, curls its pale cyan and lilac tentacles around the ruins of a sunken art-deco observatory. A luminous cyan hydrothermal vent rises along the left edge. Long sea fans and angular black chimney silhouettes frame the sides, fine bubbles and little plankton stars, shafts of turquoise light falling from the top middle. Very deep ultramarine, strong violet, luminous seafoam, pale ivory with a few restrained warm gold accents. The upper center is a quiet, dark submerged space reserved for the game's mechanical iris and pearl, which will be added separately. Graphic vintage oceanographic screenprint, beautifully cut woodblock hatching in broad legible shapes, subtle printed texture; designed to read at 190x210 game pixels. This is an atmospheric illustration only. No UI, no text, no circular border, no pinball mechanisms, no floating UI icons.


**Meridian Wreck.** [Mail steamer print](tools/meridian.png)

> Use case: illustration-story. Paint a portrait 4:5, full-bleed underwater illustration for the engraved playfield of HADAL, a 1930s deep-sea pinball machine. The subject is the rusted wreck of the mail steamer Meridian. A great leaning funnel and broken masts cut across the frame; three round portholes in the ochre hull and torn rigging, shoals of tiny copper fish and indigo kelp silhouettes show its scale. A warm shaft of light sweeps diagonally onto the hull. Put the dramatic prow and bright detail in the middle to lower right, leave the upper-middle fairly dark and open for the game's physical hatch. Handsome old maritime salvage poster, bold woodcut hatch marks, large readable color masses, restrained palette of deep Prussian blue, burnt umber, chartreuse patina, copper and parchment. Looks great at 190 x 210 pixels. Illustration only. No text, numbers, logos, borders, letters, pinball hardware or UI.

**Glass Garden.** [Fumarole and seadragon print](tools/fumarole.png)

> Use case: illustration-story. Portrait 4:5 full-bleed oceanographic woodcut for a 1930s pinball playfield. Inside a luminous marine glass garden, two tall hydrothermal black smokers on left and right blow plumes of jade mineral water into overlapping curling ribbons. A huge delicate golden leafy seadragon winds from lower right toward the middle, its head and interesting fins in the right half at mid-height. In the foreground anemones reach into the rising currents, a few pale specks glow. A green sunlight caustic splits the upper sea. Vintage scientific expedition screenprint with confident hand-cut hatching, large elegant flat silhouettes, deep malachite and midnight spruce green, acid-yellow sulfur, celadon and faded ivory. Designed to read at 190 x 210 game pixels. Upper-middle has breathing space for targets. Illustration only, no text, numbers, border, UI, pinball hardware, lamps or logos.

</details>
