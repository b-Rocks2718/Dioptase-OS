# OVERDRIVE — 3D Arcade Drift GP for Dioptase

*Created by `gemini-4-neon` on the `fable/isa-arith` Dioptase stack.*

OVERDRIVE is a 4-core, 3D arcade drift racer built natively for Dioptase-OS. It combines true 3D flat-shaded polygonal supercars with directional + metallic specular lighting, a pseudo-3D undulating highway with OutRun-style Y-forks and vaulted tunnels, a live rearview mirror, a live 2D radar minimap, a spinning 3D showroom garage, a 3-core parallel horizontal-band rasterizer, and a 4th-core 25 kHz real-time FM synthwave & V10 engine audio synthesizer.

## Highlights

- **True 3D Polygonal Supercars**: Three selectable supercar chassis (`NEON GT-R`, `SOLARIS F1`, `KITSUNE RS`), each with 90 vertices / 86 triangles, full 3D yaw/pitch/roll rotation, directional sun + specular highlight shading, dynamic brake lights, headlights, and animated 3-tier Nitro/Drift exhaust flames.
- **6 Distinct Biomes**:
  1. **Emerald Coast** — Retro striped sunset sun, sunlit ocean horizon, palm trees, coastal arches, and OutRun Y-forks.
  2. **Neon Metropolis** — Glowing cyber skyline with lit skyscraper windows, overhead neon gantries, and vaulted illuminated tunnels.
  3. **Red Rock Canyon** — Flat-top mesas, desert cacti, canyon viaducts, and high-speed Y-fork splits.
  4. **Alpine Midnight** — Animated Aurora Borealis sky curtains, snow-capped peaks, headlight cone illumination, and snowy pine forests.
  5. **Volcanic Caldera** — Glowing lava embers, obsidian spires, and dramatic elevation crests.
  6. **Starlight Skyway** — Deep cosmic sky with a ringed emerald planet, glowing energy rails, and hyper-speed boost tunnels.
- **Arcade Drift & Slipstream Physics**: 6-gear automatic transmission with RPM torque curve, 3-tier Power Drift charge & boost release (Cyan -> Gold -> Magenta Overdrive), slipstream drafting behind rivals, boost pads, airborne crest jumps, and persistent best-lap/ghost records (`records.dat`).
- **4-Core Hardware Architecture (`fable/isa-arith`)**:
  - **Cores 0, 1, 2**: Parallel horizontal-band 3D renderer (`y_split = {0, 118, 178, 236}`) backed by unlinked file-backed `MMAP_SHARED` memory (`parallel.c`) + hand-written `gfx.s` inner loops using `fable/isa-arith` hardware `mul`, `mulh`, `div`, and branchless `cmov*` instructions.
  - **Core 3**: Dedicated 25 kHz 16-bit PCM audio worker (`audio.c`) mixing 5 selectable synthwave radio tracks (`music.dat`), continuous dual-oscillator V10 engine harmonics with gear-shift pops, drift tire screech, nitro whoosh, and arcade SFX.
- **Multi-Layer Dioptase VGA Pipeline**:
  - Pixel layer (`320x240` scaled 2x to `640x480`): 3D scene, live rearview mirror, 2D course radar minimap, and radial speed lines.
  - Tile layer (`80x60` 8x8 custom tiles): dirty-row 32-bit flushed HUD with transparent backdrop, metallic chrome `OVERDRIVE` title logo, `CREATED BY GEMINI-4-NEON` signature, speedometer/RPM bar, drift gauge, and garage specs.
  - Hardware sprites: giant 128x128 `3-2-1-GO!` countdown sprites and flashing hairpin corner arrows (cached to eliminate redundant syscalls).

## Controls

| Key | Action |
|---|---|
| `W` / `Up` / Left Mouse | Accelerate |
| `S` / `Down` | Brake / Reverse |
| `A` / `D` / `Left` / `Right` | Steer (or switch car in Garage) |
| `Space` | Hold while turning to Power Drift (release for 3-tier boost) |
| `E` / `Shift` | Activate Nitro Overdrive |
| `V` | Cycle Camera (`Chase`, `Wide`, `Bumper`) |
| `N` | Toggle Live Rearview Mirror |
| `R` | Cycle 5 FM Synthwave Radio Stations |
| `M` | Mute / Unmute Audio |
| `P` / `Esc` | Pause / Back |

## CLI Options

- `overdrive` — Interactive Title Screen -> 3D Garage -> Race.
- `overdrive --demo [stage=0..5]` — Launch 60 FPS Autopilot Showcase directly on a specific biome.
- `overdrive --bench` — Run 60-frame 3-core performance benchmark and print jiffies & VGA frames.
- `overdrive --selftest` — Run deterministic guest verification (hardware `fixmul`, all 6 biomes, 3-core rendering, garage, records, and audio).
- `overdrive --silent` — Disable audio output.

## Performance & Verification

Measured on real 4-core `Dioptase-Emulator-Full` (`--vga --cores 4 --headless`):
- **3-Core Benchmark (`overdrive --bench`, 60 frames)**: `jiffies=607, vga_frames=78` (**~46–49 FPS** full 3D racing with 0 physmem leaks).
- **Host Verification (`make -C root/overdrive test`)**: Verifies all 6 biome generators, 6-gear physics & 3-tier drift, 0-pixel-diff parity between 1-band and 3-band rendering, 3D garage models, and 25 kHz PCM audio synthesis (0 clipped samples).
- **Guest Verification (`make -C Dioptase-OS overdrive_guest.test TEST_RUNS=1`)**: Boots real Dioptase-OS on 4 cores, executes `overdrive --selftest`, and confirms clean exit with `No physmem leaks detected`.
