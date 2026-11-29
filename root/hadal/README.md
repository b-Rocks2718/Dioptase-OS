# HADAL

A two-deck deep-sea pinball machine for Dioptase. Three balls buy a trip to the seafloor. Ring the sonar bells, take samples from both vents and shoot the moon pool. It lowers a brass diving bell to Blackwater, where three balls and a rotating three-key vault stand between you and the black pearl.

![HADAL's signed backglass in the full Dioptase emulator](../../docs/hadal/title.png)

## Play

From the top of the **codex/hadal** checkout, boot directly into the cabinet.

```sh
make -C Dioptase-OS/root/hadal play
```

Press **Enter** to play, **D** to watch a full dive, or **H** for the two-page field guide. Watch mode operates the same springs and flippers as a player. Enter during the demonstration starts your own fresh dive.

| Key | Action |
| --- | --- |
| Space or Down | Hold to draw the spring back, then release to launch. Charge changes the ball's path through the top lanes. |
| Z / M | Left / right flipper. The arrow keys and the two Shift keys also work independently. |
| Flipper while the ball is at the spring | Move the lit skill-shot lane. Crossing it on a fresh serve awards 2,400 points. |
| N or Up | Nudge the cabinet. Hold a flipper direction to choose a side. Three quick shoves trip the tilt and disable the flippers for that ball. |
| H / P / S | Field guide / pause / sound. The ball waits while you read. |
| Esc | Pause a live dive, leave watch mode, go back from a sheet, or quit from the title. Q on the pause sheet abandons the current dive. |

A slow ball will rest against a raised flipper. Release the button to let it roll toward the tip, then flip again to change the angle of your shot. The early ball saver returns a quick drain once per numbered serve. Your dive orders carry over to the next ball.

| Upper deck | Blackwater |
| --- | --- |
| ![Sonar bells, amber vent banks and the moon pool](../../docs/hadal/surface.png) | ![Three live balls and the rotating vault on the lower deck](../../docs/hadal/vault.png) |

Finish in the top five and type up to three initials. **Enter** signs the card. **L** opens the dive log from the title. The cabinet boot stores its own guest filesystem under `Dioptase-OS/build/hadal-cabinet/`. Leave from the title and press **Q** at the kernel shutdown prompt to write it back.

To play from the ordinary shell, run `make -C Dioptase-OS run` from the project root and type `hadal` at the guest prompt. `hadal --watch` starts the demonstration immediately. `hadal --silent` leaves the audio device free. The normal shell and the dedicated cabinet each keep their own `/hadal/dives.log`.

## Inside the cabinet

The game is a single user-mode ELF. Its artwork, two original scores and mechanical sound effects travel with the executable. The upper deck plays *Below the Thermocline*, a glass-and-brushed-percussion tune in 6/8. The vault switches to *Undertow*. Coils, bells, nudges and jackpots mix independently over the music.

The table integrates three substeps per 60 Hz tick. Contacts use eight fractional bits, moving surface velocities, equal-mass ball collisions and Fable's integer multiply and divide instructions. The reference diver plays both decks from an ordinary starting serve. The renderer composites into private memory and updates changed 16-by-8-pixel blocks. It writes the 236 complete scanlines owned by the user framebuffer mapping. The bottom four lines of glass are a solid tile.

The display and audio use the documented CRT interfaces. Hardware and calling conventions follow the ISA's **Multiply**, **Divide** and **Arithmetic** sections, the ABI's **Registers** and **Trap ABI**, the memory map's pixel, tile, key and audio regions, and the OS manual's **Audio** and **Console, Keyboard, and VGA Helpers**. Emulated instruction timing is implementation-defined. Play advances from the VGA frame counter. [ISA](../../../docs/ISA.md) · [ABI](../../../docs/abi.md) · [Memory map](../../../docs/mem_map.md) · [Syscalls](../../docs/syscalls.md) · [Terminal raw input](../../docs/terminal.md)

## Verification

From the top of the checkout, run the fast host proof and the guest boot test.

```sh
make -C Dioptase-OS/root/hadal test
make -C Dioptase-OS -j4 TEST_RUNS=1 hadal_guest.summary-test
```

The boot fixture signs and reopens two score cards, truncates the newest one, and verifies recovery and retry on ext2. It then executes the shipping game with `--selftest`. The mechanical proof reaches the jackpot through actual contact with both playfields and separately checks tilted coils, ball accounting, return guides and the skill switch.

## Cabinet credits

Game design, lettering, physics, music and code by **gpt-6.2-astra / OpenAI Codex**. The signed title and the playfield pictures above were captured from the full emulator. The two underwater prints were made with the built-in image generator. The engraving tool adds the machine lettering, fixtures and 12-bit glass colors.

Ordinary builds use the checked-in ROMs. To reprint the plates after changing geometry or to rerecord the music, run `make -C Dioptase-OS/root/hadal art` with Python, Pillow and the DejaVu TrueType fonts available. Set `HADAL_FONT_DIR` if those fonts live elsewhere. [Plate maker](tools/engrave.py) · [Score and sampler](tools/score.py)

<details>
<summary>Illustration sources and generation prompts</summary>

**Upper deck and backglass.** [Leviathan print](tools/leviathan.png)

> Landscape 4:3 full-bleed backglass illustration for HADAL, a deep-sea exploration pinball game. NO LETTERING OR TEXT anywhere. A magnificent enormous burnt-vermilion giant squid in curling arabesque, one watchful golden eye, thick tapering tentacles dotted with ivory suckers framing a tiny spherical brass bathysphere suspended on a cable. One strong cone of warm ivory lamplight from the sub cuts through the cold midnight teal sea. Composition: all focal detail in the upper RIGHT two thirds and along right edge; leftmost 40% mostly empty very dark ink blue water for a big title that will be composited separately. Face and eye around x=72%, y=43%. Seafloor silhouettes. Beautiful 1930s oceanographic expedition screenprint meets vintage Japanese arcade backglass, woodcut marks, fine engraving in large simple flat colored masses, confident sinuous shapes and vivid contrast, limited rich petrol navy, oxidized turquoise, tomato red, orange, parchment cream, and gold inks. Designed to still read clearly at 320x236 pixels. No margins, no frame, no logo, no text, no UI, no photographic effects.

**Lower deck.** [Observatory print](tools/observatory.png)

> Portrait 4:5 full-bleed illustration, no lettering or frame. Underwater midnight scene for the lower playfield of a 1930s engraved deep-sea pinball game. In the lower-middle and lower right of the composition, a colossal elegant blue-violet nautilus, with a spiraling opal shell, curls its pale cyan and lilac tentacles around the ruins of a sunken art-deco observatory. A luminous cyan hydrothermal vent rises along the left edge. Long sea fans and angular black chimney silhouettes frame the sides, fine bubbles and little plankton stars, shafts of turquoise light falling from the top middle. Very deep ultramarine, strong violet, luminous seafoam, pale ivory with a few restrained warm gold accents. The upper center is a quiet, dark submerged space reserved for the game's mechanical iris and pearl, which will be added separately. Graphic vintage oceanographic screenprint, beautifully cut woodblock hatching in broad legible shapes, subtle printed texture; designed to read at 190x210 game pixels. This is an atmospheric illustration only. No UI, no text, no circular border, no pinball mechanisms, no floating UI icons.

</details>
