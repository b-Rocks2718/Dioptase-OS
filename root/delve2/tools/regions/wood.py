"""The Wood That Was Told (`wood`).

A valley-sized cavern under a vaulted painted night sky (`ceiling_painted`), forty years
dark, filled with straight black forearm-trunks topped with open five-fingered hands
climbing a silver-earth hill toward a hilltop clearing where the shattered hollow green
shell of the sun lies half-sunk.

Lighting uses two switchable global styles so night and day transform the same world:
  style 4 ("Moonlight"): luminous indigo-silver night sky and cold moonbeams (on at start)
  style 5 ("Daylight"):  blazing golden sunlight and emerald canopy bounce (off at start)
  style 0 (steady):      glowing violet star-moss, emerald sun-shell core, warm bed alcoves
"""

import math
import numpy as np
from kit import ADD, BOTH, CLEAR, FLOW, GLOW, WATER, ring

# Switchable lighting styles: 4 = Moonlight (on at start), 5 = Daylight (fades in on Day).
MOON_STYLE = 4
DAY_STYLE = 5

# High-contrast radiosity palette calibrated for 1/d^2 falloff across a vaulted valley.
MOON_SKY = (2.85, 4.76, 15.50)      # washes ceiling_painted brush strokes in Starry-Night cobalt
MOON_BEAM = (1.81, 3.46, 10.10)     # cold silver-blue moonlight on ground & pale hands
MOON_FILL = (0.81, 1.45, 4.70)      # moonlight ambient bounce
DAY_SUN = (12.20, 8.9, 3.15)      # radiant golden sunlight transforming the entire wood
DAY_SKY = (9.50, 12.00, 14.50)      # warm azure-gold morning wash on the painted sky vault
DAY_CANOPY = (4.60, 12.80, 3.80)    # lush living emerald bounce under the sunlit trees
MOSS_GLOW = (1.65, 0.34, 2.21)      # violet star-moss pools guiding paths in the dark
SHELL_GREEN = (0.75, 5.80, 2.20)    # emerald core light inside the broken green sun shell
WARM_BED = (2.94, 1.28, 0.37)       # warm amber lantern beside each bed
HOUSE_WARM = (1.64, 0.76, 0.23)     # warm window glow on the crooked painted House
POND_TEAL = (1.10, 4.20, 6.80)      # teal reflection glow rising from Moon Pond


# ---------------------------------------------------------------------------
# Reusable Wood geometry helpers
# ---------------------------------------------------------------------------

def box_zone(r, name, lo, hi, wall="bark_sleeve", floor="ground_silver",
             ceiling="ceiling_painted", lux=2.0, density=64, at=None):
    """Carve a labeled hollow chamber with Wood-friendly light spacing."""
    with r.zone(name, at):
        r.box(lo, hi, {"wall": wall, "floor": floor, "ceiling": ceiling},
              lux=lux, density=density)


def vaulted_zone(r, name, x0, x1, y0, y1, z0, z_eave, z_peak,
                 wall="bark_sleeve", floor="ground_silver",
                 ceiling="ceiling_painted", lux=2.5, density=18, at=None,
                 axis="y", offset=(0, 0)):
    """Carve a wide valley chamber with a 3-plane vaulted painted sky ceiling."""
    if axis == "y":
        hw = (x1 - x0) * 0.5
        cx = (x0 + x1) * 0.5
        length = y1 - y0
        profile = [
            (-hw, z0),
            (-hw, z_eave),
            (-hw * 0.50, z_peak),
            (hw * 0.50, z_peak),
            (hw, z_eave),
            (hw, z0),
        ]
        with r.zone(name, at or (cx, (y0 + y1) * 0.5, (z0 + z_eave) * 0.5)):
            with r.at((cx, y0, 0)):
                r.section(profile, 0, length,
                          {"wall": wall, "floor": floor, "ceiling": ceiling},
                          lux=lux, density=density, offset=offset)
    else:
        hw = (y1 - y0) * 0.5
        cy = (y0 + y1) * 0.5
        length = x1 - x0
        profile = [
            (-hw, z0),
            (-hw, z_eave),
            (-hw * 0.50, z_peak),
            (hw * 0.50, z_peak),
            (hw, z_eave),
            (hw, z0),
        ]
        with r.zone(name, at or ((x0 + x1) * 0.5, cy, (z0 + z_eave) * 0.5)):
            with r.at((x0, cy, 0), -90):
                r.section(profile, 0, length,
                          {"wall": wall, "floor": floor, "ceiling": ceiling},
                          lux=lux, density=density, offset=offset)


def corner_trunk(r, corner, inward, z0, height, radius=1.05, mat="bark_sleeve",
                 crown=True, crown_w=5.2, crown_h=5.2, lux=3.2):
    """Half-embedded tapered corner trunk that erases a 90-degree wall corner in few faces."""
    ix, iy = inward
    norm = math.hypot(ix, iy) or 1.0
    ux, uy = ix / norm, iy / norm
    cx = corner[0] + ux * (radius * 0.12)
    cy = corner[1] + uy * (radius * 0.12)
    yaw = math.degrees(math.atan2(uy, ux))
    with r.at((cx, cy, z0), yaw), r.piece(origin=(0, 0, height * 0.5)):
        base = [(*p, 0.0) for p in ring((0, 0), radius * 1.18, 3, 0)]
        top = [(*p, height) for p in ring((radius * 0.35, 0), radius * 0.62, 3, 0)]
        r.hull(base + top, {"wall": mat, "ceiling": None, "floor": mat},
               density=20, lux=lux)
        if crown:
            panel_quad(r, (radius * 0.72, 0, height - crown_h * 0.35),
                       crown_w, crown_h, "tree_crown", yaw=90, flags=CLEAR | BOTH, lux=2.2)


def root_arch(r, a, b, z_spring, z_peak, width=0.34, mat="root", lux=2.4):
    """Two-segment overhead root rib spanning cleanly above headroom between wall points a and b."""
    mx = (a[0] + b[0]) * 0.5
    my = (a[1] + b[1]) * 0.5
    with r.piece(origin=(mx, my, (z_spring + z_peak) * 0.5)):
        r.beam((a[0], a[1], z_spring), (mx, my, z_peak), width, width, mat, lux=lux)
        r.beam((b[0], b[1], z_spring), (mx, my, z_peak), width, width, mat, lux=lux)


def mist_veil(r, center, w, h, yaw=0, lux=2.2):
    """Non-colliding ribbon of drifting woodland mist. Only for a gorge that nobody walks in: against
    a wall it is a scribble, and seen from inside its bands cover the whole picture."""
    with r.piece(origin=center):
        panel_quad(r, center, w, h, "wood_mist", yaw=yaw, flags=CLEAR | BOTH, lux=lux)


def lying_hand(r, wrist, yaw=0, scale=1.0, lux=2.6):
    """Sculpted fallen forearm and five splayed fingers resting on the forest floor."""
    with r.at(wrist, yaw), r.piece(origin=(3.2 * scale, 0, 0.9 * scale)):
        # Fallen forearm trunk (along +x) tapering toward the wrist.
        arm = (
            [(0.0, y * scale, z * scale) for y, z in ((-0.72, 0.0), (0.72, 0.0), (0.0, 1.18))] +
            [(4.1 * scale, y * scale, z * scale) for y, z in ((-0.46, 0.0), (0.46, 0.0), (0.0, 0.78))]
        )
        r.hull(arm, "bark_sleeve", density=22, lux=lux)
        # Broad upturned palm resting in the silver litter.
        palm = (
            [(3.9 * scale, y * scale, z * scale) for y, z in ((-0.52, 0.0), (0.52, 0.0), (0.0, 0.72))] +
            [(5.7 * scale, y * scale, z * scale) for y, z in ((-1.05, 0.0), (1.05, 0.0), (0.0, 0.88))]
        )
        r.hull(palm, "skin_wood", density=26, lux=lux)
        # Five crooked splayed fingers curling gently upward from the palm.
        fingers = [
            ((4.7, -0.78, 0.25), (6.3, -1.95, 1.45), 0.26),  # thumb
            ((5.5, -0.72, 0.30), (7.6, -1.35, 1.95), 0.24),  # index
            ((5.6, -0.10, 0.32), (8.0, -0.15, 2.20), 0.25),  # middle
            ((5.5,  0.52, 0.30), (7.5,  0.95, 1.85), 0.23),  # ring
            ((5.2,  0.95, 0.25), (6.7,  1.75, 1.40), 0.20),  # little
        ]
        for (ax, ay, az), (bx, by, bz), rad in fingers:
            base = [
                (ax * scale, (ay - rad) * scale, max(0.0, (az - rad * 0.5) * scale)),
                (ax * scale, (ay + rad) * scale, max(0.0, (az - rad * 0.5) * scale)),
                (ax * scale, ay * scale, (az + rad) * scale),
            ]
            tip = (bx * scale, by * scale, bz * scale)
            r.hull(base + [tip], "skin_wood", density=28, lux=lux)


def passage(r, a, b, w=3.2, h=4.0, name=None, door=-1,
            wall="bark_sleeve", floor="ground_silver", ceiling="root", lux=1.5, overlap=0.25):
    """Carve a level passage overlapping slightly into both rooms, with a full-section portal."""
    with r.run(a, b) as (length, rise):
        hw = w / 2
        lo = -overlap if abs(rise) < 1e-4 else 0.0
        hi = length + overlap if abs(rise) < 1e-4 else length
        r.section([(-hw, 0), (-hw, h), (hw, h), (hw, 0)], lo, hi,
                  {"wall": wall, "floor": floor, "ceiling": ceiling},
                  rise=rise, lux=lux)
        if name:
            r.portal([(x, length / 2, z + rise / 2)
                      for x, z in ((-hw, 0), (-hw, h), (hw, h), (hw, 0))],
                     name, door)


def stair_passage(r, a, b, w=3.4, h=4.2, steps=8, name=None, door=-1,
                  wall="bark_sleeve", floor="ground_silver", ceiling="root", lux=1.5):
    """Axis-aligned level box with wall-to-wall stairs: zero sloped BSP planes, zero seam holes."""
    with r.run(a, b) as (length, rise):
        hw = w / 2
        z_lo = min(0.0, rise)
        z_hi = max(0.0, rise) + h
        r.section([(-hw, z_lo), (-hw, z_hi), (hw, z_hi), (hw, z_lo)], -0.25, length + 0.25,
                  {"wall": wall, "floor": floor, "ceiling": ceiling}, lux=lux)
        r.stairs((0, 0.15, 0.0), (0, length - 0.15, rise), width=w, steps=steps, mat=floor)
        if name:
            r.portal([(x, length / 2, z)
                      for x, z in ((-hw, z_lo), (-hw, z_hi), (hw, z_hi), (hw, z_lo))],
                     name, door)


def barred_leaf(r, name, origin, lo, hi, mat="root", bar_mat="bark_sleeve", axis="x"):
    """A one-way shortcut door leaf with a flush visual cross-bar (single clean solid box)."""
    with r.piece(name, origin=origin, moves=True):
        r.block(lo, hi, mat, lux=1.5)
        x0, y0, z0 = lo
        x1, y1, z1 = hi
        zm = (z0 + z1) * 0.46
        if axis == "x":
            # Visual-only cross-bar & jamb strips on both faces (zero extra collision ledges!)
            for face_x in (x0 - 0.02, x1 + 0.02):
                r.poly([(face_x, y0 + 0.08, zm - 0.18), (face_x, y1 - 0.08, zm - 0.18),
                        (face_x, y1 - 0.08, zm + 0.18), (face_x, y0 + 0.08, zm + 0.18)],
                       bar_mat, BOTH, lux=1.5)
                for fy0, fy1 in ((y0 + 0.04, y0 + 0.28), (y1 - 0.28, y1 - 0.04)):
                    r.poly([(face_x, fy0, z0 + 0.04), (face_x, fy1, z0 + 0.04),
                            (face_x, fy1, z1 - 0.04), (face_x, fy0, z1 - 0.04)],
                           bar_mat, BOTH, lux=1.5)
        else:
            for face_y in (y0 - 0.02, y1 + 0.02):
                r.poly([(x0 + 0.08, face_y, zm - 0.18), (x1 - 0.08, face_y, zm - 0.18),
                        (x1 - 0.08, face_y, zm + 0.18), (x0 + 0.08, face_y, zm + 0.18)],
                       bar_mat, BOTH, lux=1.5)
                for fx0, fx1 in ((x0 + 0.04, x0 + 0.28), (x1 - 0.28, x1 - 0.04)):
                    r.poly([(fx0, face_y, z0 + 0.04), (fx1, face_y, z0 + 0.04),
                            (fx1, face_y, z1 - 0.04), (fx0, face_y, z1 - 0.04)],
                           bar_mat, BOTH, lux=1.5)


def hand_tree(r, at, height=8.2, radius=0.46, yaw=0, lean=0.0, lux=4.0, detail_level=1):
    """Keep the three-sided collision trunk. Cut palm and shoots from one sheet."""
    with r.at(at, yaw), r.piece(origin=(0, 0, height * .5)):
        wrist = height * .62
        if detail_level:
            base = [(*p, 0) for p in ring((0, 0), radius * 1.32, 3, 30)]
            top = [(*p, wrist) for p in ring((lean, 0), radius * .66, 3, 30)]
            r.hull(base + top, {"wall":"bark_sleeve", "ceiling":None, "floor":"bark_sleeve"},
                   density=21, lux=lux)
        else:
            # Slim, but one cannot walk through it either.
            base = [(*p, 0) for p in ring((0, 0), radius * .78, 3, 30)]
            top = [(*p, wrist) for p in ring((lean, 0), radius * .5, 3, 30)]
            r.hull(base + top, {"wall": "bark_sleeve", "ceiling": None, "floor": "bark_sleeve"},
                   density=14, lux=lux)
        # Mirror the cutout so the thumb points to a
        # different side on opposite banks of the path.
        width = radius * (9.2 if detail_level else 8.1)
        high = height * .55
        panel_quad(r, (lean, 0, wrist + high/2 - .2), width, high, "tree_crown",
                   yaw=90 if at[0] < 0 else -90, flags=CLEAR | BOTH, lux=2)


def moss_bank(r, at, rx=2.2, ry=1.5, h=0.04, lux=1.8):
    """Low glowing violet moss patch laid flush on silver forest ground (visual only, zero snag)."""
    x, y, z = at
    z_top = z + 0.03
    with r.piece(origin=(x, y, z_top)):
        r.poly([
            (x - rx * 0.85, y - ry * 0.55, z_top),
            (x - rx * 0.35, y - ry * 0.90, z_top),
            (x + rx * 0.45, y - ry * 0.80, z_top),
            (x + rx * 0.90, y - ry * 0.15, z_top),
            (x + rx * 0.70, y + ry * 0.75, z_top),
            (x - rx * 0.25, y + ry * 0.90, z_top),
            (x - rx * 0.85, y + ry * 0.45, z_top),
        ], "moss_violet", BOTH, lux=lux)


def crooked_fence(r, a, b, height=1.35, posts=6, seed=1):
    """A fence built by somebody who had only heard of fences: uneven posts and rails."""
    rng = np.random.default_rng(seed)
    with r.run(a, b) as (length, rise):
        with r.piece(origin=(0, length * 0.5, height * 0.5)):
            # One continuous invisible solid stops players cleanly without any gap between rails.
            r.beam((0, 0.15, height * 0.5), (0, length - 0.15, rise + height * 0.5),
                   0.18, height, dict.fromkeys(("wall", "floor", "ceiling")))
            ys = np.linspace(0.25, length - 0.25, posts)
            tops = []
            for y in ys:
                z0 = y * rise / length
                tx = rng.uniform(-0.14, 0.14)
                ty = rng.uniform(-0.12, 0.12)
                ph = height + rng.uniform(-0.16, 0.26)
                foot = (0, y, z0)
                tip = (tx, y + ty, z0 + ph)
                for delta in ((.075, .075, 0), (.075, -.075, 0)):
                    r.poly([np.subtract(foot, delta), np.subtract(tip, delta),
                            np.add(tip, delta), np.add(foot, delta)], "skin_wood", BOTH, lux=2)
                tops.append((tx, y + ty, z0 + ph))
            for frac in (0.42, 0.80):
                for p0, p1 in zip(tops, tops[1:]):
                    a0 = (p0[0] * frac, p0[1], p0[2] * frac)
                    a1 = (p1[0] * frac, p1[1], p1[2] * frac)
                    # A folded ribbon catches the light from the side and above.
                    for delta in ((0, 0, .055), (.05, 0, 0)):
                        r.poly([np.subtract(a0, delta), np.subtract(a1, delta),
                                np.add(a1, delta), np.add(a0, delta)], "bark_sleeve", BOTH, lux=2)


