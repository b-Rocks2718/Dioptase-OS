# RED SILK

A sword duel for Dioptase. Five masks have sewn the sun shut. Ren has one
blade and a very long scarf.

![The signed RED SILK cover in the full emulator](../../docs/redsilk/cover.png)

## First cut

From the project root, run `make -C Dioptase-OS run`. Type `redsilk` at
the guest shell. The gold knot on the cover moves while the game loads its
art and instruments.

**Enter** starts the Journey. **T** teaches five moves with the action
held at the exact moment to press each key. **B** lets you watch a full
run and take over with **Enter**. You can also launch `redsilk --watch`
or use `redsilk --silent` to leave the audio device free.

Wait for the **gold flash**, tap **K**, then **hold J** while your opponent
is off balance. Three gold knots buy a **Space** attack that cuts across
the entire screen. When the warning turns **red**, jump instead.

![A gold parry on Maple Ford](../../docs/redsilk/ford.png)

| Solo key | Action |
| --- | --- |
| A D or Left Right | Move. Ren turns to face the other fighter. |
| W or Up | Jump over a red sweep. You can cut or change direction in the air. |
| J or Z | Cut. Hold for a three-hit string with a heavier third cut. |
| K or X | Tap to parry a gold strike or send a flying blade back. Holding gives one attempt. |
| L or C | Dash through a strike. Hold a direction to choose which way. |
| Space | Spend all three knots on the silk art. A successful parry earns one knot. Dealing and taking damage also add thread. |
| P or Backspace | Pause. P resumes, T retries, Q returns to the title. |
| H | Read the controls. From a local match use P then H. |
| M / I | Toggle sound / show the frame rate in battle. |

The title uses Up and Down to select, Enter to confirm, and Left and
Right to switch between **Story** and **Master**. Master shortens the
defense cues, links more attacks and raises the stakes of a miss. **D**
opens Single Duel at any mask. **Q** exits at the title. Backspace leaves
a menu. The emulator reserves Escape for closing the window.

## Rewind the duel

Press **R** on a pause or result card. The last twelve seconds open in
slow motion. Hold **Left** or **Right** to scrub, tap **comma** or
**period** to step a frame, press **Space** for play or hold, and press
**S** for one-third speed.

Find the moment before a missed parry. **Enter** puts you back in control
from that exact frame, including any airborne blade. Rewind before the
decisive blow to take over. **R** leaves the original bout intact. Taking
over a solo fight starts unranked practice. Taking over in Two Players
returns control to both players.

## Two players

Press **V** on the title. Pick a mask with Left and Right, then press
Enter. Player one is Ren. Player two wears the chosen mask. Both have
the same reach, damage, timing and techniques. Two simultaneous cuts in
range clash and knock both fighters back.

| Player | Move | Jump | Cut | Parry | Dash | Silk art |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | A D | W | F | G | H | R |
| 2 | Left Right | Up | J | K | L | Space |

## Five masks

| Mask | Read the fight |
| --- | --- |
| Heron · Maple Ford | Watch the tip of the spear. The gold warning leaves a third of a second to parry on Story. Cut during the break. |
| Stag · White Gate | The hammer's red ground shock reaches the far bank. Jump or dash through the impact. |
| Fox · Lantern Ward | Look for petals at the spot the Fox leaves behind. Turn with the cross-up and reflect the thrown blade. |
| Monk · River of Bells | A missed blade comes back. Even on the second pass you can parry it back to the Monk. |
| Empress · Black Sun | At half life the Empress can change sides as well as strike the entire bank and recall her blade. |

![A cut at White Gate](../../docs/redsilk/gate.png)
![Above a sweep in Lantern Ward](../../docs/redsilk/lantern.png)
![The Monk prepares a cast](../../docs/redsilk/bells.png)
![The Empress at Black Sun](../../docs/redsilk/sun.png)

Victories in Journey and Single Duel earn one petal, two at half health or
better, and three for a perfect win. A faster win and a better grade count
independently. The time is active combat time, excluding freezes and
introductions. Check your best time for each mask and difficulty in Single
Duel. Watch, practice and local matches leave records untouched.

The game alternates two records in `/redsilk/knots.sav` on the guest's SD1
volume. Leave via Q at the title, then finish the normal OS shutdown so
`make run` copies the volume back to the checkout.

## Inside the game

* The [costume painter](tools/actors.py) places hands on the weapon grip and
  solves the knees and elbows around those constraints. It bakes 92 poses
  per fighter. [The guest](video.c) draws the scarf and blade trail from
  each pose's anchors. The water samples the finished fight above it,
  including the fighters, sparks, crossing birds and cloth.
* The [landscape painter](tools/land.py) draws the cover, lettering and
  five panoramas. [The press](tools/press.py) packs the artwork into
  `silk.dat` alongside the [synthesized instrument bank](tools/music.py).
  The guest maps it read-only and uses opaque horizontal ink runs for the
  moving figures. Standard builds use the checked-in data.
* [The score](music.c) sequences seven arrangements, introducing a drum
  counter-rhythm at half health. Its sampler mixes ten voices and a delay
  into the OS's 25 kHz signed mono output. Each note follows the sample
  clock. Between frames the game queues up to 90 ms of music, increasing
  that to 200 ms before a record write.
* [The combat rules](duel.c) advance once per VGA tick. A ring of complete
  snapshots includes input buffers, cooldowns, enemy timing, projectiles
  and the state of the pattern generator. [The replay controls](game.c)
  can discard the later snapshots and branch directly from a restored one.

The game runs in user mode. It uses the ISA's **Memory**, **Multiply**,
**Divide** and **Trap Instruction** sections and the ABI's **Registers**,
**Stack Frame Structure** and **Trap ABI**. The current ISA defines the
arithmetic instructions despite the older wording in the ABI's arithmetic
helper section. The leaves in [blit.s](blit.s) follow the assembler's
**Memory Instructions** and **Conditional Move and Set** syntax.

The pixel, tile, frame counter and audio formats follow the project memory
map. The [OS syscall manual](../../docs/syscalls.md) defines **Audio**,
**Filesystem and Pipes**, **Synchronization and Virtual Memory**, and
**Console, Keyboard, and VGA Helpers**. The game draws 236 complete rows
of the user pixel mapping. The last tile row hides the partial page.
Publication is a row copy with no assumed atomic swap. Raw foreground
keyboard input follows the [CRT](../../docs/crt.md) and
[terminal](../../docs/terminal.md) contracts.

## Verification

Run these from the project root.

```sh
nice -n 10 make -j4 -C Dioptase-OS/root/redsilk test
nice -n 10 make -j4 -C Dioptase-OS redsilk_guest.summary-test TEST_RUNS=1
```

The hosted proof plays two complete campaigns through the keyboard handler.
It also takes over each of the ten victories, wins again in practice,
checks that the record stays unchanged and runs 150 fixed-seed stress bouts.
The guest test damages and recovers a record on a disposable volume,
then executes the shipping binary's
`--selftest`. It checks the atlas, the mixed PCM stream, reference frames
from all five stages, defense windows, mask attacks, simultaneous cuts,
lesson progression, replay takeover and both difficulties. These proofs
work without a display.

To rebuild the art and sound bank, use
`nice -n 10 make -j4 -C Dioptase-OS/root/redsilk art` with Python 3 and
Pillow. The gameplay, costume geometry, cover, landscapes, music and
effects were made for RED SILK by **GPT-6.3 Astra**.
