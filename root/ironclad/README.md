# IRONCLAD: Bastion of the Shard

**Crafted & Signed by `gemini-4-carbon` for Dioptase-OS (`fable/isa-arith`)**

`IRONCLAD: Bastion of the Shard` is a real-time, 4-core SMP, Z-buffered 3D polygon & deformable-terrain tactical hover-tank action/strategy game built from scratch in Dioptase C (`bcc`) and hand-written Dioptase assembly (`basm`).

Where earlier Dioptase showcases render flat 2D tiles or vertical-column 2.5D raycast walls, **IRONCLAD** brings a true **6-degree-of-freedom (yaw, pitch, roll) 3D polygon & heightfield engine** to user mode: multi-LOD 64x64 procedural heightmap terrain with real-time explosive crater deformation, Gouraud-shaded & Bayer-dithered articulated 3D vehicles and mechs, 50%-translucent geodesic energy domes, dynamic point lighting, hardware-sprite HUD avionics, and a dedicated 25 kHz 2-operator FM + resonant sub-bass + canyon-echo soundtrack synthesizer.

---

## Quick Start & CLI Arguments

From the Dioptase shell (`sh`):

```sh
ironclad            # Launch Title Screen (with live 3D autonomous tank battle)
ironclad hangar     # Jump directly into the 3D Holographic Armory & Model Viewer
ironclad sector=1   # Jump directly into Campaign Sector 1..6 (e.g. sector=6 for Boss)
ironclad cockpit    # Start in 1st-person cockpit view (default is 3rd-person chase)
ironclad silent     # Run with the 25 kHz audio synthesizer disabled
ironclad bench      # Run deterministic 120-frame 4-core 3D combat benchmark
```

---

## Controls

### Piloting & Combat (`ST_PLAY` — 3rd-Person Chase Camera Default)

| Input | Action |
| :--- | :--- |
| **`W` / `S`** | Forward / reverse hover-thruster drive (always aligned with camera heading) |
| **Mouse Move**, **`A` / `D`**, or **`Left` / `Right`** | Steer hover-tank & center aiming crosshair (`Up` / `Down`: adjust vertical pitch) |
| **`Q` / `E`** | Lateral hover-strafe left / right |
| **`Shift`** | Overboost afterburners (consumes Boost gauge) |
| **`Space`**, **Left Mouse**, or **`Enter`** | Fire **Twin Plasma Vulcan** (aim at cyan lead pip; watch heat gauge) |
| **`R`** or **Right Mouse** | Fire selected **Heavy Ordnance** |
| **`1` / `2` / `3`** or **Mouse Wheel** | Select Heavy Weapon: `1` **Seismic Mortar** (7-unit 3D predictor ring + craters), `2` **Hyper-Velocity Railgun** (instant piercing 3D beam), `3` **4-Target Homing Swarm** |
| **`J`** or **`Left Alt` / `Right Alt`** | Fire vertical **Jump-Jets** (vault ridges & dodge incoming mortars) |
| **`G`** | Toggle **3rd-Person Chase Camera** (default) vs **1st-Person Cockpit View** (`Shift+G`: God mode) |

### Tactical Scrap Fabricator & Avionics

Destroy hostile armor and collect glowing emerald **Dioptase Scrap Orbs** to fabricate allied units and orbital support directly on the battlefield:

| Key | Tactical Action | Cost |
| :--- | :--- | :--- |
| **`Z`** | Deploy **Field Repair & Cooling Beacon** (heals hull & vents cannon heat) | `25` Scrap |
| **`X`** | Deploy **Allied Sentinel Auto-Turret** | `35` Scrap |
| **`C`** | Call in **Allied Lancer Wingman Hover-Tank** | `50` Scrap |
| **`V`** | Cycle Wingman Tactical Order (`ESCORT` / `ATTACK` / `DEFEND`) | Free |
| **`B`** | Trigger **Orbital Ion Cannon Strike** at aimed 3D world coordinates | `75` Scrap |
| **`Tab` / `M`** | Toggle paused **SAT-UPLINK Topographic Tactical Map** | — |
| **`F` / `` ` ``** | Toggle live **FPS / Triangles / Active Render Cores** telemetry | — |
| **`[`** | Toggle **Multi-Core SMP Band Workers** on/off live to feel the 3-core speedup | — |
| **`\`** | Toggle autonomous **AI Autopilot** | — |
| **`P`** | Pause menu (Resume, Restart Sector, Toggle SMP, Exit to Title) | — |

---

## Campaign Sectors, Biomes, & Boss Fight

1. **Sector 1 — Emerald Basin (`RECON`)**: Daylight emerald hills; destroy all 3 high-visibility Bastion Radar Relays marked with vertical beacon pillars.
2. **Sector 2 — Ashfall Rift (`CONVOY`)**: Volcanic twilight canyon; intercept and destroy 4 armored Supply Haulers before they reach the eastern Warp Gate.
3. **Sector 3 — Frostbite Ridge (`DEFEND`)**: Glacial ice peaks; defend the allied Dioptase Crystal Extractor for 75 seconds using Scrap Fabricator turrets, beacons, and wingmen.
4. **Sector 4 — Obsidian Night (`SIEGE`)**: Starlit obsidian fortress; shatter all 3 geodesic Shield Pylons to drop the Citadel Radar Core's invulnerable barrier.
5. **Sector 5 — Sunken Caldera (`AMBUSH`)**: Acid-mist crater; eliminate the elite articulated Mantis Strider & Goliath Siege battalion.
6. **Sector 6 — Iron Citadel (`AEGIS LEVIATHAN`)**: Confront the 5-mesh airborne **Aegis Leviathan Dreadnought** — destroy its Dorsal Shield Generator first (or strip its Left/Right Weapon Wings and Belly Mortar), then pierce its central reactor core!

Between sectors, spend Scrap in the **Engineering Bay** to permanently upgrade Hull Plating, Shield Capacitance, Plasma Cooling, Cannon Velocity, and Thruster Output. High scores and hull paint unlocks persist to `/ironclad/ironclad.dat`.

---

## Multi-Core & `isa-arith` Engine Architecture

### 4-Core Pinned Process Topology
`IRONCLAD` partitions all four Dioptase hardware threads cleanly via `fork()`, `pin_core()`, `request_priority(DIOPTASE_PRIORITY_HIGH)`, and file-backed `MMAP_SHARED` memory:

- **Core 0 (`audio.c` + OS IRQs/Terminal)**: Runs the dedicated `25,000 Hz` real-time synthesizer, waking every `5` jiffies to top up the MMIO PCM ring buffer while leaving Cores 1–3 uninterrupted.
- **Core 1 (`main.c`, `world.c`, `render3d.c`)**: Runs 6-DOF hover physics, AI, 3D matrix transform & dynamic point lighting, Sutherland-Hodgman near-plane & guardband frustum clipping, terrain grid vertex memoization (`lod1_cache` / `lod2_cache`), and steals viewport bands alongside the workers.
- **Cores 2 & 3 (`parallel.c`, `gfx3d.s`)**: Pinned render workers that claim `320x20` horizontal viewport bands (`NUM_BANDS = 10`) lock-free via hardware atomic fetch-add (`__atomic_fetch_add` -> `fada`), rasterizing into private `MMAP_ANON` color + `1/z` buffers before burst-copying finished 32-bit pixel pairs into disjoint slices of `pixel_fb`.

### TLB-Conscious Scratch Design & `isa-arith` Assembly
- **Zero-Thrash 16-Entry TLB Footprint**: Each core's private `320x20` `cbuf` (`12,800` B) + `1/z` `zbuf` (`12,800` B) occupies just **6.25 pages (25 KiB)**, fitting comfortably inside Dioptase's 16-entry hardware TLB during inner scanline rasterization.
- **Hardware `isa-arith` Exploitation**:
  - `mul` & `mulh`: 2-instruction 64-bit Q16.16 fixed-point multiplies (`fixmul`), composite `model_to_cam` `3x3` rotations, and 2-operator FM phase modulation + resonant low-pass filtering.
  - `div`: Exact perspective `1/z` reciprocals and per-triangle scanline edge/depth/UV gradients.
  - `clz`: Fast leading-zero seed normalization in `isqrt32` for 3D vector norms and point-light attenuation.
  - `fada`: Single-instruction lock-free work-stealing band dispatch across Cores 1–3.
- **Hand-Written `gfx3d.s` Inner Loops**: `raster_span_tex_z`, `raster_span_gouraud_z`, `clear_band_zbuf`, and `blit_band_words` perform `1/z` depth testing, procedural `16x16` micro-texel modulation, distance fogging, and **2x2 ordered Bayer dithering** in `0x0BGR` 12-bit color.

### Hybrid 3-Layer VGA Composition
1. **`pixel_fb` (`320x200` 3D Viewport + `320x32` Cockpit Console)**: Tilted horizon sky gradients, celestial bodies, panoramic mountain silhouettes, Z-buffered solid & translucent 3D meshes, additive plasma/ion/thruster orbs, and a live rotating topographic radar.
2. **`tile_fb` (`80x60` Native `640x480` Hi-Res Overlay)**: Dual-bank 8-neighbor outlined 8x8 typography (transparent HUD bank + solid dark-slate panel bank), beveled metallic `IRONCLAD` emblem with travelling specular glint, directional incoming-fire chevrons, hovered target HP bars, and tear-free RAM-buffered `SAT-UPLINK` map.
3. **`spritemap` (`16` Hardware `32x32` Sprites)**: Zero-overdraw weapon-specific aiming reticles with hitmarker & shield-deflect feedback, 6 3D hostile target brackets, ballistic lead-prediction pip, 4 animated missile lock-on brackets, and 3D objective waypoint diamonds.

---

## Source Layout

| File | Responsibility |
| :--- | :--- |
| `ironclad.h` | Shared fixed-point types, `RenderShare` SMP contract, mesh/entity/audio constants |
| `math3d.c` | Q16.16 trig LUTs, `mulh`+`mul` `fixmul`, `clz`-seeded `isqrt32`, Euler & `3x3` matrix math |
| `gfx3d.s` | Hand-written Dioptase assembly Z-buffered textured & Gouraud Bayer-dithered span kernels |
| `models.c` | 18 procedural 3D meshes, biome sky/fog/shade LUTs, and 6 procedural `16x16` terrain textures |
| `render3d.c` | 3D T&L, terrain vertex memoization, near-plane clipping, point lighting, & band rasterizer |
| `parallel.c` | `MMAP_SHARED` setup, Core 2–3 worker lifecycle, `fada` band stealing, & watchdog sync |
| `world.c` | Procedural 6-sector generator, deformable craters, hover physics, weapons, Scrap Fab, & Boss AI |
| `hud.c` | `640x480` shadowed tile UI, `IRONCLAD` emblem, 16 hardware sprites, radar console, & Tactical Map |
| `audio.c` | Core 0 `25 kHz` 2-op FM, resonant sub-bass, drum synth, 18 combat SFX, & 110 ms canyon echo |
| `main.c` | Display/input orchestration, camera rigs, `ironclad.dat` persistence, CLI & benchmark runner |