def panel_quad(r, center, w, h, mat, yaw=0, flags=0, lux=1.0):
    """Place a single full-span picture quad centered at center, facing -y (or rotated by yaw)."""
    hw, hh = w / 2, h / 2
    with r.at(center, yaw):
        r.poly([(-hw, 0, hh), (hw, 0, hh), (hw, 0, -hh), (-hw, 0, -hh)],
               mat, flags, lux=lux, density=(128.0 / w, 128.0 / h),
               offset=(64.0, 64.0))


def broken_sun_shell(r, center):
    """Half-sunk house-sized SHATTERED HOLLOW green crystal shell crowning the Clearing hilltop."""
    cx, cy, cz = center
    with r.piece("SunShell", origin=(cx, cy, cz + 2.6)):
        # Six curved broken shell wall plates forming an open shattered bowl (gap facing south!).
        # Angles in degrees around (cx, cy); 270 deg (-y, facing Overlook) is cracked open low!
        plates = [
            (22,  76, 4.9, 5.5, 4.4),   # NE tall curved shell wall
            (76, 128, 4.9, 5.6, 5.2),   # N highest broken crest
            (128, 178, 4.9, 5.4, 4.3),  # NW curved shell wall
            (178, 226, 4.8, 5.2, 3.0),  # W jagged mid rim
            (318, 382, 4.8, 5.3, 3.2),  # E jagged mid rim
            (226, 318, 4.7, 4.9, 1.35), # S broken low lip revealing the glowing hollow core!
        ]
        for a0, a1, r_in, r_out, h in plates:
            p0, p1 = math.radians(a0), math.radians(a1)
            r_top_in = r_in * 0.86
            r_top_out = r_out * 0.92
            pts = [
                (cx + math.cos(p0) * r_in,      cy + math.sin(p0) * r_in,      cz - 0.15),
                (cx + math.cos(p1) * r_in,      cy + math.sin(p1) * r_in,      cz - 0.15),
                (cx + math.cos(p0) * r_out,     cy + math.sin(p0) * r_out,     cz - 0.15),
                (cx + math.cos(p1) * r_out,     cy + math.sin(p1) * r_out,     cz - 0.15),
                (cx + math.cos(p0) * r_top_in,  cy + math.sin(p0) * r_top_in,  cz + h),
                (cx + math.cos(p1) * r_top_in,  cy + math.sin(p1) * r_top_in,  cz + h),
                (cx + math.cos(p0) * r_top_out, cy + math.sin(p0) * r_top_out, cz + h),
                (cx + math.cos(p1) * r_top_out, cy + math.sin(p1) * r_top_out, cz + h),
            ]
            r.hull(pts, "shell_lit", flags=GLOW, density=32, lux=2.0)

        # Glowing inner cracked crystal bed inside the hollow bowl!
        r.hull(
            [(*p, cz - 0.1) for p in ring((cx, cy), 3.6, 6, 30)] +
            [(*p, cz + 1.05) for p in ring((cx, cy), 2.4, 6, 0)],
            "crystal_green", flags=GLOW, lux=2.0,
        )

        # Five dramatic jagged crystal shards flaring out from the broken shell rim!
        shards = [
            ((cx - 4.4, cy + 0.8, cz + 2.4), (cx - 6.6, cy + 1.8, cz + 6.9), 0.78),
            ((cx + 4.3, cy + 1.1, cz + 2.5), (cx + 6.5, cy + 2.2, cz + 6.6), 0.76),
            ((cx + 0.7, cy + 4.4, cz + 3.4), (cx + 1.4, cy + 6.6, cz + 7.8), 0.84),
            ((cx - 2.4, cy + 4.0, cz + 3.2), (cx - 4.2, cy + 5.8, cz + 7.2), 0.74),
            ((cx + 3.4, cy - 2.8, cz + 1.4), (cx + 5.2, cy - 4.2, cz + 4.6), 0.64),
        ]
        for a, b, rad in shards:
            r.hull(
                [(*p, a[2]) for p in ring(a[:2], rad, 4, 20)] + [(b[0], b[1], b[2])],
                "crystal_green", flags=GLOW, lux=2.0,
            )

    # Hidden whole shell restored briefly when BEFORE is cast on the clearing!
    with r.piece("SunShell_whole", origin=(cx, cy, cz + 3.6), hidden=True):
        r.hull(
            [(*p, cz + 0.4) for p in ring((cx, cy), 4.6, 8)] +
            [(*p, cz + 5.4) for p in ring((cx, cy), 4.6, 8)] +
            [(cx, cy, cz + 7.0)],
            "sun_shell", flags=GLOW, lux=2.0,
        )


def painted_house_vista(r, cx, cy, cz):
    """Crooked child-drawn House on its own hill across the northern gorge (whole house in frame!)."""
    with r.piece("HouseVista", origin=(cx, cy, cz + 9.0)):
        # Slightly leaning rose-wallpapered walls (14 m wide x 11.2 m high).
        r.hull([
            (cx - 7.4, cy, cz),       (cx + 7.0, cy, cz),
            (cx + 7.8, cy, cz + 11.2), (cx - 6.8, cy, cz + 11.8),
            (cx - 7.4, cy + 6.0, cz), (cx + 7.0, cy + 6.0, cz),
            (cx + 7.8, cy + 6.0, cz + 11.2), (cx - 6.8, cy + 6.0, cz + 11.8),
        ], "paper_rose", lux=2.5)
        # Tall steep crooked child-drawn pitched roof!
        r.hull([
            (cx - 8.6, cy - 0.5, cz + 11.3), (cx + 8.8, cy - 0.5, cz + 10.9),
            (cx + 0.5, cy - 0.5, cz + 18.2),
            (cx - 8.6, cy + 6.5, cz + 11.3), (cx + 8.8, cy + 6.5, cz + 10.9),
            (cx + 0.5, cy + 6.5, cz + 18.2),
        ], "roof_slate", lux=2.5)
        # Crooked brick chimney + three curling painted smoke puffs!
        r.block((cx + 3.4, cy + 0.8, cz + 14.2), (cx + 5.2, cy + 2.6, cz + 19.2), "brick_old", lux=2.5)
        for sx, sz, sr in ((4.7, 19.9, 0.85), (5.8, 21.1, 1.05), (7.3, 22.1, 1.25)):
            r.block((cx + sx - sr, cy + 1.2, cz + sz - 0.5),
                    (cx + sx + sr, cy + 2.2, cz + sz + 0.5), "plaster_old", lux=2.5)
        # Red wooden door and two glowing warm golden windows!
        panel_quad(r, (cx - 0.2, cy - 0.08, cz + 2.7), 2.7, 5.2, "door_leaf", lux=2.0)
        panel_quad(r, (cx - 4.0, cy - 0.08, cz + 7.8), 2.6, 2.8, "window_warm", flags=GLOW, lux=2.0)
        panel_quad(r, (cx + 3.6, cy - 0.08, cz + 8.0), 2.6, 2.8, "window_warm", flags=GLOW, lux=2.0)
    r.lamp((cx - 4.0, cy - 2.6, cz + 7.8), HOUSE_WARM, 8)
    r.lamp((cx + 3.6, cy - 2.6, cz + 8.0), HOUSE_WARM, 8)
    r.lamp((cx - 4, cy - 4, cz + 14.5), (6.2, 3.7, 1.7), 17, style=DAY_STYLE)
    r.lamp((cx - .8, cy - 2.2, cz + 2.7), (1.3, .56, .17), 6)
    r.lamp((cx + 6, cy - 4, cz + 12), (1.4, 2.3, 6.1), 17, style=MOON_STYLE)


# ---------------------------------------------------------------------------
# Master excavation of all 20 cleanly portaled zones (compact fog-friendly scale!)
# ---------------------------------------------------------------------------

def _carve_all(r):
    """Carve all 20 zones with non-overlapping footprints and full-section portals."""
    # === CENTRAL VALLEY AXIS (x = -17..17, vaulted painted night sky z = 17..24 m!) ===
    # 1. Shaft_Gate (arrival from -74 m shaft landing, z = 7; vaulted stone-and-root threshold)
    vaulted_zone(r, "Shaft_Gate", -6, 6, -48, -36, 7, 11.2, 13.0,
                 wall="rock_rough", floor="slate_floor", ceiling="rock_rough", lux=2.0, density=48)
    passage(r, (0, -36, 7), (0, -34, 7), w=4.4, h=4.8, name="Entry_Arch")

    # 2. Overlook (y = -34..-22, z = 7, THE LOOK: 49 m to Sun Shell, painted sky wraps down!)
    vaulted_zone(r, "Overlook", -16, 16, -34, -22, 7, 17.5, 22.0,
                 wall="ceiling_painted", lux=3, density=42)
    r.portal([(-16, -22, 7), (16, -22, 7), (16, -22, 17.5), (8.0, -22, 22.0),
              (-8.0, -22, 22.0), (-16, -22, 17.5)], "Rim_Look")

    # 3. Watch_Hut (z = 0..4.6, pitched-roof timber shelter tucked into cliff beneath Overlook!)
    vaulted_zone(r, "Watch_Hut", -11, -2, -31, -23.5, 0, 3.2, 4.6,
                 wall="skin_wood", floor="planks", ceiling="timber", lux=1.6, density=56)
    passage(r, (-6.5, -23.5, 0), (-6.5, -22, 0), w=2.4, h=3.2, name="Watch_Door",
            wall="timber", floor="planks", ceiling="timber")

    # 4. Descent (x = -25..-18, y = -34..-15, wall-to-wall stair z = 7 -> 0 ending clear of Root_Loop!)
    passage(r, (-16, -28, 7), (-18, -28, 7), w=3.2, h=4.2, name="Rim_West")
    box_zone(r, "Descent", (-25, -34, 0), (-18, -15, 12),
             wall="rock_rough", floor="ground_silver", ceiling="root", lux=2.4, at=(-21.5, -24, 5))
    r.stairs((-21.5, -31.8, 7.0), (-21.5, -21.8, 0.0), width=7.0, steps=18, mat="ground_silver")
    passage(r, (-18, -17, 0), (-17, -17, 0), w=3.4, h=4.2, name="Edge_Entry")

    # A taller map scale lets the forest frieze span the entire wall.
    # The leaves in silver_litter are small enough for the same scale.
    # 5. Valley_Edge (x = -17..17, y = -22..-4, z = 0..23) — Fence, chalk drawings, intro trees!
    vaulted_zone(r, "Valley_Edge", -17, 17, -22, -4, 0, 18.0, 23.0,
                 wall="wood_distance", floor="silver_litter", lux=4.5, density=(8, 6))
    r.portal([(-17, -4, 0), (17, -4, 0), (17, -4, 18.0), (8.5, -4, 23.0),
              (-8.5, -4, 23.0), (-17, -4, 18.0)], "Hill_Foot")

    # 6. Hill_Slope (x = -17..17, y = -4..10, z = 0..24) — Smooth silver ramp + clean flanks!
    vaulted_zone(r, "Hill_Slope", -17, 17, -4, 10, 0, 19.0, 24.0,
                 wall="wood_distance", floor="silver_litter", lux=4.5, density=(8, 6), at=(0, 3, 13))
    # East flank: flush with y = -4.0 so zero narrow edge cracks!
    for y0, z0, z1 in ((-4.0, 0.0, 2.5), (1.5, 2.5, 5.0), (6.5, 5.0, 7.5)):
        r.box((3.6, y0, z0), (17, 10, z1),
              {"wall": "root", "floor": "ground_silver", "ceiling": "root"},
              op="add", lux=3.5)
    # West flank: split cleanly around Under_Stair mouth (x = -13.6..-10.4, y = -4.0..3.0, z <= 3.6)!
    # Outer west (-17..-13.6) and inner west (-10.4..-3.6) run flush from y = -4.0;
    # the solid rock bridge over x = -13.6..-10.4 starts cleanly at z = 4.0 (y = 1.5) -> z = 5.0 -> 7.5!
    for sx0, sx1 in ((-17, -13.6), (-10.4, -3.6)):
        for y0, z0, z1 in ((-4.0, 0.0, 2.5), (1.5, 2.5, 5.0), (6.5, 5.0, 7.5)):
            r.box((sx0, y0, z0), (sx1, 10, z1),
                  {"wall": "root", "floor": "ground_silver", "ceiling": "root"},
                  op="add", lux=3.5)
    r.box((-13.6, 3.0, 0.0), (-10.4, 10, 5.0),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=3.5)
    r.box((-13.6, 6.5, 5.0), (-10.4, 10, 7.5),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=3.5)
    # Smooth central silver-earth hillside ramp climbing z = 0 -> 7.5 over 14 m.
    r.hull([
        (-3.6, -4.0, 0.0), (3.6, -4.0, 0.0),
        (-3.6, 10.0, 0.0), (3.6, 10.0, 0.0),
        (-3.6, 10.0, 7.5), (3.6, 10.0, 7.5),
    ], "ground_silver", op="add", lux=3.5)
    r.portal([(-17, 10, 7.5), (17, 10, 7.5), (17, 10, 19.0), (8.5, 10, 24.0),
              (-8.5, 10, 24.0), (-17, 10, 19.0)], "Clearing_Rim")

    # 7. Clearing_Bed (x = -25..-18, y = 2..10, z = 7.5..12.2 — cupped root sanctuary below Clearing!)
    passage(r, (-17, 8.2, 7.5), (-18, 8.2, 7.5), w=2.6, h=3.6, name="PreBoss_Arch")
    vaulted_zone(r, "Clearing_Bed", -25, -18, 2, 10, 7.5, 10.6, 12.2,
                 wall="rock_rough", floor="ground_silver", ceiling="root", lux=1.8, density=48)

    # 8. Clearing (x = -17..17, y = 10..34, z = 7.5..26) — Hilltop Arena with Broken Sun Shell!
    vaulted_zone(r, "Clearing", -17, 17, 10, 34, 7.5, 21.0, 26.0,
                 wall="wood_distance", floor="silver_litter", lux=4.5, density=(8, 6), at=(0, 22, 15))

    # === WEST WING: BACKWARD L-BEND ENTRY, MOON GROVE, SHRINE, MOON POND, LOOP 1 ===
    # 9a. West_Entry: outer portal SOUTH of inner portal so NW sightlines from Overlook hit rock!
    passage(r, (-17, -6.0, 0), (-19, -6.0, 0), w=3.2, h=4.6, name="West_Gate")
    box_zone(r, "West_Entry", (-25, -13, 0), (-19, -4, 5.2),
             wall="root", floor="ground_silver", ceiling="root", lux=2.0)
    passage(r, (-25, -11.0, 0), (-27, -11.0, 0), w=3.2, h=4.6, name="Grove_Mouth")
    # 9b. Moon_Grove (x = -54..-27, y = -22..6, z = 0..16.5 — vaulted twilight woods & the Lying Hand)
    vaulted_zone(r, "Moon_Grove", -54, -27, -22, 6, 0, 12.5, 16.5,
                 wall="wood_distance", floor="silver_litter", ceiling="ceiling_painted",
                 lux=4.0, density=(8, 8))

    # Loop 1 shortcut: Root_Loop from south-east Moon_Grove back into Descent!
    passage(r, (-27, -20, 0), (-25, -20, 0), w=2.8, h=3.6, name="Root_Loop", door=1,
            wall="root", floor="ground_silver", ceiling="root")

    # 10. Moon_Shrine (x = -58..-38, y = 10..22, z = 1.5..14.8 — cupped root-hand shrine for Spike 2)
    stair_passage(r, (-46, 6, 0), (-46, 10, 1.5), w=3.8, h=4.8, steps=6, name="Shrine_Arch")
    vaulted_zone(r, "Moon_Shrine", -58, -38, 10, 22, 1.5, 11.2, 14.8,
                 wall="wood_distance", floor="silver_litter", ceiling="ceiling_painted",
                 lux=3.5, density=(8, 8), axis="x", offset=(0, 12))

    # 11. Pond_Pass (x = -36..-28, y = 16..26, z = 0..8)
    passage(r, (-38, 18, 1.5), (-36, 18, 1.5), w=3.2, h=4.2, name="Pond_Bend")
    box_zone(r, "Pond_Pass", (-36, 16, 0), (-28, 26, 8),
             wall="root", floor="ground_silver", ceiling="root", lux=1.8, at=(-32, 21, 3))
    r.stairs((-32, 18, 1.5), (-32, 24.5, 0.0), width=8.0, steps=6, mat="ground_silver")
    passage(r, (-32, 26, 0), (-32, 29, 0), w=4.2, h=5.2, name="Pond_Entry")

    # 12. Moon_Pond (x = -52..-25, y = 29..52, z = 0..18.2 — painted far bank, reflection moon, Bed_Pond!)
    vaulted_zone(r, "Moon_Pond", -52, -25, 29, 52, 0, 13.5, 18.2,
                 wall="wood_distance", floor="silver_litter", ceiling="ceiling_painted",
                 lux=4.2, density=(8, 7), at=(-38, 40, 8))
    r.pool((-47, 33, -1.2), (-29, 48, 0.0), steps=3)
    r.box((-41, 38, -1.2), (-35, 43, 0.35),
          {"wall": "rock_rough", "floor": "ground_silver", "ceiling": "ground_silver"},
          op="add", lux=1.8)
    r.box((-39.4, 34.0, -1.2), (-36.6, 37.2, 0.15),
          {"wall": "rock_rough", "floor": "ground_silver", "ceiling": "ground_silver"},
          op="add", lux=1.8)
    r.block((-42, 49.0, 4.7), (-34, 51.8, 5.2), "ground_silver", lux=1.8)

    # 13. Hill_West (x = -23..-18, y = 16..34, z = 0..13 — wall-to-wall stairs + solid top landing!)
    passage(r, (-25, 31.5, 0), (-23, 31.5, 0), w=3.2, h=4.2, name="Pond_Climb")
    box_zone(r, "Hill_West", (-23, 16, 0), (-18, 34, 13),
             wall="root", floor="ground_silver", ceiling="root", lux=1.8, at=(-20.5, 25, 6))
    r.box((-23, 16.0, 0.0), (-18, 20.5, 7.5),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=1.8)
    r.stairs((-20.5, 30.2, 0.0), (-20.5, 20.5, 7.5), width=5.0, steps=22, mat="ground_silver")
    passage(r, (-18, 19, 7.5), (-17, 19, 7.5), w=3.4, h=4.2, name="Clearing_West", door=3)

    # === EAST WING: BACKWARD L-BEND ENTRY, SEED HOLLOW, SWING GLADE, CANOPY LOOP 2, HEDGE MAZE ===
    # 14a. East_Entry: outer portal SOUTH of inner portal so NE sightlines from Overlook hit rock!
    passage(r, (17, -11.0, 0), (19, -11.0, 0), w=3.2, h=4.6, name="East_Gate")
    box_zone(r, "East_Entry", (19, -20, 0), (24, -9, 5.0),
             wall="root", floor="ground_silver", ceiling="root", lux=2.0)
    passage(r, (24, -17.5, 0), (26, -17.5, 0), w=3.2, h=4.6, name="Hollow_Mouth")
    # 14b. Seed_Hollow (x = 26..54, y = -26..0, z = 0..16.5 — vaulted nursery hollow & Spike 1!)
    vaulted_zone(r, "Seed_Hollow", 26, 54, -26, 0, 0, 12.5, 16.5,
                 wall="wood_distance", floor="silver_litter", ceiling="ceiling_painted",
                 lux=4.0, density=(8, 8))
    r.box((35, -24, -2.4), (41, -4, 0.0),
          {"wall": "root", "floor": "moss_violet", "ceiling": "root"}, lux=2.0)
    r.stairs((36.2, -23.0, -2.4), (36.2, -18.0, 0.0), width=2.4, steps=8, mat="root")
    r.box((46, -22, 0.0), (54, -2, 4.2),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=2.0)
    r.box((43.6, -13.0, 0.0), (46.2, -10.0, 4.2),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=2.0)
    r.stairs((44.9, -22.5, 0.0), (44.9, -13.0, 4.2), width=2.6, steps=14, mat="root")

    # 15. Swing_Glade (x = 28..58, y = 8..34, z = 2..20.8 — vaulted glade, Swing Tree, Bed_Swing, Spike 5!)
    stair_passage(r, (40, 0, 0), (40, 8, 2.0), w=4.0, h=5.0, steps=8, name="Swing_Pass")
    vaulted_zone(r, "Swing_Glade", 28, 58, 8, 34, 2, 15.5, 20.8,
                 wall="wood_distance", floor="silver_litter", ceiling="ceiling_painted",
                 lux=4.2, density=(8, 7), offset=(0, 14))
    r.box((48, 22, 2.0), (58, 34, 6.2),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=2.0)
    r.box((45.6, 29.0, 2.0), (48.2, 32.0, 6.2),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=2.0)
    # Solid sloped root ramp climbing cleanly up to the high bough shelf (no gap underneath!).
    r.hull([
        (45.6, 19.5, 2.0), (48.2, 19.5, 2.0),
        (45.6, 29.0, 2.0), (48.2, 29.0, 2.0),
        (45.6, 29.0, 6.2), (48.2, 29.0, 6.2),
    ], "root", op="add", lux=2.0)

    # 16. Canopy_Walk (Loop 2: z = 7 high twilight bough-walk returning from Swing_Glade to Overlook!)
    # Flush against x = 28.0 wall (x = 28.0..31.6), ending at y = 19.5 cleanly south of Swing_West!
    r.box((28.0, 8.0, 2.0), (31.6, 12.0, 7.0),
          {"wall": "bark_sleeve", "floor": "skin_wood", "ceiling": "skin_wood"}, op="add", lux=2.0)
    r.stairs((29.8, 19.5, 2.0), (29.8, 12.0, 7.0), width=3.6, steps=16, mat="skin_wood")
    passage(r, (28, 10, 7), (23, 10, 7), w=3.0, h=4.2, name="Canopy_Start",
            wall="bark_sleeve", floor="skin_wood", ceiling="ceiling_painted")
    vaulted_zone(r, "Canopy_Walk", 19, 23, -32, 12, 7, 11.8, 14.4,
                 wall="wood_distance", floor="skin_wood", ceiling="ceiling_painted",
                 lux=3.5, density=(8, 10), offset=(0, 70))
    passage(r, (19, -29, 7), (16, -29, 7), w=3.2, h=4.2, name="Canopy_Return", door=2,
            wall="bark_sleeve", floor="skin_wood", ceiling="ceiling_painted")

    # 17. Hill_East (x = 19..26, y = 19..34, z = 2..13 — flat entry landing y = 19..23.8, stairs 23.8..30, top 30..34!)
    passage(r, (28, 22, 2), (26, 22, 2), w=3.4, h=4.2, name="Swing_West")
    box_zone(r, "Hill_East", (19, 19, 2), (26, 34, 13),
             wall="root", floor="ground_silver", ceiling="root", lux=1.8, at=(22.5, 24, 7))
    r.box((19, 30.0, 2.0), (26, 34.0, 7.5),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=1.8)
    r.stairs((22.5, 23.8, 2.0), (22.5, 30.0, 7.5), width=7.0, steps=18, mat="ground_silver")
    passage(r, (19, 31.8, 7.5), (17, 31.8, 7.5), w=3.4, h=4.2, name="Clearing_East")

    # 18. Hedge_Maze (x = 24..54, y = 38..62, z = 0..14.5 — sky-open painted hedge maze, Spike 4!)
    stair_passage(r, (40, 34, 2), (40, 38, 0), w=3.4, h=4.4, steps=8, name="Maze_Entry")
    vaulted_zone(r, "Hedge_Maze", 24, 54, 38, 62, 0, 10.5, 14.5,
                 wall="wood_distance", floor="silver_litter", ceiling="ceiling_painted",
                 lux=4.0, density=(8, 8), axis="x")
    for lo, hi in (
        ((30.0, 38.0, 0), (31.5, 52.0, 4.0)),
        ((36.0, 46.0, 0), (37.5, 59.0, 4.0)),
        ((42.0, 41.0, 0), (43.5, 54.0, 4.0)),
        ((48.0, 44.0, 0), (49.5, 59.0, 4.0)),
        ((31.5, 50.5, 0), (36.0, 52.0, 4.0)),
        ((43.5, 48.0, 0), (48.0, 49.5, 4.0)),
        ((24.0, 46.0, 0), (27.4, 47.5, 4.0)),
    ):
        r.box(lo, hi, {"wall": "bark_sleeve", "floor": "moss_violet", "ceiling": "moss_violet"},
              op="add", lux=2.0)

    # === UNDER-HILL ROOT VAULT (Loop 3: 100% axis-aligned floor + stairs, zero seam holes!) ===
    # 19. Under_Vault (x = -15..11, y = 6..42, z = -3.5..2.5 — flat rock-solid floor at y = 6..42!)
    box_zone(r, "Under_Vault", (-15, 6, -3.5), (11, 42, 2.5),
             wall="rock_rough", floor="slate_floor", ceiling="root", lux=1.8)
    stair_passage(r, (-25, 39.5, 0), (-15, 39.5, -3.5), w=3.2, h=4.0, steps=14, name="Vault_West",
                  wall="root", floor="slate_floor", ceiling="root")
    # Flat doorway passage at z = -3.5 (y = 6 -> 3) holding UnderGateLeaf, then axis-aligned stairs!
    passage(r, (-12, 6, -3.5), (-12, 3, -3.5), w=3.2, h=3.8, name="Under_Hill", door=4,
            wall="root", floor="slate_floor", ceiling="root")
    # Stair pocket flush at y = -4.0 and y = 3.0 (Under_Hill already overlaps south to 2.75 at z <= 0.3!)
    r.box((-13.6, -4.0, -3.5), (-10.4, 3.0, 3.8),
          {"wall": "root", "floor": "slate_floor", "ceiling": "root"}, lux=1.5)
    r.stairs((-12.0, 2.8, -3.5), (-12.0, -3.95, 0.0), width=3.2, steps=14, mat="slate_floor")

    # === NORTH: DAY GATE, DAY PATH, AND CROOKED HOUSE VISTA ===
    # 20. Day_Path (x = -18..18, y = 38..64, z = 7.5..31)
    passage(r, (0, 34, 7.5), (0, 38, 7.5), w=4.2, h=4.8, name="Day_Gate", door=5)
    vaulted_zone(r, "Day_Path", -18, 18, 38, 64, 7.5, 25.0, 31.0,
                 wall="wood_distance", floor="silver_litter", lux=4.5, density=(8, 6), at=(0, 44, 15))
    r.box((-18, 46, 1.0), (18, 64, 7.5),
          {"wall": "rock_rough", "floor": "moss_violet", "ceiling": "root"}, lux=2.8)
    r.box((-18, 54, 1.0), (18, 64, 7.5),
          {"wall": "root", "floor": "ground_silver", "ceiling": "root"}, op="add", lux=2.8)
    r.bridge((0, 45.8, 7.5), (0, 54.2, 7.5), width=3.4, mat="ground_silver", rails=False)


# ---------------------------------------------------------------------------
# Sculptural dressing & high-contrast Night vs Day lighting
# ---------------------------------------------------------------------------

def wood_backdrop(r):
    """Paint a second tree line and the moon above the rear gate."""
    with r.piece("Moonrise", origin=(0, 33.9, 19.4)):
        panel_quad(r, (0, 33.9, 19.4), 34, 13, "wood_moon", lux=1.4)
    for side in (-1, 1):
        for y, z in ((-12, 9), (2, 12), (17, 14), (28, 16)):
            r.lamp((side*14, y, z), (2, 7, 11), 11, style=MOON_STYLE,
                   spot=((side, 0, .5), 38, 78))
            r.lamp((side*14, y, z), (11, 6, 1.5), 12, style=DAY_STYLE,
                   spot=((side, 0, .5), 38, 78))
    with r.piece(origin=(0, -33.9, 16)):
        panel_quad(r, (0, -33.9, 16.85), 32, 9.8, "wood_distance", yaw=180, lux=2)
    for x in (-10, 0, 10):
        r.lamp((x, -31, 15), (4, 8, 12), 9, style=MOON_STYLE, spot=((0, -1, .45), 28, 70))
        r.lamp((x, -31, 15), (9, 5, 1.8), 9, style=DAY_STYLE, spot=((0, -1, .45), 28, 70))
        r.lamp((x, 31, 18), (17, 25, 36), 13, style=MOON_STYLE)
        r.lamp((x, 30, 18), (24, 17, 8), 14, style=DAY_STYLE)
    # A low drift of mist covers the roots but leaves the way clear.
    for side in (-1, 1):
        for y, z in ((-4.5, 2.7), (5.7, 7.6)):
            at = (side * 9.9, y, z)
            with r.piece(origin=at):
                panel_quad(r, at, 13.8, 2.2, "wood_mist", flags=CLEAR | BOTH, lux=2)
        r.lamp((side*8, -1.8, 5), (3, 7, 10), 9, style=MOON_STYLE)
        r.lamp((side*9, 6, 8), (2, 7, 12), 10, style=MOON_STYLE)
        r.lamp((side*6, 12, 11), (3, 7, 13), 12, style=MOON_STYLE)
        r.lamp((side*5, -16, 12), (.8, 3, 4.5), 9, style=MOON_STYLE)
        # Seen from the hill, these make a line across the top of the cliff.
        r.lamp((side*6, -19, 7.6), (1.6, 4.7, 7.4), 8, style=MOON_STYLE,
               spot=((0, -1, -.6), 19, 58))
        r.lamp((side*6, -19, 7.6), (5.2, 3.3, .88), 8, style=DAY_STYLE,
               spot=((0, -1, -.6), 19, 58))
    # Light from the west brushes the fence.
    r.lamp((-3, -27, 10.8), (.8, 1.6, 3), 8, style=MOON_STYLE,
           spot=((0, 1, -.25), 12, 29))
    # Raking light catches the risers and leaves the trunk bases dark.
    for x, y, z in ((3, -9, 5), (-2.8, 2, 5.7), (3, 7, 9.8)):
        r.lamp((x, y, z), (11, 17, 18), 10, style=MOON_STYLE,
               spot=((-x, 1, -3), 12, 29))
        r.lamp((x, y, z), (15, 9, 2), 9, style=DAY_STYLE,
               spot=((-x, 1, -3), 12, 29))


def _decorate_valley_and_clearing(r):
    """Build THE LOOK: Overlook rim, crooked Fence, Hill of Hands, and Clearing Sun Shell."""
    # --- Shaft_Gate & Arrival Bed alcove ---
    # Creeping corner roots & overhead ribs frame the transition from stone shaft to the Wood.
    for cx, cy, ix, iy in ((-5.9, -36.1, 1, -1), (5.9, -36.1, -1, -1),
                         (-5.9, -47.9, 1, 1),  (5.9, -47.9, -1, 1)):
        corner_trunk(r, (cx, cy), (ix, iy), 7.0, 4.6, radius=0.82, mat="root", crown=False, lux=2.2)
    for ry in (-45.0, -41.5, -38.0):
        root_arch(r, (-5.8, ry), (5.8, ry), 10.6, 12.6, width=0.28, mat="root", lux=2.2)
    # Crooked root lintel framing Entry_Arch from inside Shaft_Gate (clear of the 4.4 m opening!).
    with r.piece(origin=(0, -36.3, 12.0)):
        r.beam((-2.7, -36.2, 11.9), (2.7, -36.2, 12.1), 0.34, 0.34, "bark_sleeve", lux=2.0)
        r.beam((-2.4, -36.2, 7.0), (-2.6, -36.2, 11.9), 0.32, 0.32, "root", lux=2.0)
        r.beam((2.4, -36.2, 7.0), (2.6, -36.2, 12.0), 0.32, 0.32, "root", lux=2.0)
    # Framed exit back to the mine shaft on the south wall so turning around reads clearly.
    with r.piece(origin=(0, -47.9, 9.0)):
        panel_quad(r, (0, -47.94, 9.0), 2.8, 3.8, "door_mine", yaw=180, lux=1.8)
        r.beam((-1.55, -47.9, 7.0), (-1.55, -47.9, 10.95), 0.24, 0.24, "timber", lux=1.8)
        r.beam((1.55, -47.9, 7.0), (1.55, -47.9, 10.95), 0.24, 0.24, "timber", lux=1.8)
        r.beam((-1.7, -47.9, 10.95), (1.7, -47.9, 10.95), 0.28, 0.28, "timber", lux=1.8)
    moss_bank(r, (3.8, -38.0, 7.0), 1.4, 1.1)
    moss_bank(r, (-4.1, -38.2, 7.0), 1.1, 0.9)
    drift(r, (0.0, -37.6, 7.0), 3.6, 22)
    r.lamp((0.0, -42.0, 11.2), WARM_BED, 12, name="ArrivalLamp", style="own")
    r.lamp((0.0, -46.2, 9.6), (0.9, 1.5, 2.4), 7)
    r.lamp((3.8, -38.0, 8.2), MOSS_GLOW, 5)
    r.lamp((0, -36.6, 10.4), (1.3, 2.7, 6.2), 11, style=MOON_STYLE)
    r.lamp((0, -36.6, 10.4), DAY_SUN, 13, style=DAY_STYLE)

    # At the overlook keep the centre of the frame clear for the moon.
    crooked_fence(r, (-15.5, -22.4, 7.0), (15.5, -22.4, 7.0), height=0.95, posts=9, seed=11)
    wood_backdrop(r)
    # Two near paper silhouettes frame the stage without narrowing the path.
    for side in (-1, 1):
        hand_tree(r, (side*8.2, -19.6, 0), 12.6 + .28*side, .66,
                  yaw=90 + side*17, lean=.8, detail_level=0)
    # Both framing trunks stand on the overlook itself.
    hand_tree(r, (-12.5, -24.5, 7.0), height=8.6, radius=0.52, yaw=76, lean=0.32, detail_level=1)
    hand_tree(r, (12.5, -24.5, 7.0), height=8.4, radius=0.50, yaw=106, lean=0.30, detail_level=1)
    # Leading violet moss trail pointing west toward the Descent stair arch (Rim_West)!
    moss_bank(r, (-8.5, -26.5, 7.0), 2.4, 1.6)
    moss_bank(r, (-13.5, -28.0, 7.0), 1.8, 1.2)
    moss_bank(r, (8.5, -27.5, 7.0), 2.2, 1.5)
    r.lamp((-8.5, -26.5, 8.4), MOSS_GLOW, 4.5)
    r.lamp((-15.0, -28.0, 9.6), POND_TEAL, 10)   # silver-teal spill inviting down Descent stair!
    r.lamp((8.5, -27.5, 8.4), MOSS_GLOW, 4.5)
    # Vaulted ceiling & balcony lights (Night cobalt vs Day golden sun!)
    r.lamp((0, -27, 18.8), MOON_SKY, 7, style=MOON_STYLE, size=1.4)
    r.lamp((0, -26, 12.2), (.08, .1, .15), 5, style=MOON_STYLE)
    r.lamp((0, -27, 18.8), DAY_SKY, 12, style=DAY_STYLE, size=1.4)
    r.lamp((0, -26, 12.2), (.86, .52, .22), 7, style=DAY_STYLE)

    # --- Watch_Hut (cozy crooked timber shelter under cliff -> Bed_Fence) ---
    # Corner timber posts & rafters turn the box into a tender child-described hut.
    for cx, cy, ix, iy in ((-10.9, -30.9, 1, 1), (-2.1, -30.9, -1, 1),
                         (-10.9, -23.6, 1, -1), (-2.1, -23.6, -1, -1)):
        corner_trunk(r, (cx, cy), (ix, iy), 0.0, 3.3, radius=0.45, mat="bark_sleeve", crown=False, lux=1.8)
    for ry in (-29.4, -27.2, -25.0):
        root_arch(r, (-10.8, ry), (-2.2, ry), 3.0, 4.35, width=0.20, mat="timber", lux=1.8)
    # A small shuttered window drawn on the solid south wall (facing rock, tender and slightly wrong).
    with r.piece(origin=(-6.5, -30.9, 1.9)):
        panel_quad(r, (-6.5, -30.92, 1.95), 1.55, 1.55, "window_dark", yaw=180, lux=1.6)
        r.block((-7.4, -30.96, 1.08), (-5.6, -30.72, 1.22), "timber", lux=1.6)
    # Low hearth-shelf in the SW corner behind Bed_Fence.
    r.block((-10.8, -30.8, 0.0), (-8.4, -29.9, 0.85), "timber", lux=1.5)
    drift(r, (-6.5, -24.4, 0.0), 2.4, 40)
    r.lamp((-6.5, -27.0, 3.2), WARM_BED, 11, name="HutLamp", style="own")
    r.lamp((-6.5, -23.9, 2.3), (0.9, 2.2, 5.2), 6, style=MOON_STYLE)
    r.lamp((-6.5, -23.9, 2.3), (5.8, 3.6, 1.1), 7, style=DAY_STYLE)

    # A little silver along the descent to the left.
    r.lamp((-5, -23, 9), (.32, .74, 1.2), 5)
    r.lamp((-20.6, -19.2, 3.2), (1.25, 4.17, 5.94), 8)
    # --- Descent stair (roots arching overhead, breaking top & bottom corners) ---
    for cx, cy, ix, iy, cz, ch in (
        (-24.8, -33.8, 1, 1, 7.0, 4.8), (-18.2, -33.8, -1, 1, 7.0, 4.8),
        (-24.8, -15.2, 1, -1, 0.0, 8.8), (-18.2, -15.2, -1, -1, 0.0, 6.2),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), cz, ch, radius=0.72, mat="root", crown=False, lux=2.4)
    for ry, zs, zp in ((-31.0, 10.6, 11.7), (-27.0, 8.8, 10.8), (-23.0, 6.8, 9.2), (-18.8, 4.8, 7.4)):
        root_arch(r, (-24.8, ry), (-18.2, ry), zs, zp, width=0.28, mat="root", lux=2.4)
    moss_bank(r, (-23.4, -17.0, 0.0), 1.2, 1.2)
    drift(r, (-21.5, -17.2, 0.0), 3.2, 115)
    for y, z in ((-28, 9.0), (-23, 5.8), (-18, 2.8)):
        r.lamp((-21.5, y, z), MOSS_GLOW if y == -23 else MOON_FILL, 12,
               style=0 if y == -23 else MOON_STYLE)
        r.lamp((-21.5, y, z), DAY_CANOPY, 14, style=DAY_STYLE)
    r.lamp((-21.5, -31.8, 9.8), (1.2, 2.8, 5.4), 10, style=MOON_STYLE)
    r.lamp((-21.5, -31.8, 9.8), (6.5, 4.4, 1.4), 11, style=DAY_STYLE)
    r.lamp((-19.0, -17.0, 2.2), (2.4, 1.1, 0.35), 7)   # warm invitation toward Watch_Hut & Valley_Edge

    # --- Valley_Edge (y = -22..-4, z = 0): The Fence, chalk drawings, and first trees ---
    crooked_fence(r, (-16.2, -14.2, 0.0), (-2.6, -13.8, 0.0), height=1.52, posts=6, seed=21)
    crooked_fence(r, (2.6, -13.8, 0.0), (16.2, -14.4, 0.0), height=1.52, posts=6, seed=22)
    # Two knee-height rock slabs on the INSIDE (north face!) of the Fence holding chalk_07 & chalk_04!
    with r.piece("FenceDrawings", origin=(0, -13.4, 0.7)):
        r.block((-9.8, -14.0, 0.0), (-7.8, -13.7, 1.35), "rock_rough", lux=0.8)
        panel_quad(r, (-8.8, -13.65, 0.68), 1.5, 1.15, "chalk_07", yaw=180, lux=0.8)
        r.block((7.8, -14.0, 0.0), (9.8, -13.7, 1.35), "rock_rough", lux=0.8)
        panel_quad(r, (8.8, -13.65, 0.68), 1.5, 1.15, "chalk_04", yaw=180, lux=0.8)
    moss_bank(r, (-8.8, -11.6, 0.0), 1.7, 1.1, 0.14)
    moss_bank(r, (8.8, -11.6, 0.0), 1.7, 1.1, 0.14)
    moss_bank(r, (0.0, -18.5, 0.0), 2.5, 1.6, 0.14)
    r.lamp((-8.8, -11.6, 1.5), MOSS_GLOW, 10)
    r.lamp((8.8, -11.6, 1.5), MOSS_GLOW, 10)
    r.lamp((0.0, -18.5, 1.6), MOSS_GLOW, 8)
    r.lamp((-5.8, -21.6, 2.1), (1.7, .69, .18), 6)
    r.lamp((9, -6, 4), (1.53, 3.3, 4.66), 9)

    # Sculpted 3D foreground/midground hand-trees with open palms facing the valley (yaw ~70..112)!
    edge_trees = [
        (-13.6, -18.5, 0.0, 10.4, 0.50, 74,  0.30),
        (13.6,  -18.0, 0.0, 10.0, 0.48, 108, 0.28),
        (-11.2, -10.5, 0.0, 9.8,  0.48, 84,  0.32),
        (11.4,  -10.0, 0.0, 10.2, 0.50, 98,  0.34),
        (-7.6,   -6.2, 0.0, 9.0,  0.45, 72,  0.22),
        (7.8,    -5.8, 0.0, 9.4,  0.46, 112, 0.24),
    ]
    for tx, ty, tz, th, tr, tyaw, tl in edge_trees:
        hand_tree(r, (tx, ty, tz), height=th, radius=tr, yaw=tyaw, lean=tl, detail_level=1)

    # Strong vaulted sky wash + mid-altitude moonlight vs golden daylight!
    r.lamp((0, -13, 19.6), (1.2, 2.4, 4), 17, style=MOON_STYLE, size=1.6)
    r.lamp((-5, -12, 9.0), MOON_FILL, 10, style=MOON_STYLE)
    r.lamp((6, -8, 9.5), MOON_FILL, 20, style=MOON_STYLE)
    r.lamp((0, -13, 19.6), DAY_SKY, 19, style=DAY_STYLE, size=1.6)
    r.lamp((0, -12, 9.5), DAY_SUN, 19, style=DAY_STYLE)
    r.lamp((-8, -16, 6.5), DAY_CANOPY, 22, style=DAY_STYLE)

    # Hill_Slope rises from the foot of the ramp to the clearing.
    # Keep the solid trunks on all three terraces.
    slope_3d = [
        (-13.0, -1.8, 2.5, 9.8,  0.48, 78),  (13.0, -1.5, 2.5, 9.6,  0.48, 104),
        (-7.8,   0.4, 2.5, 9.2,  0.46, 94),  (8.0,   0.6, 2.5, 9.4,  0.46, 86),
        (-13.4,  3.8, 5.0, 10.2, 0.50, 72),  (13.4,  4.0, 5.0, 10.0, 0.50, 110),
        (-7.6,   5.2, 5.0, 9.4,  0.46, 88),  (7.8,   5.4, 5.0, 9.6,  0.48, 96),
        (-12.2,  8.4, 7.5, 10.2, 0.52, 82),  (12.4,  8.6, 7.5, 10.4, 0.52, 102),
    ]
    for tx, ty, tz, th, tr, tyaw in slope_3d:
        hand_tree(r, (tx, ty, tz), height=th, radius=tr, yaw=tyaw, lean=0.22, detail_level=1)

    # A few thin saplings break the gaps between the knuckles.
    for side in (-1, 1):
        for k, (tx_off, ty, tz, th) in enumerate((
            (10.5, -2.2, 2.5, 8.6), (14.8, 5.8, 5.0, 11.3),
        )):
            hand_tree(r, (side * tx_off, ty, tz), height=th, radius=0.52,
                      yaw=90 + side * (8 + (k % 3) * 9), lean=0.14, detail_level=0)

    moss_bank(r, (-5.2, 3.4, 5.0), 1.8, 1.2, 0.14)
    moss_bank(r, (5.2, 5.4, 5.0), 1.8, 1.2, 0.14)
    r.lamp((-5.2, 3.4, 6.2), MOSS_GLOW, 6)
    r.lamp((5.2, 5.4, 6.2), MOSS_GLOW, 6)
    # Bright cobalt sky dome + hill beam (Night) vs golden sun (Day)!
    r.lamp((0, 3, 20.8), (1.2, 2.4, 4), 17, style=MOON_STYLE, size=1.6)
    # Broken silver bars on the climb separate each terrace from the road.
    r.lamp((-4, 1, 11.8), MOON_BEAM, 22, style=MOON_STYLE, spot=((1, .4, -1), 14, 34))
    r.lamp((2.8, 7.8, 10), (3.42, 9.38, 10.84), 14, spot=((-1, 0, -1), 16, 44))
    r.lamp((-2.9, -6, 4.2), (4.42, 9.67, 11.76), 17, spot=((1, 0, -1), 19, 46))
    r.lamp((0, 3, 20.8), DAY_SKY, 19, style=DAY_STYLE, size=1.6)
    r.lamp((0, 3, 12.0), DAY_SUN, 19, style=DAY_STYLE)

    # --- Clearing_Bed alcove (z = 7.5: cupped root-rib sanctuary before the Sun) ---
    for cx, cy, ix, iy in ((-24.9, 2.1, 1, 1), (-18.1, 2.1, -1, 1),
                         (-24.9, 9.9, 1, -1), (-18.1, 9.9, -1, -1)):
        corner_trunk(r, (cx, cy), (ix, iy), 7.5, 3.4, radius=0.68, mat="root", crown=False, lux=2.0)
    for ry in (3.6, 6.0, 8.4):
        root_arch(r, (-24.8, ry), (-18.2, ry), 10.2, 11.9, width=0.26, mat="root", lux=2.0)
    # Low mossy stone ledge along the north wall beside the bed.
    r.block((-24.8, 8.6, 7.5), (-22.2, 9.8, 8.22), "rock_rough", lux=1.6)
    moss_bank(r, (-20.4, 3.4, 7.5), 1.3, 1.0)
    drift(r, (-21.0, 7.6, 7.5), 3.0, 52)
    r.lamp((-21.5, 6.0, 10.2), WARM_BED, 10, name="PreBossLamp", style="own")
    r.lamp((-20.4, 3.4, 8.6), MOSS_GLOW, 4.5)
    r.lamp((-18.2, 8.2, 9.8), (0.45, 2.40, 1.05), 7, style=MOON_STYLE)  # emerald Clearing shimmer
    r.lamp((-18.2, 8.2, 9.8), (6.5, 4.2, 1.3), 9, style=DAY_STYLE)      # golden morning spill

    # The clearing stands above the last terrace.
    broken_sun_shell(r, (0.0, 22.0, 7.5))
    # Ring of 6 stout cover hand-trees framing the Clearing WITHOUT blocking the x=0 sightline!
    for i, deg in enumerate((14, 54, 126, 166, 208, 332)):
        ang = math.radians(deg)
        tx = math.cos(ang) * 13.2
        ty = 22.0 + math.sin(ang) * 10.2
        hand_tree(r, (tx, ty, 7.5), height=10.2 + (i % 2) * 1.2, radius=0.54,
                  yaw=90 + (i - 2.5) * 10, detail_level=1)
    # Leave a clear window between the two tallest hands for the moon.
    for i, deg in enumerate((28, 58, 122, 152)):
        ang = math.radians(deg)
        tx = math.cos(ang) * 15.6
        ty = 22.0 + math.sin(ang) * 11.2
        hand_tree(r, (tx, ty, 7.5), height=11.8 + (i % 3) * 1.4, radius=0.58,
                  yaw=90 + ((i % 3) - 1) * 12, detail_level=0)
    # Three raised root battle-ledges (z = 8.9, climbable <= 1.4 m!) around the arena rim!
    for lx, ly in ((-11.2, 15.5), (11.2, 15.5), (0.0, 31.0)):
        r.block((lx - 2.3, ly - 1.5, 7.5), (lx + 2.3, ly + 1.5, 8.9), "root", lux=2.0)

    # Primary region lights in the Clearing:
    # 1) Emerald glow inside the broken hollow Sun Shell (steady!).
    r.lamp((0.0, 22.0, 10.2), (2.4, 9, 3), 14, size=0.8)
    r.lamp((0.0, 17.5, 9.6), (0.40, 3.20, 1.25), 11)
    for x in (-4, 4):
        r.lamp((x, 14, 11), (3, 7, 3.2), 9)
    # 2) Master Moonlight lamp (`style=4`, name="Moonlight") + painted-sky horizon backlight!
    r.lamp((-3.0, 21.0, 22.8), (2, 5, 8), 23, name="Moonlight", style=MOON_STYLE, size=1.6)
    r.lamp((0.0, 31.0, 15.5), MOON_SKY, 34, style=MOON_STYLE, size=1.4)
    r.lamp((7.5, 24.0, 15.0), MOON_BEAM, 28, style=MOON_STYLE)
    r.lamp((-7.5, 16.0, 14.5), MOON_FILL, 26, style=MOON_STYLE)
    # 3) Master Daylight sun lamp (`style=5`, name="Daylight") + warm golden horizon sky glow!
    r.lamp((0.0, 22.0, 22.6), DAY_SKY, 48, name="Daylight", style=DAY_STYLE, size=1.8)
    r.lamp((0.0, 31.0, 15.5), DAY_SUN, 38, style=DAY_STYLE, size=1.4)
    r.lamp((0.0, 16.5, 14.2), DAY_SUN, 36, style=DAY_STYLE, size=1.2)
    r.lamp((-8.5, 22.0, 13.8), DAY_CANOPY, 28, style=DAY_STYLE)
    r.lamp((8.5, 22.0, 13.8), DAY_CANOPY, 28, style=DAY_STYLE)


def drift(r, at, span, angle, mat="wood_leaves"):
    """One cutout just clear of the floor or water, with no collision."""
    h = span/2
    with r.at(at, angle):
        r.poly([(-h,h,.045), (h,h,.045), (h,-h,.045), (-h,-h,.045)],
               mat, CLEAR | BOTH, density=128/span, offset=(64,64), lux=1.4)


def _decorate_west_and_pond(r):
    """Dress & light West_Entry, Moon_Grove, Moon_Shrine, Pond_Pass, Moon_Pond, and Hill_West."""
    # --- West_Entry: dark bark & cold moonlit root-bend ---
    corner_trunk(r, (-24.9, -4.1), (1, -1), 0.0, 5.1, radius=0.74, mat="bark_sleeve", crown=False, lux=2.2)
    corner_trunk(r, (-19.1, -12.9), (-1, 1), 0.0, 5.1, radius=0.74, mat="bark_sleeve", crown=False, lux=2.2)
    for ry in (-6.2, -8.6, -11.0):
        root_arch(r, (-24.8, ry), (-19.2, ry), 4.3, 5.05, width=0.24, mat="root", lux=2.2)
    moss_bank(r, (-23.6, -5.2, 0.0), 1.2, 1.0)
    r.lamp((-23.6, -5.2, 1.4), MOSS_GLOW, 5)
    r.lamp((-22.0, -11.0, 3.8), (6.0, 4.2, 1.4), 10, style=DAY_STYLE)
    r.lamp((-22.0, -6.0, 3.8), DAY_CANOPY, 9, style=DAY_STYLE)

    # --- Moon_Grove: the room with the Lying Hand under painted twilight woods ---
    # Half-in-wall corner trunks erase the box corners (leaving Root_Loop at x=-27, y=-20 clear!).
    for cx, cy, ix, iy in (
        (-53.7, -21.7, 1, 1), (-33.0, -21.8, 0, 1),
        (-53.7, 5.7, 1, -1),  (-27.3, 5.7, -1, -1),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), 0.0, 12.6, radius=1.18, mat="bark_sleeve",
                     crown=True, crown_w=6.2, crown_h=6.2, lux=3.2)
    # Framing trunks flanking Shrine_Arch (x=-46, y=6) so the north exit reads from across the grove.
    hand_tree(r, (-49.2, 5.1, 0.0), height=9.6, radius=0.52, yaw=255, lean=0.25, detail_level=1)
    hand_tree(r, (-42.8, 5.1, 0.0), height=9.8, radius=0.52, yaw=285, lean=0.25, detail_level=1)
    grove_trees = [
        (-32, -16, 0), (-49, -12, 0), (-35, -8, 0), (-46, -9, 0),
        (-31, 0, 0),   (-40, 1, 0),   (-50, -2, 0),
    ]
    for i, (tx, ty, tz) in enumerate(grove_trees):
        hand_tree(r, (tx, ty, tz), height=8.8 + (i % 3) * 1.1, radius=0.46,
                  yaw=i * 47, detail_level=1)
    # Landmark silhouette: a great fallen forearm and five open fingers resting on silver litter.
    lying_hand(r, (-47.6, -18.6, 0.0), yaw=16, scale=1.05, lux=2.4)
    drift(r, (-40.2, -16.2, 0.0), 6.2, 34)
    drift(r, (-34.5, -4.5, 0.0), 5.6, 122)
    for mx, my in ((-30, -10), (-38, -11), (-44, -3), (-45, 3), (-40.5, -16.8)):
        moss_bank(r, (mx, my, 0.0), 1.8, 1.4, 0.14)
        r.lamp((mx, my, 1.6), MOSS_GLOW, 10)
    r.lamp((-40, -8, 13.6), MOON_SKY, 30, style=MOON_STYLE)
    # Moon-wash grazing the painted far walls so the twilight tree line glows behind the trunks.
    r.lamp((-50.5, -8.0, 8.8), (2.2, 5.6, 11.2), 14, style=MOON_STYLE, spot=((-1, 0, 0.2), 34, 72))
    r.lamp((-37.0, 2.8, 8.6), (2.2, 5.6, 11.2), 14, style=MOON_STYLE, spot=((0, 1, 0.2), 34, 72))
    r.lamp((-44, -11, 5.5), (3.64, 11.8, 13.94), 20, style=MOON_STYLE, spot=((.4, .1, -1), 16, 38))
    # Cold raking silver moonbeam across the Lying Hand so its fingers glow against dark bark!
    r.lamp((-40.5, -15.2, 4.8), (2.6, 5.4, 10.2), 13, style=MOON_STYLE)
    r.lamp((-40.5, -15.2, 4.8), (6.5, 4.4, 1.5), 12, style=DAY_STYLE)
    r.lamp((-36.7, .4, 2.4), (3.96, 2.28, .46), 10)
    r.lamp((-26, -11, 2.6), (.42, 1.47, 2.16), 5)
    r.lamp((-28.2, -20.0, 2.4), (2.6, 1.1, 0.35), 7)  # warm hint at Root_Loop shortcut door
    # By day: warm slanted golden sunbeams from east & lush canopy bounce.
    r.lamp((-34, -8, 13.4), DAY_SUN, 32, style=DAY_STYLE)
    r.lamp((-46, -14, 11.5), DAY_CANOPY, 26, style=DAY_STYLE)
    r.lamp((-46, 2, 10.5), (9.5, 6.8, 2.4), 22, style=DAY_STYLE)

    barred_leaf(r, "RootLoopLeaf", (-26, -20, 1.8), (-26.2, -21.4, 0.0), (-25.8, -18.6, 3.6), "root", "bark_sleeve", axis="x")

    # --- Moon_Shrine: giant cupped root-hand cradling Spike 2 under a cold silver shaft ---
    for cx, cy, ix, iy in (
        (-57.7, 10.3, 1, 1),  (-38.3, 10.3, -1, 1),
        (-57.7, 21.7, 1, -1), (-38.3, 21.7, -1, -1),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), 1.5, 9.8, radius=0.92, mat="bark_sleeve",
                     crown=True, crown_w=4.8, crown_h=4.8, lux=2.8)
    # Five tall curving root-fingers forming an open cupped hand behind the Spike 2 plinth!
    with r.piece("ShrineCradle", origin=(-48.5, 19.5, 5.5)):
        ribs = [
            ((-52.5, 16.5, 1.5), (-50.8, 16.5, 8.2)),
            ((-51.7, 19.4, 1.5), (-50.0, 18.2, 9.4)),
            ((-48.5, 20.8, 1.5), (-48.5, 18.6, 10.0)),
            ((-45.3, 19.4, 1.5), (-47.0, 18.2, 9.4)),
            ((-44.5, 16.5, 1.5), (-46.2, 16.5, 8.2)),
        ]
        for a, b in ribs:
            base = [(*p, a[2]) for p in ring(a[:2], 0.56, 3, 20)]
            top = [(*p, b[2]) for p in ring(b[:2], 0.22, 3, 20)]
            r.hull(base + top, {"wall": "root", "ceiling": "skin_wood", "floor": "root"},
                   density=22, lux=2.6)
    r.block((-50.5, 14.5, 1.5), (-46.5, 18.5, 2.3), "rock_rough", lux=1.5)
    moss_bank(r, (-48.5, 13.3, 1.5), 2.1, 1.1)
    moss_bank(r, (-52.2, 16.5, 1.5), 1.4, 1.5)
    drift(r, (-44.2, 15.0, 1.5), 4.6, 48)
    r.lamp((-46.0, 7.5, 4.6), POND_TEAL, 12)     # cool silver-teal beacon pulling eye up Shrine_Arch!
    r.lamp((-48.5, 16.5, 11.4), (3.4, 6.2, 15.0), 20, style=MOON_STYLE, spot=((0, 0, -1), 22, 46))
    r.lamp((-48.5, 16.5, 11.4), DAY_SUN, 24, style=DAY_STYLE)
    r.lamp((-48.5, 16.5, 4.0), SHELL_GREEN, 11)
    r.lamp((-43.0, 16.0, 10.5), MOON_SKY, 18, style=MOON_STYLE)
    r.lamp((-39.5, 18.0, 4.2), (1.0, 3.6, 5.2), 10)  # teal invitation east toward Pond_Pass

    # --- Pond_Pass: mossy root-ribbed cleft descending to Moon_Pond ---
    for cx, cy, ix, iy in ((-35.8, 25.8, 1, -1), (-28.2, 25.8, -1, -1)):
        corner_trunk(r, (cx, cy), (ix, iy), 0.0, 7.6, radius=0.72, mat="root", crown=False, lux=2.4)
    for ry, zs, zp in ((18.2, 5.4, 7.4), (21.2, 4.8, 6.9), (24.2, 4.4, 6.4)):
        root_arch(r, (-35.8, ry), (-28.2, ry), zs, zp, width=0.28, mat="root", lux=2.4)
    r.lamp((-32, 21, 5.2), POND_TEAL, 13, style=MOON_STYLE)
    r.lamp((-32, 21, 5.2), (7.5, 5.8, 2.2), 14, style=DAY_STYLE)
    r.lamp((-32, 25.5, 2.6), (0.8, 3.2, 4.6), 9)

    # --- Moon_Pond: painted misty far bank, weeping corners, cozy Bed_Pond shelter ---
    for cx, cy, ix, iy in (
        (-51.7, 29.3, 1, 1),  (-25.3, 29.3, -1, 1),
        (-51.7, 51.7, 1, -1), (-25.3, 51.7, -1, -1),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), 0.0, 13.6, radius=1.08, mat="bark_sleeve",
                     crown=True, crown_w=6.0, crown_h=6.0, lux=3.4)
    for tx, ty in ((-48, 35), (-48, 46), (-27, 46), (-32, 50)):
        hand_tree(r, (tx, ty, 0.0), height=9.4, radius=0.46, yaw=tx * 3, detail_level=1)
    # Cozy arched root canopy tucked over Bed_Pond (-49.5, 40.5, 0) cleanly above PondBedLamp (z=2.8).
    with r.piece("PondBedCanopy", origin=(-50.0, 40.5, 4.0)):
        for ry in (38.2, 40.5, 42.8):
            r.beam((-51.8, ry, 3.5), (-48.3, ry, 4.4), 0.24, 0.24, "root", lux=2.2)
        r.beam((-48.3, 38.0, 4.4), (-48.3, 43.0, 4.4), 0.22, 0.22, "bark_sleeve", lux=2.2)
    # Distinct portal brows framing Pond_Climb (pale rising arch) vs Vault_West (gnarled dark root mouth).
    with r.piece(origin=(-25.2, 31.5, 4.4)):
        r.beam((-25.2, 29.7, 4.4), (-25.2, 33.3, 4.4), 0.32, 0.32, "skin_wood", lux=2.2)
    with r.piece(origin=(-25.2, 39.5, 4.2)):
        r.beam((-25.2, 37.7, 4.2), (-25.2, 41.3, 4.2), 0.34, 0.34, "root", lux=2.2)
    for x, y, span, angle in ((-44,37,5.4,15), (-43,43,4.6,72), (-34,45,5.2,164),
                           (-32,39,4.8,10), (-34,35,3.4,50)):
        drift(r, (x,y,0), span, angle, "pond_lilies")
    drift(r, (-49.2, 33.2, 0.0), 4.2, 30)
    # A low reflection around the little islands and glancing blue on the bank.
    r.lamp((-44, 36, 2), (1.5, 5, 5.5), 8)
    r.lamp((-32, 41, 2), (1, 4, 4.2), 7)
    r.lamp((-39, 49.5, 6.2), (1.8, 5.4, 9.8), 14, style=MOON_STYLE)  # lights the painted misty far bank
    r.lamp((-49.5, 40.5, 2.8), WARM_BED, 12, name="PondBedLamp", style="own")
    r.lamp((-25.5, 31.5, 3.0), MOSS_GLOW, 11)    # beckons up Pond_Climb -> Hill_West!
    r.lamp((-25.5, 39.5, 2.6), SHELL_GREEN, 10)  # hints emerald crystal vault down Vault_West!
    r.lamp((-38.0, 40.5, 3.6), (.7, 2.7, 4.4), 15, style=MOON_STYLE)
    r.lamp((-38.0, 40.5, 3.6), (.25, 1.5, .62), 10)
    r.lamp((-38.0, 40.5, 15.2), MOON_SKY, 32, style=MOON_STYLE)
    # By day: warm slanted golden morning sunlight from the south-east across water & painted bank.
    r.lamp((-34.0, 36.0, 15.2), DAY_SUN, 34, style=DAY_STYLE)
    r.lamp((-44.0, 48.0, 11.5), (9.0, 7.6, 3.4), 24, style=DAY_STYLE)

    # --- Hill_West + barred one-way Clearing_West gate leaf ---
    for cx, cy, ix, iy in ((-22.8, 33.8, 1, -1), (-18.2, 33.8, -1, -1)):
        corner_trunk(r, (cx, cy), (ix, iy), 0.0, 6.2, radius=0.62, mat="root", crown=False, lux=2.2)
    for ry, zs, zp in ((30.0, 4.8, 6.2), (26.5, 6.8, 8.4), (23.0, 8.8, 10.6), (19.6, 10.6, 12.2)):
        root_arch(r, (-22.8, ry), (-18.2, ry), zs, zp, width=0.24, mat="root", lux=2.2)
    moss_bank(r, (-21.8, 32.8, 0.0), 1.0, 1.0)
    r.lamp((-20.5, 26, 7.2), MOSS_GLOW, 11, style=MOON_STYLE)
    r.lamp((-20.5, 21, 10.8), (1.8, 3.6, 8.2), 14, style=MOON_STYLE)
    r.lamp((-20.5, 26, 7.2), DAY_CANOPY, 14, style=DAY_STYLE)
    r.lamp((-20.5, 21, 10.8), (9.5, 6.6, 2.2), 16, style=DAY_STYLE)
    barred_leaf(r, "WestGateLeaf", (-17.5, 19, 9.6), (-17.7, 17.3, 7.5), (-17.3, 20.7, 11.7), "bark_sleeve", "skin_wood", axis="x")


def _decorate_east_swing_and_maze(r):
    """Dress & light East_Entry, Seed_Hollow, Swing_Glade, Canopy_Walk (Loop 2), Hill_East, and Hedge_Maze."""
    # --- East_Entry: warm pale-wood & golden-leaf bough bend (contrasts with cold West_Entry) ---
    corner_trunk(r, (23.9, -9.1), (-1, -1), 0.0, 4.9, radius=0.72, mat="skin_wood", crown=False, lux=2.2)
    corner_trunk(r, (19.1, -19.9), (1, 1), 0.0, 4.9, radius=0.72, mat="skin_wood", crown=False, lux=2.2)
    for ry in (-11.5, -14.5, -17.5):
        root_arch(r, (19.2, ry), (23.8, ry), 4.0, 4.85, width=0.22, mat="skin_wood", lux=2.2)
    drift(r, (21.5, -14.5, 0.0), 4.0, 38)
    moss_bank(r, (22.6, -10.4, 0.0), 1.1, 1.0)
    r.lamp((21.5, -14.5, 3.8), (7.5, 5.2, 1.6), 11, style=DAY_STYLE)

    # --- Seed_Hollow: vaulted nursery hollow, root-buttressed bluff, mouth-like north arch ---
    for cx, cy, ix, iy in (
        (26.3, -25.7, 1, 1),  (53.7, -25.7, -1, 1),
        (26.3, -0.3, 1, -1),  (53.7, -0.3, -1, -1),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), 0.0, 12.6, radius=1.12, mat="bark_sleeve",
                     crown=True, crown_w=5.8, crown_h=5.8, lux=3.2)
    # Soften the sharp vertical bluff corners & north bluff face (clear of stairs and SeedStep1).
    corner_trunk(r, (46.0, -2.0), (-1, 1), 0.0, 4.4, radius=0.75, mat="root", crown=False, lux=2.4)
    with r.piece("BluffRoots", origin=(46.2, -5.5, 2.2)):
        r.beam((46.0, -5.8, 4.2), (44.8, -5.8, 0.0), 0.36, 0.36, "root", lux=2.2)
    # Parted woodland mouth framing Swing_Pass (x=40, y=0, w=4.0, h=5.0).
    hand_tree(r, (36.8, -0.9, 0.0), height=9.0, radius=0.50, yaw=255, lean=0.22, detail_level=1)
    hand_tree(r, (43.2, -0.9, 0.0), height=9.2, radius=0.50, yaw=285, lean=0.22, detail_level=1)
    root_arch(r, (37.2, -0.4), (42.8, -0.4), 4.9, 6.2, width=0.34, mat="root", lux=2.2)
    for tx, ty, tz, tyaw in ((28, -22, 0, 140), (31, -5, 0, 120), (43, -22, 0, 90), (50, -7, 4.2, 165), (50, -19, 4.2, 155)):
        hand_tree(r, (tx, ty, tz), height=8.2, radius=0.44, yaw=tyaw, detail_level=1)
    # A drift from the bank points across to the stair and its high landing.
    for x, y, z, span, angle in ((30,-19,0,7,14), (32,-10,0,5,57), (43.5,-17,0,4,111),
                             (49.5,-19,4.2,6,165), (50,-7,4.2,7,27)):
        drift(r, (x,y,z), span, angle)
    r.lamp((32, -19, 3), (4.6, 1.75, .36), 8)
    r.lamp((43.7, -18, 4.7), (1.62, 5.3, 7.35), 10, style=MOON_STYLE)
    r.lamp((48, -18, 6), (4.8, 2.1, .47), 11)
    # Flush SeedBridge1 (x = 35..41, top flush z = 0.0) so growing never wedges bank standers!
    with r.piece("SeedBridge1", origin=(38, -14, -0.18), hidden=True):
        r.block((35.0, -15.4, -0.35), (41.0, -12.6, 0.0), "skin_wood", lux=1.5)
    with r.piece("SeedStep1", origin=(43.5, -10, 2.1), hidden=True):
        r.block((42.0, -11.5, 0.0), (45.2, -8.5, 2.2), "skin_wood", lux=1.5)
    moss_bank(r, (31, -16, 0.0), 2.0, 1.5)
    moss_bank(r, (49, -16.5, 4.2), 1.8, 1.2)
    r.lamp((34.0, -14.0, 1.6), SHELL_GREEN, 8)   # soft emerald glow highlighting SeedBridge1 on bank!
    r.lamp((31, -16, 1.6), MOSS_GLOW, 12)
    r.lamp((49.5, -12.5, 6.2), SHELL_GREEN, 16)
    r.lamp((38, -13, 13.4), MOON_SKY, 32, style=MOON_STYLE)
    r.lamp((38, -13, 7.5), MOON_BEAM, 18, style=MOON_STYLE, spot=((1, 0, -1), 12, 39))
    # Moon-wash grazing the painted far walls + inviting beacon at Swing_Pass.
    r.lamp((50.5, -13.0, 9.6), (2.2, 5.2, 10.6), 14, style=MOON_STYLE, spot=((1, 0, 0.2), 34, 72))
    r.lamp((40.0, -1.6, 4.4), (1.4, 3.6, 6.8), 11, style=MOON_STYLE)
    r.lamp((42.6, -15.5, 4.5), (7.97, 3.49, .67), 12)
    r.lamp((25.4, -17.3, 2), (.21, 1.22, 1.85), 6)
    r.lamp((44, -15, 13.4), DAY_SUN, 34, style=DAY_STYLE)
    r.lamp((32, -8, 11.0), DAY_CANOPY, 26, style=DAY_STYLE)

    # --- Swing_Glade: vaulted glade around the great Swing Tree, cozy bed-nook, distinct 3-way fork ---
    for cx, cy, ix, iy, cz, ch in (
        (57.7, 8.3, -1, 1, 2.0, 13.6),
        (28.3, 33.7, 1, -1, 2.0, 13.6),
        (57.7, 33.7, -1, -1, 6.2, 9.4),
        (28.3, 8.3, 1, 1, 7.0, 8.6),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), cz, ch, radius=1.08, mat="bark_sleeve",
                     crown=True, crown_w=5.8, crown_h=5.8, lux=3.4)
    # Break the sharp 90-degree cliff corner of the high bough terrace (48..58, 22..34).
    corner_trunk(r, (48.0, 22.0), (-1, -1), 2.0, 4.4, radius=0.82, mat="root", crown=False, lux=2.4)
    # Two flaring root buttresses anchoring the great Swing Tree (east/south, keeping swing open!).
    with r.piece("SwingTreeRoots", origin=(43.5, 21.0, 3.2)):
        for ex, ey in ((45.9, 21.0), (44.4, 18.6)):
            r.beam((43.5, 21.0, 4.2), (ex, ey, 2.0), 0.42, 0.42, "root", lux=2.2)
    # Cozy arched root canopy tucked over Bed_Swing (54, 10.5, 2), cleanly above SwingBedLamp (z=4.6).
    with r.piece("SwingBedCanopy", origin=(54.5, 11.2, 6.0)):
        for ry in (9.2, 13.4):
            r.beam((57.8, ry, 5.5), (52.4, ry, 6.5), 0.26, 0.26, "root", lux=2.4)
        r.beam((52.4, 9.0, 6.5), (52.4, 13.6, 6.5), 0.24, 0.24, "bark_sleeve", lux=2.4)
    # Distinct fork framing: leafy emerald arch for Maze_Entry (N), pale wood brow for Swing_West (W),
    # and crooked posts along the Canopy_Walk stair edge (SW).
    with r.piece("MazePortalArch", origin=(40.0, 33.6, 8.2)):
        r.beam((37.8, 33.6, 2.0), (37.8, 33.6, 6.5), 0.34, 0.34, "bark_sleeve", lux=2.2)
        r.beam((42.2, 33.6, 2.0), (42.2, 33.6, 6.5), 0.34, 0.34, "bark_sleeve", lux=2.2)
        panel_quad(r, (40.0, 33.5, 8.5), 7.6, 4.2, "tree_crown", yaw=0, flags=CLEAR | BOTH, lux=2.2)
    with r.piece(origin=(28.2, 22.0, 6.4)):
        r.beam((28.2, 20.1, 6.4), (28.2, 23.9, 6.4), 0.32, 0.32, "skin_wood", lux=2.2)
    with r.piece("CanopyStairRail", origin=(31.6, 15.5, 5.2)):
        for py, pz in ((12.6, 7.0), (17.8, 3.5)):
            r.beam((31.55, py, pz), (31.55, py, pz + 1.15), 0.14, 0.14, "skin_wood", lux=2.2)
    # The leaves stop short of the swing and gather under the bough.
    drift(r, (43.3, 20.1, 2), 8.6, 75)
    drift(r, (35, 15, 2), 6.8, 130)
    drift(r, (34.5, 26, 2), 9.2, 20)
    drift(r, (52, 26, 6.2), 7, 0)
    r.lamp((35, 14, 4.8), (1, 3, 6), 8, style=MOON_STYLE)
    r.lamp((43, 24, 6.8), (5.4, 2.1, .33), 12)
    r.lamp((35, 30, 8.2), (2, 7, 10), 11, style=MOON_STYLE)
    hand_tree(r, (43.5, 21.0, 2.0), height=13.8, radius=0.88, yaw=72, lean=0.45, detail_level=1)
    r.beam((43.0, 21.0, 5.4), (36.5, 21.0, 5.1), 0.40, 0.40, "bark_sleeve", lux=1.8)
    for tx, ty in ((32, 28), (54, 13), (34, 11), (54, 28)):
        hand_tree(r, (tx, ty, 2.0 if ty < 22 else 6.2), height=8.6, radius=0.46,
                  yaw=tx * 7, detail_level=1)
    r.lamp((54.0, 10.5, 4.6), WARM_BED, 13, name="SwingBedLamp", style="own")
    r.lamp((52.5, 28.0, 8.2), SHELL_GREEN, 13)
    r.lamp((41.0, 21.0, 17.8), MOON_SKY, 36, style=MOON_STYLE)
    # Moon-wash grazing the painted far walls so the twilight canopy reads around the glade.
    r.lamp((54.5, 21.0, 11.2), (2.2, 5.2, 10.8), 16, style=MOON_STYLE, spot=((1, 0, 0.2), 36, 74))
    r.lamp((42.0, 31.2, 11.5), (2.2, 5.2, 10.8), 16, style=MOON_STYLE, spot=((0, 1, 0.2), 36, 74))
    # Pick out the swing in amber, with silver on the hand behind it.
    r.lamp((38.5, 21.9, 4.1), (4.71, 2.19, .33), 9)
    r.lamp((45, 19, 8.5), (1.87, 5.25, 8.36), 12, style=MOON_STYLE)
    r.lamp((46.0, 18.0, 17.8), DAY_SUN, 38, style=DAY_STYLE)
    r.lamp((34.0, 26.0, 14.0), DAY_CANOPY, 28, style=DAY_STYLE)
    moss_bank(r, (35.2, 21.0, 2.0), 2.0, 1.6)
    r.lamp((38.0, 21.0, 3.6), MOSS_GLOW, 12)
    # Clear lighting beacons at Swing_Glade's three exits (Maze_Entry N, Swing_West W, Canopy_Start SW)!
    r.lamp((40.0, 34.5, 4.0), SHELL_GREEN, 11)   # emerald beckon into Hedge_Maze (Spike 4)!
    r.lamp((27.5, 22.0, 4.6), POND_TEAL, 11)     # silver moonlight into Hill_East -> Clearing!
    r.lamp((29.8, 18.5, 4.0), WARM_BED, 9)       # warm footlight on Canopy_Walk stairs!

    # --- Canopy_Walk (Loop 2): open twilight treetop bough-walk with arching branch ribs ---
    for cy in (-25, -18, -11, -4, 3, 9):
        root_arch(r, (19.1, cy), (22.9, cy), 10.6, 13.9, width=0.24, mat="root", lux=2.4)
    for cy in (-22, -12, -2, 6):
        r.lamp((21.0, cy, 11.4), MOON_BEAM, 15, style=MOON_STYLE)
        r.lamp((21.0, cy, 11.4), (9.0, 7.2, 2.6), 16, style=DAY_STYLE)
    for cy in (-18, -4):
        moss_bank(r, (21.0, cy, 7.0), 1.3, 1.4)
        r.lamp((21.0, cy, 8.2), MOSS_GLOW, 5)
    for dy, da in ((-23, 20), (-9, 135), (5, 65)):
        drift(r, (21.0, dy, 7.0), 3.6, da)
    barred_leaf(r, "CanopyGateLeaf", (17.5, -29, 9.1), (17.3, -30.6, 7.0), (17.7, -27.4, 11.2), "bark_sleeve", "skin_wood", axis="x")
    r.lamp((18.5, -29.0, 10.6), WARM_BED, 8)     # warm sliver peeking from behind barred CanopyGateLeaf!
    r.lamp((21.0, -29.0, 9.8), (3.4, 1.5, 0.45), 9)  # warm pull toward the far south return gate

    # --- Hill_East: warm pale-wood bough climb (distinct from cool Hill_West) ---
    for cx, cy, ix, iy in ((19.2, 19.2, 1, 1), (25.8, 19.2, -1, 1)):
        corner_trunk(r, (cx, cy), (ix, iy), 2.0, 6.2, radius=0.62, mat="skin_wood", crown=False, lux=2.2)
    for ry, zs, zp in ((23.2, 6.2, 7.8), (26.4, 8.0, 9.6), (29.6, 9.8, 11.4), (32.4, 11.0, 12.5)):
        root_arch(r, (19.2, ry), (25.8, ry), zs, zp, width=0.24, mat="skin_wood", lux=2.2)
    drift(r, (22.5, 21.4, 2.0), 4.6, 42)
    r.lamp((22.5, 24, 8.2), (3.2, 1.6, 0.5), 11, style=MOON_STYLE)
    r.lamp((22.5, 28, 10.8), (1.8, 4.4, 2.4), 14, style=MOON_STYLE)
    r.lamp((22.5, 24, 8.2), DAY_CANOPY, 14, style=DAY_STYLE)
    r.lamp((22.5, 28, 10.8), (10.2, 7.0, 2.2), 16, style=DAY_STYLE)

    # --- Hedge_Maze: sky-open painted maze with leafy crests, central root-arch, distinct wings ---
    for cx, cy, ix, iy in (
        (24.3, 38.3, 1, 1),  (53.7, 38.3, -1, 1),
        (24.3, 61.7, 1, -1), (53.7, 61.7, -1, -1),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), 0.0, 10.6, radius=1.02, mat="bark_sleeve",
                     crown=True, crown_w=5.2, crown_h=5.2, lux=3.2)
    # Tall cut-paper hand-tree crests perched atop hedge ends so every turn has a silhouette!
    for hx, hy, hyaw in (
        (30.75, 51.8, 0), (36.75, 46.2, 90), (42.75, 41.2, 90),
        (48.75, 44.2, 0), (27.3, 46.75, 0), (36.75, 58.8, 0),
    ):
        with r.piece(origin=(hx, hy, 5.6)):
            panel_quad(r, (hx, hy, 5.6), 4.2, 3.8, "tree_crown", yaw=hyaw, flags=CLEAR | BOTH, lux=2.4)
    # Overarching root arch framing the center approach to Spike_Maze (39.8, 52.0, 0).
    root_arch(r, (37.5, 49.0), (42.0, 49.0), 3.9, 5.8, width=0.28, mat="root", lux=2.2)
    for dx, dy, ds, da in ((39.8, 52.0, 4.8, 15), (27.5, 58.0, 4.4, 70), (51.5, 56.5, 4.6, 130), (46.0, 44.0, 4.2, 35)):
        drift(r, (dx, dy, 0.0), ds, da)
    for mx, my in ((27.0, 40.5), (28.5, 55.5), (34.0, 44.0), (46.0, 56.0), (51.5, 42.0)):
        moss_bank(r, (mx, my, 0.0), 1.4, 1.3, 0.14)
        r.lamp((mx, my, 1.6), MOSS_GLOW, 10)
    # Colour-coded maze wings: cool indigo west, warm golden east, emerald spike heart!
    r.lamp((28.0, 58.5, 3.2), (1.4, 2.2, 6.2), 11, style=MOON_STYLE)
    r.lamp((51.2, 54.0, 3.2), (4.2, 2.0, 0.45), 11)
    r.lamp((39.8, 52.0, 2.6), SHELL_GREEN, 13)
    r.lamp((39.0, 50.0, 12.2), MOON_SKY, 30, style=MOON_STYLE)
    r.lamp((46.0, 46.0, 12.2), DAY_SUN, 34, style=DAY_STYLE)
    r.lamp((31.0, 55.0, 11.5), DAY_CANOPY, 26, style=DAY_STYLE)
    with r.piece("MazeSeedLift", origin=(39.8, 41.5, 2.3), hidden=True):
        r.block((38.5, 40.3, 0.0), (41.1, 42.7, 4.6), "skin_wood", lux=1.5)


def _decorate_under_and_day_path(r):
    """Dress & light Under_Vault (Loop 3), Day_Gate, and Day_Path + House Vista."""
    # --- Under_Vault: subterranean root-buttress cellar, mushroom circle, framed ice grotto ---
    for cx, cy, ix, iy in (
        (-14.7, 6.3, 1, 1),  (10.7, 6.3, -1, 1),
        (-14.7, 41.7, 1, -1), (10.7, 41.7, -1, -1),
        (-14.7, 24.0, 1, 0),  (10.7, 32.0, -1, 0),
    ):
        corner_trunk(r, (cx, cy), (ix, iy), -3.5, 6.0, radius=1.15, mat="root", crown=False, lux=2.4)
    for ry in (11.5, 20.5, 29.5, 36.5):
        root_arch(r, (-14.6, ry), (10.6, ry), 1.4, 2.35, width=0.34, mat="root", lux=2.4)
    r.roots([(-12, 18, 2.4), (-6, 22, 1.6), (2, 24, 2.3), (9, 26, 2.4)], width=0.35)
    r.roots([(-10, 32, 2.4), (-2, 24, 1.8), (6, 18, 2.4)], width=0.32)
    r.crystals((8.5, 24.0, -3.5), 4, height=1.6)
    moss_bank(r, (-2.0, 24.5, -3.5), 2.4, 2.0)
    moss_bank(r, (-11.8, 36.2, -3.5), 1.6, 1.4)
    drift(r, (-12.0, 38.2, -3.5), 4.2, 25)
    drift(r, (-12.0, 8.2, -3.5), 3.6, 110)
    # Framing rock-and-root archway around VaultIce so the ice seals a real crystal-lit grotto.
    with r.piece("IceGrottoFrame", origin=(6.5, 15.5, -0.5)):
        r.block((5.6, 12.6, -3.5), (7.6, 14.0, 2.5), "rock_rough", lux=1.8)
        r.block((5.6, 17.0, -3.5), (7.6, 18.4, 2.5), "rock_rough", lux=1.8)
        r.block((5.6, 14.0, -0.5), (7.6, 17.0, 2.5), "root", lux=1.8)
    with r.piece("VaultIce", origin=(6.5, 15.5, -2.0)):
        r.block((5.5, 14.0, -3.5), (7.5, 17.0, -0.5), "ice", lux=1.5)
    r.lamp((7.5, 24.0, -1.6), SHELL_GREEN, 14)
    r.lamp((8.8, 15.5, -1.5), (3.4, 2.0, 0.55), 8)   # warm treasure glint shining through VaultIce
    r.lamp((4.2, 15.5, -1.6), (0.85, 2.8, 3.6), 9)   # cool icy sheen grazing the front of VaultIce
    r.lamp((-2.0, 24.5, -1.0), MOSS_GLOW, 13)
    r.lamp((-6.0, 26.0, 0.8), MOSS_GLOW, 12)
    r.lamp((-11.0, 38.5, 0.2), POND_TEAL, 12, style=MOON_STYLE)
    r.lamp((-11.0, 38.5, 0.2), (6.8, 5.2, 2.2), 14, style=DAY_STYLE)
    r.lamp((-12.0, 7.6, -1.2), (2.4, 1.1, 0.35), 9)  # warm hint pulling eye to Under_Hill shortcut
    # Barred UnderGateLeaf sits cleanly on flat z = -3.5 floor at y = 4.5!
    barred_leaf(r, "UnderGateLeaf", (-12, 4.5, -1.6), (-13.6, 4.3, -3.5), (-10.4, 4.7, 0.3), "root", "skin_wood", axis="y")

    # Day_Gate leaf blocking north Clearing until Day dawns: unmistakable sun-bound gate!
    # Framed by twin sentinel posts + glowing golden sun-disc inlay + warm House light spilling above!
    with r.piece("DayGateLeaf", origin=(0, 36, 9.9), moves=True):
        r.block((-2.1, 35.8, 7.5), (2.1, 36.2, 11.8), "root", lux=1.5)
        r.poly([(-2.0, 35.78, 9.4), (2.0, 35.78, 9.4), (2.0, 35.78, 9.75), (-2.0, 35.78, 9.75)],
               "bark_sleeve", BOTH, lux=1.5)
        panel_quad(r, (0.0, 35.74, 10.1), 1.3, 1.3, "window_warm", flags=GLOW, lux=1.6)
    # Stone threshold & twin framing sentinel posts marking Day_Gate clearly from the Sun Shell!
    r.block((-2.6, 33.8, 7.5), (-2.1, 34.4, 12.6), "bark_sleeve", lux=1.8)
    r.block((2.1, 33.8, 7.5), (2.6, 34.4, 12.6), "bark_sleeve", lux=1.8)
    r.lamp((0.0, 35.0, 12.0), HOUSE_WARM, 10)    # warm daylight promise spilling over top of Day_Gate!

    # --- Day_Path & THE CROOKED HOUSE VISTA across the mist-filled northern chasm ---
    painted_house_vista(r, 0.0, 56.5, 7.5)
    # Crooked cliff-edge fences flanking the bridge (echoes Valley_Edge & Overlook!).
    crooked_fence(r, (-16.2, 45.5, 7.5), (-2.6, 45.5, 7.5), height=1.02, posts=6, seed=31)
    crooked_fence(r, (2.6, 45.5, 7.5), (16.2, 45.5, 7.5), height=1.02, posts=6, seed=32)
    # Mist drifting inside the deep gorge beneath the bridge.
    mist_veil(r, (-8.8, 50.0, 6.2), 14.0, 2.5, yaw=0)
    mist_veil(r, (8.8, 50.0, 6.2), 14.0, 2.5, yaw=0)
    # Corner trunks & flanking hand-trees framing the south Day_Gate wall (seen when looking back from House).
    corner_trunk(r, (-17.6, 38.4), (1, 1), 7.5, 13.0, radius=1.15, mat="bark_sleeve",
                 crown=True, crown_w=6.2, crown_h=6.2, lux=3.4)
    corner_trunk(r, (17.6, 38.4), (-1, 1), 7.5, 13.0, radius=1.15, mat="bark_sleeve",
                 crown=True, crown_w=6.2, crown_h=6.2, lux=3.4)
    hand_tree(r, (-5.2, 39.4, 7.5), height=8.6, radius=0.46, yaw=255, lean=0.22, detail_level=1)
    hand_tree(r, (5.2, 39.4, 7.5), height=8.8, radius=0.46, yaw=285, lean=0.22, detail_level=1)
    for tx, ty in ((-12.0, 42.5), (12.0, 42.5), (-13.5, 55.5), (13.5, 55.5)):
        hand_tree(r, (tx, ty, 7.5), height=9.6, radius=0.48, yaw=tx * 2, detail_level=1)
    for dx, dy, ds, da in ((-6.0, 41.5, 6.0, 25), (6.5, 41.8, 6.0, 145), (0.0, 40.4, 4.8, 80)):
        drift(r, (dx, dy, 7.5), ds, da)
    for side in (-1, 1):
        moss_bank(r, (side * 4.5, 42.5, 7.5), 2.2, 1.4)
        r.lamp((side * 4.5, 42.5, 9.0), MOSS_GLOW, 11)
    # Distinct directional spill lights in the two L-bent Valley_Edge entries so newcomers read both turns!
    # West_Entry turns SOUTH into Moon_Grove: silver-teal moonlight spills from the south bend!
    r.lamp((-22.0, -11.5, 3.6), POND_TEAL, 14)
    r.lamp((-19.5, -6.0, 3.2), MOSS_GLOW, 7)
    moss_bank(r, (-16.2, -6.0, 0.0), 1.4, 1.1)
    # East_Entry turns SOUTH into Seed_Hollow: warm amber-emerald light spills from the south bend!
    r.lamp((22.0, -17.5, 3.6), WARM_BED, 13)
    r.lamp((23.0, -17.5, 2.2), SHELL_GREEN, 10)
    r.lamp((19.5, -11.0, 3.2), MOSS_GLOW, 7)
    moss_bank(r, (16.2, -11.0, 0.0), 1.4, 1.1)
    r.lamp((0.0, 52.0, 22.0), DAY_SKY, 36, style=DAY_STYLE, size=1.4)
    r.lamp((0.0, 52.0, 16.5), MOON_FILL, 24, style=MOON_STYLE)
    r.lamp((0.0, 45.0, 23.0), MOON_SKY, 34, style=MOON_STYLE)
    r.lamp((0.0, 46.0, 23.0), DAY_SKY, 44, style=DAY_STYLE, size=1.5)
    r.lamp((-6.0, 49.0, 14.5), DAY_SUN, 22, style=DAY_STYLE)
    r.lamp((8.5, 43.0, 14.5), (10.5, 7.2, 2.4), 24, style=DAY_STYLE)  # warm golden morning raking bridge & fence


# ---------------------------------------------------------------------------
# All game marks (things from tools/kit/kinds.py)
# ---------------------------------------------------------------------------

def _place_marks(r):
    """Place start, exits, beds, lights, spikes, seeds, creatures, drawings, scenes, goals, crystals."""
    # Start & Exits
    r.thing("start", (0, -42, 7), 90, 0, name="FromShaft")
    r.thing("start", (0, 42, 7.5), 270, 1, name="FromHouse")
    r.thing("exit", (0, -46, 7), 270, 1, 5, 180, name="Exit_Shaft")       # region 1 = shaft (1.8 m reach)
    r.thing("exit", (0, 55.0, 7.5), 90, 6, 0, 180, 1, name="Exit_House")  # region 6 = house (1.8 m reach)
    r.thing("title", (0, -31, 7), 90, name="The_Wood")

    # Master global switchable lights (Moonlight on at start, Daylight off until sun sets!)
    r.thing("light", (-3, 21, 22.8), 0, 1, name="Moonlight")
    r.thing("light", (0, 22, 22.6), 0, 0, name="Daylight")
    # Bed lamps (burn from start, switchable)
    r.thing("lamp", (0, -42, 11.2), 0, 1, 1, 0, name="ArrivalLamp")
    r.thing("lamp", (-6.5, -27.0, 3.2), 0, 1, 1, 0, name="HutLamp")
    r.thing("lamp", (-21.5, 6.0, 10.2), 0, 1, 1, 0, name="PreBossLamp")
    r.thing("lamp", (-49.5, 40.5, 2.8), 0, 1, 1, 0, name="PondBedLamp")
    r.thing("lamp", (54.0, 10.5, 4.6), 0, 1, 1, 0, name="SwingBedLamp")

    # 5 Beds
    r.thing("bed", (-3.5, -42.0, 7.0), 0, 1, 2, name="Bed_Arrival")
    r.thing("bed", (-8.5, -28.5, 0.0), 45, 2, 0, name="Bed_Fence")
    r.thing("bed", (-49.5, 40.5, 0.0), 0, 3, 2, name="Bed_Pond")
    r.thing("bed", (54.0, 10.5, 2.0), 135, 4, 2, name="Bed_Swing")
    r.thing("bed", (-22.0, 6.0, 7.5), 0, 5, 2, name="Bed_Clearing")

    # Doors & shortcuts (portal numbers 1..5; yaw points toward the side that unlocks a one-side door)
    r.thing("door", (-26, -20, 0), 180, 1, 0, 2, 0, 360, name="RootLoopLeaf")
    r.thing("door", (17.5, -29, 7), 0, 2, 0, 2, 0, 420, name="CanopyGateLeaf")
    r.thing("door", (-17.5, 19, 7.5), 180, 3, 0, 2, 0, 420, name="WestGateLeaf")
    r.thing("door", (-12, 4.5, -3.5), 90, 4, 0, 2, 0, 380, name="UnderGateLeaf")
    r.thing("door", (0, 36, 7.5), 90, 5, 0, 1, 3, 480, name="DayGateLeaf")

    # Logic hub: all 5 fallen sun spikes -> unlocks SunReady on the broken Sun Shell!
    r.thing("logic", (0, 16.5, 9.0), 0, 5, 1, name="SunLogic", target="SunReady")
    r.thing("ruin", (0, 16.2, 7.5), 270, 0, 0, name="SunShell", target="SunWake")

    # 5 Fallen Sun Spikes (figure `sun_spike` + target `SunLogic`, returned via BEFORE!)
    spikes = [
        ("Spike_Edge",  (49.5, -12.5, 4.2), 180),  # 1: East Seed Hollow bluff
        ("Spike_Moon",  (-48.5, 16.5, 2.3), 270),  # 2: West Moon Shrine plinth
        ("Spike_Pond",  (-38.0, 40.5, 0.35), 0),   # 3: Moon Pond center islet
        ("Spike_Maze",  (39.8, 52.0, 0.0), 270),   # 4: Hedge Maze center
        ("Spike_Swing", (52.5, 28.0, 6.2), 225),   # 5: Swing Glade high bough
    ]
    for sname, pos, yaw in spikes:
        r.thing("figure", pos, yaw, 0, -1, 100, 35, 190, name="sun_spike", target="SunLogic")
        r.thing("goal", pos, yaw, 2, name=sname, target="SunLogic")

    # Seeds (AFTER grows hand-step / bridge / lift; BEFORE returns to seed!)
    r.thing("seed", (34.2, -14.0, 0.0), 0, 1, 0, 640, name="SeedBridge1")
    r.thing("seed", (43.5, -10.0, 0.0), 0, 0, 220, 0, name="SeedStep1")
    r.thing("seed", (39.8, 41.5, 0.0), 90, 2, 460, 0, name="MazeSeedLift")
    for sx, sy, sz in ((29.0, -15.0, 0.0), (33.0, -9.0, 0.0), (-36.0, 46.5, 0.0)):
        r.thing("figure", (sx, sy, sz), 0, 0, -1, 100, 25, 40, name="seed")

    # Chalk drawings (knee height on inside of Fence: chalk_07 tree+swing, chalk_04 sun!)
    r.thing("picture", (-8.8, -13.2, 0.7), 90, 6, name="Chalk_Tree")   # p0=6 -> chalk_07
    r.thing("picture", (8.8, -13.2, 0.7), 90, 3, name="Chalk_Sun")     # p0=3 -> chalk_04

    # Silent Scenes (Scene 6: Swing Glade; Scene 7: Clearing Hilltop)
    r.thing("scene", (38.5, 21.0, 2.0), 270, 6, 8, name="Scene_Swing")
    r.thing("scene", (0.0, 15.8, 7.5), 270, 7, 14, name="Scene_Sun")
    r.thing("figure", (38.0, 21.0, 2.7), 270, 1, -1, 100, 40, 240, name="swing")

    # Creatures (15 beast: 1 dog, 3 bird, 4 moon, 6 soldier, 8 tree, 15 sun)
    r.thing("beast", (-5.5, -10.0, 0.0), 270, 8, 0, 0, 100, 1, 0, name="TreeSafe")
    r.thing("loose", (-5.5, -11.6, 0.0), 0, 6, name="EdgeStone")
    r.thing("beast", (6.5, -8.5, 0.0), 250, 8, 0, 0, 100, 1, 0, name="TreeEdge2")
    r.thing("beast", (-6.4, 2.8, 5.0), 290, 8, 0, 0, 100, 1, 0, name="TreeHillW")
    r.thing("beast", (6.4, 2.8, 5.0), 240, 8, 0, 0, 100, 1, 0, name="TreeHillE")
    r.thing("beast", (-34.0, -10.0, 3.8), 0, 4, 2, 0, 100, 1, 0, name="MoonGrove1")
    r.thing("way", (-34.0, -10.0, 0.0), 0, name="MoonGrove1_1")
    r.thing("way", (-44.0, -4.0, 0.0), 0, name="MoonGrove1_2")
    r.thing("beast", (-44.0, -14.0, 3.8), 45, 4, 0, 0, 100, 1, 0, name="MoonGrove2")
    r.thing("beast", (-48.5, 17.5, 5.2), 270, 4, 0, 0, 110, 1, 0, name="MoonShrine")
    r.thing("beast", (-38.0, 40.5, 2.2), 270, 4, 0, 0, 115, 1, 0, name="PondMoon")
    r.thing("beast", (48.0, -10.0, 4.2), 200, 8, 0, 0, 100, 1, 0, name="TreeBluff")
    r.thing("beast", (32.0, -8.0, 5.5), 180, 3, 1, 0, 100, 3, 0, name="BirdsHollow")
    r.thing("beast", (46.0, 15.0, 2.0), 180, 8, 0, 0, 100, 1, 0, name="TreeSwing1")
    r.thing("beast", (50.0, 26.0, 6.2), 225, 8, 0, 0, 95, 1, 0, name="TreeSwing2")
    r.thing("beast", (34.0, 26.0, 7.2), 315, 4, 0, 0, 100, 1, 0, name="MoonSwing")
    r.thing("beast", (39.8, 45.0, 0.0), 90, 1, 2, 0, 100, 1, 0, name="MazeDog")
    r.thing("way", (39.8, 45.0, 0.0), 0, name="MazeDog_1")
    r.thing("way", (39.8, 57.0, 0.0), 0, name="MazeDog_2")
    r.thing("beast", (46.0, 54.0, 4.5), 270, 3, 1, 0, 100, 3, 0, name="MazeBirds")
    r.thing("beast", (27.0, 56.0, 0.0), 0, 6, 1, 9, 100, 1, 0, name="MazeSoldier")
    r.thing("beast", (0.0, 22.0, 13.8), 270, 15, 3, 0, 100, 1, 1, name="TheSun", target="DaySwitch")

    # Ice secret in Under_Vault + chest behind it!
    r.thing("ice", (5.2, 15.5, -3.5), 0, name="VaultIce")
    r.thing("chest", (9.2, 15.5, -3.5), 180, 3, name="VaultChest")

    # 20 Crystals
    crystals = [
        (-13.0, -31.5, 7.0, 1),   # 1. Overlook west corner
        (13.0, -31.0, 7.0, 1),    # 2. Overlook east corner
        (-14.5, -16.5, 0.0, 1),   # 3. Edge west behind fence
        (14.5, -16.5, 0.0, 1),    # 4. Edge east behind fence
        (-51.0, -18.0, 0.0, 1),   # 5. Moon_Grove dark SW corner
        (-51.0, 3.0, 0.0, 1),     # 6. Moon_Grove NW trunk
        (-55.0, 20.0, 1.5, 1),    # 7. Moon_Shrine rear niche
        (-38.0, 50.5, 5.2, 2),    # 8. Moon_Pond high secret shelf (worth 2!)
        (-49.0, 49.0, 0.0, 1),    # 9. Moon_Pond NW reeds
        (37.5, -21.0, -2.4, 1),   # 10. Seed_Hollow mossy gully floor
        (51.5, -4.0, 4.2, 1),     # 11. Seed_Hollow bluff rear
        (55.5, 31.5, 6.2, 1),     # 12. Swing_Glade bough terrace
        (31.0, 31.0, 2.0, 1),     # 13. Swing_Glade NW root
        (21.0, -12.0, 7.0, 1),    # 14. Canopy_Walk midpoint
        (26.5, 42.0, 0.0, 1),     # 15. Hedge_Maze dead end W
        (52.0, 58.0, 0.0, 1),     # 16. Hedge_Maze dead end NE
        (-12.5, 26.0, -3.5, 1),   # 17. Under_Vault west crystal
        (8.5, 29.0, -3.5, 1),     # 18. Under_Vault east crystal
        (-12.0, 31.5, 7.5, 1),    # 19. Clearing NW rim
        (11.0, 42.5, 7.5, 1),     # 20. Day_Path sunlit ridge
    ]
    for i, (cx, cy, cz, worth) in enumerate(crystals, 1):
        r.thing("crystal", (cx, cy, cz), 0, worth, name=f"Crystal_{i}")

    # Decorative Wood props (mushrooms, ferns, saplings)
    for mx, my, mz in ((-11, -19, 0), (11, -19, 0), (-36, -4, 0), (32, -19, 0), (44, 15, 2), (-8, 20, -3.5)):
        r.thing("figure", (mx, my, mz), mx * 7, 0, -1, 100, 0, 0, name="mushroom")
    for fx, fy, fz in ((-7, -18, 0), (7, -18, 0), (-42, 34, 0), (36, 15, 2), (-9, 13, 7.5), (9, 13, 7.5)):
        r.thing("figure", (fx, fy, fz), fx * 11, 0, -1, 100, 0, 0, name="fern")
    for sx, sy, sz in ((27, -10, 0), (45, -16, 0), (34, 18, 2)):
        r.thing("figure", (sx, sy, sz), sx * 5, 0, -1, 100, 40, 240, name="sapling")

    # Small storytelling vignettes in arrival, huts, and descent (zero collision snagging).
    # Shaft_Gate: braided rug by arrival bed, lone chair facing the moonlit arch, threshold ferns & mushrooms.
    r.thing("figure", (-3.2, -40.2, 7.0), 15, 0, -1, 100, 0, 0, name="rag_rug")
    r.thing("figure", (-4.4, -39.2, 7.0), 42, 0, -1, 100, 0, 0, name="chair")
    r.thing("figure", (4.0, -37.8, 7.0), 210, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (3.5, -38.4, 7.0), 140, 0, -1, 105, 0, 0, name="mushroom")
    r.thing("figure", (-4.2, -37.8, 7.0), 330, 0, -1, 95, 0, 0, name="fern")
    # Watch_Hut: rug, small table set for one with teapot/cup/bowl, and a waiting chair.
    r.thing("figure", (-6.5, -27.2, 0.0), 8, 0, -1, 110, 0, 0, name="rag_rug")
    r.thing("figure", (-3.6, -29.2, 0.0), 90, 0, -1, 95, 0, 0, name="table")
    r.thing("figure", (-3.5, -29.4, 0.78), 35, 0, -1, 100, 0, 0, name="teapot")
    r.thing("figure", (-3.8, -28.9, 0.78), 160, 0, -1, 100, 0, 0, name="cup")
    r.thing("figure", (-3.3, -28.9, 0.78), 0, 0, -1, 100, 0, 0, name="bowl")
    r.thing("figure", (-4.9, -28.8, 0.0), 20, 0, -1, 95, 0, 0, name="chair")
    r.thing("figure", (-9.4, -24.5, 0.0), 60, 0, -1, 95, 0, 0, name="mushroom")
    # Descent: corner ferns & mushrooms on lower landing, clear of stairs.
    r.thing("figure", (-23.6, -16.8, 0.0), 35, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (-23.0, -16.2, 0.0), 110, 0, -1, 100, 0, 0, name="mushroom")
    # Clearing_Bed: rug, chair turned toward the door, book & cup on stone ledge, corner moss cluster.
    r.thing("figure", (-21.8, 5.8, 7.5), 90, 0, -1, 100, 0, 0, name="rag_rug")
    r.thing("figure", (-23.2, 3.6, 7.5), 40, 0, -1, 95, 0, 0, name="chair")
    r.thing("figure", (-23.4, 9.1, 8.22), 20, 0, -1, 110, 0, 0, name="book")
    r.thing("figure", (-22.8, 9.0, 8.22), 140, 0, -1, 100, 0, 0, name="cup")
    r.thing("figure", (-20.0, 3.2, 7.5), 145, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (-20.6, 3.6, 7.5), 75, 0, -1, 110, 0, 0, name="mushroom")
    # West_Entry: corner ferns & mushrooms on mossy bend.
    r.thing("figure", (-23.6, -5.2, 0.0), 320, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (-23.1, -5.6, 0.0), 40, 0, -1, 100, 0, 0, name="mushroom")
    # Moon_Grove: mushrooms set out in an arc facing the Lying Hand's palm, plus root & ferns.
    r.thing("figure", (-38.2, -15.2, 0.0), 210, 0, -1, 125, 0, 0, name="mushroom")
    r.thing("figure", (-39.4, -18.8, 0.0), 150, 0, -1, 115, 0, 0, name="mushroom")
    r.thing("figure", (-42.8, -14.6, 0.0), 280, 0, -1, 110, 0, 0, name="mushroom")
    r.thing("figure", (-46.2, -19.8, 0.0), 30, 0, -1, 115, 0, 0, name="fern")
    r.thing("figure", (-37.6, -17.2, 0.0), 190, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (-49.6, 3.6, 0.0), 120, 0, -1, 105, 0, 0, name="root")
    # Moon_Shrine: lone chair watching the cupped root-hand, mushrooms & ferns framing the plinth.
    r.thing("figure", (-54.8, 13.0, 1.5), 25, 0, -1, 95, 0, 0, name="chair")
    r.thing("figure", (-48.5, 13.4, 1.5), 90, 0, -1, 115, 0, 0, name="mushroom")
    r.thing("figure", (-51.6, 15.2, 1.5), 40, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (-45.4, 15.0, 1.5), 140, 0, -1, 110, 0, 0, name="fern")
    # Pond_Pass: threshold ferns & mushrooms.
    r.thing("figure", (-34.8, 24.8, 0.0), 30, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (-29.2, 24.8, 0.0), 150, 0, -1, 105, 0, 0, name="mushroom")
    # Moon_Pond: cozy chair watching the water beside Bed_Pond, rug, bank ferns & roots.
    r.thing("figure", (-49.2, 39.2, 0.0), 90, 0, -1, 100, 0, 0, name="rag_rug")
    r.thing("figure", (-49.4, 37.2, 0.0), 15, 0, -1, 95, 0, 0, name="chair")
    r.thing("figure", (-48.8, 44.2, 0.0), 330, 0, -1, 115, 0, 0, name="fern")
    r.thing("figure", (-48.2, 43.4, 0.0), 20, 0, -1, 105, 0, 0, name="mushroom")
    r.thing("figure", (-27.8, 34.0, 0.0), 190, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (-27.6, 43.2, 0.0), 140, 0, -1, 105, 0, 0, name="root")
    # Hill_West: lower corner fern & mushroom.
    r.thing("figure", (-21.8, 32.8, 0.0), 40, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (-19.2, 32.8, 0.0), 140, 0, -1, 100, 0, 0, name="mushroom")
    # East_Entry: warm corner fern & mushroom on mossy bend.
    r.thing("figure", (22.7, -10.4, 0.0), 215, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (22.2, -10.8, 0.0), 160, 0, -1, 100, 0, 0, name="mushroom")
    # Seed_Hollow: quiet gardener's corner with bench & bowl watching the gully, plus bluff mushrooms.
    r.thing("figure", (29.4, -21.2, 0.0), 20, 0, -1, 95, 0, 0, name="bench")
    r.thing("figure", (30.5, -20.6, 0.0), 60, 0, -1, 105, 0, 0, name="bowl")
    r.thing("figure", (28.2, -20.2, 0.0), 40, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (31.8, -22.2, 0.0), 130, 0, -1, 105, 0, 0, name="mushroom")
    r.thing("figure", (51.0, -14.2, 4.2), 200, 0, -1, 115, 0, 0, name="mushroom")
    r.thing("figure", (51.2, -10.6, 4.2), 160, 0, -1, 110, 0, 0, name="fern")
    # Swing_Glade: cozy bed-nook rug/chair/table, plus three mushrooms set out watching the swing.
    r.thing("figure", (53.6, 11.4, 2.0), 135, 0, -1, 100, 0, 0, name="rag_rug")
    r.thing("figure", (55.6, 13.0, 2.0), 160, 0, -1, 95, 0, 0, name="chair")
    r.thing("figure", (56.2, 11.8, 2.0), 180, 0, -1, 88, 0, 0, name="table")
    r.thing("figure", (56.1, 11.9, 2.72), 90, 0, -1, 100, 0, 0, name="cup")
    r.thing("figure", (34.8, 16.8, 2.0), 25, 0, -1, 120, 0, 0, name="mushroom")
    r.thing("figure", (33.8, 19.2, 2.0), 10, 0, -1, 110, 0, 0, name="mushroom")
    r.thing("figure", (34.8, 24.4, 2.0), 335, 0, -1, 115, 0, 0, name="mushroom")
    r.thing("figure", (46.8, 14.0, 2.0), 120, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (49.4, 23.2, 6.2), 240, 0, -1, 105, 0, 0, name="fern")
    # Canopy_Walk: edge ferns & mushrooms tucked tight against the walls.
    r.thing("figure", (19.6, -18.0, 7.0), 0, 0, -1, 95, 0, 0, name="fern")
    r.thing("figure", (22.4, -4.0, 7.0), 180, 0, -1, 95, 0, 0, name="mushroom")
    # Hill_East: lower landing corner fern & mushroom.
    r.thing("figure", (20.2, 20.2, 2.0), 45, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (24.8, 20.2, 2.0), 135, 0, -1, 100, 0, 0, name="mushroom")
    # Hedge_Maze: a chair where no chair should be & mushrooms set out like chairs in the NW nook!
    r.thing("figure", (25.4, 59.8, 0.0), 315, 0, -1, 95, 0, 0, name="chair")
    r.thing("figure", (26.4, 60.4, 0.0), 270, 0, -1, 88, 0, 0, name="table")
    r.thing("figure", (26.4, 60.4, 0.72), 45, 0, -1, 100, 0, 0, name="cup")
    r.thing("figure", (25.2, 57.6, 0.0), 45, 0, -1, 120, 0, 0, name="mushroom")
    r.thing("figure", (27.2, 58.4, 0.0), 120, 0, -1, 115, 0, 0, name="mushroom")
    r.thing("figure", (28.6, 59.6, 0.0), 180, 0, -1, 110, 0, 0, name="mushroom")
    r.thing("figure", (26.0, 41.2, 0.0), 35, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (27.6, 40.2, 0.0), 110, 0, -1, 100, 0, 0, name="root")
    r.thing("figure", (51.8, 56.8, 0.0), 220, 0, -1, 115, 0, 0, name="fern")
    r.thing("figure", (51.0, 57.8, 0.0), 250, 0, -1, 110, 0, 0, name="mushroom")
    # Under_Vault: glowing mushroom ring at center, lone chair facing emerald crystal seam, ferns & root.
    for mx, my, myaw in ((-3.6, 24.5, 0), (-2.6, 26.2, 290), (-0.4, 25.8, 220),
                         (-0.5, 23.0, 140), (-2.8, 22.8, 60)):
        r.thing("figure", (mx, my, -3.5), myaw, 0, -1, 120, 0, 0, name="mushroom")
    r.thing("figure", (4.8, 24.5, -3.5), 0, 0, -1, 95, 0, 0, name="chair")
    r.thing("figure", (-11.6, 35.8, -3.5), 320, 0, -1, 115, 0, 0, name="fern")
    r.thing("figure", (-11.2, 10.2, -3.5), 40, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (3.8, 13.4, -3.5), 60, 0, -1, 105, 0, 0, name="root")
    # Day_Path: quiet garden bench looking out across the mist-filled gorge to the House, plus porch flora.
    r.thing("figure", (-6.2, 43.2, 7.5), 85, 0, -1, 95, 0, 0, name="bench")
    r.thing("figure", (-7.6, 43.6, 7.5), 45, 0, -1, 115, 0, 0, name="fern")
    r.thing("figure", (-4.8, 43.8, 7.5), 130, 0, -1, 110, 0, 0, name="mushroom")
    r.thing("figure", (6.8, 43.2, 7.5), 110, 0, -1, 105, 0, 0, name="fern")
    r.thing("figure", (5.8, 43.6, 7.5), 210, 0, -1, 110, 0, 0, name="mushroom")
    r.thing("figure", (-4.0, 55.2, 7.5), 30, 0, -1, 110, 0, 0, name="fern")
    r.thing("figure", (4.0, 55.2, 7.5), 150, 0, -1, 110, 0, 0, name="fern")

    # Goals (HELLO path!)
    r.thing("goal", (0, -25, 7), 90, 1, name="Goal_Look")
    r.thing("goal", (0, -11, 0), 90, 2, name="Goal_Edge")
    r.thing("goal", (0, 16.2, 7.5), 90, 3, name="Goal_Sun", target="DaySwitch")
    r.thing("goal", (0, 54.0, 7.5), 90, 4, name="Goal_House")

    # Bottomless chasm void area under the northern House gorge (z < 1.6)!
    r.thing("area", (0, 50, 1.5), 0, 1700, 380, 120, 2, name="HouseGorgeVoid")

    # Room acoustics & ambient hums (audio.h: ROOM_WOOD=7, ROOM_SMALL=1, ROOM_SEA_CAVE=6, ROOM_SHAFT=3)
    r.thing("room", (0, -42, 8), 0, 3, name="Ac_Shaft")
    r.thing("room", (-6.5, -27, 2), 0, 1, name="Ac_Hut")
    r.thing("room", (0, -13, 4), 0, 7, name="Ac_Valley")
    r.thing("room", (0, 16, 10), 0, 7, name="Ac_Clearing")
    r.thing("room", (-38, 40, 4), 0, 6, name="Ac_Pond")
    r.thing("room", (-2, 24, -1), 0, 6, name="Ac_Vault")
    r.thing("sound", (0, -46, 9), 0, 1, 140, 18, name="Hum_Shaft")
    r.thing("sound", (-38, 40, 1), 0, 0, 150, 22, name="Hum_Pond")
    r.thing("sound", (0, 16.5, 9.5), 0, 6, 175, 28, name="Hum_SunShell")
    r.thing("sound", (0, 55.2, 10.5), 0, 9, 130, 32, name="Hum_HouseFar")


def build(r):
    """Build the Wood That Was Told."""
    r.emit("ambient", 0.06, 0.055, 0.132)
    r.glow("moss_violet", (0.60, 0.20, 1.05))
    r.glow("shell_lit", (0.33, 1.48, 0.75))
    r.glow("sun_shell", (0.28, 1.45, 0.55))
    r.glow("crystal_green", (0.26, 1.65, 0.65))
    r.glow("window_warm", (2.10, 1.25, 0.42))

    r.storeys = {"under": -2, "floor": 1, "hill": 5, "clearing": 8}
    r.sections = {"center": ("x", 0), "valley": ("y", -13), "clearing": ("y", 22)}

    with r.palette("wood"):
        _carve_all(r)
        _decorate_valley_and_clearing(r)
        _decorate_west_and_pond(r)
        _decorate_east_swing_and_maze(r)
        _decorate_under_and_day_path(r)
        _place_marks(r)
