"""The Sea That Was Told (sea): a vast cavern of frozen green-stone waves,
marble sand, giant shells, a wooden pier, a crimson paper-coral reef, a
sunken toy wreck, a tide-borne stone ship, an inverted white-limewash
lighthouse hanging from the ceiling, a deep basin for the great fish, and
a threshold into the House.
"""

import math
import numpy as np
from kit import ADD, BOTH, CLEAR, FLOW, GLOW, WATER, ring

# Colour palette: cold turquoise/teal sea light against warm amber and coral.
AMBER = (1.8, 1.02, 0.36)
AMBER_BIG = (3.4, 1.95, 0.72)
AMBER_HUGE = (6.4, 3.5, 1.18)
WARM_SOFT = (1.45, 0.88, 0.38)
HOUSE_WARM = (1.95, 1.18, 0.56)
TURQ = (0.35, 1.65, 1.55)
TURQ_BIG = (1.8, 6.4, 6.0)
TURQ_HUGE = (3.0, 10.2, 9.4)
SEA_MIST = (0.55, 2.3, 2.5)
DEEP_TEAL = (0.35, 1.3, 1.6)
CORAL_GLOW = (4.2, 1.25, 0.68)
SKY_SIGN = (0.65, 1.3, 2.5)
MOON_COLD = (0.95, 1.12, 2.35)
CRYSTAL = (0.25, 1.95, 1.0)


def oct_plan(cx, cy, radius, sides=8, phase=22.5):
    """Return a centered regular polygon in plan for towers and chambers."""
    return ring((cx, cy), radius, sides, phase)


def mapped_panel(r, at, yaw, width, height, mat, flags=0, lux=0.5, tex_size=128, inset=0):
    """Map a picture facing local -y, optionally omitting its transparent border."""
    hw = width * 0.5
    with r.at(at, yaw):
        # Local origin sits at the top-left corner of the panel so (0, 0) maps cleanly.
        with r.at((-hw, 0, height)):
            x, z = width * inset / tex_size, height * inset / tex_size
            r.poly(
                [(x, 0, -z), (width - x, 0, -z), (width - x, 0, z - height), (x, 0, z - height)],
                mat,
                flags,
                lux=lux,
                density=(tex_size / width, tex_size / height),
                offset=(0, 0),
            )


def frieze_strip(r, at, yaw, length, height, mat="lime_trim_3", lux=1, v_span=32):
    """Paint a repeating frieze band facing local -y, anchored at bottom center."""
    hl = length * 0.5
    with r.at(at, yaw):
        with r.at((-hl, 0, height)):
            r.poly(
                [(0, 0, 0), (length, 0, 0), (length, 0, -height), (0, 0, -height)],
                mat,
                0,
                lux=lux,
                density=(64, v_span / height),
                offset=(0, 0),
            )


def door_surround(r, at, yaw, width, height, jamb=0.52, lintel=0.58, mat="shell", lintel_mat=None):
    """Paint a non-solid flush doorway frame facing local -y so door throats stay 100% clear."""
    hw = width * 0.5
    lm = lintel_mat or mat
    with r.at(at, yaw):
        r.poly([(-hw - jamb, 0, height), (-hw, 0, height), (-hw, 0, 0), (-hw - jamb, 0, 0)], mat, lux=1)
        r.poly([(hw, 0, height), (hw + jamb, 0, height), (hw + jamb, 0, 0), (hw, 0, 0)], mat, lux=1)
        r.poly([(-hw - jamb, 0, height + lintel), (hw + jamb, 0, height + lintel),
                (hw + jamb, 0, height), (-hw - jamb, 0, height)], lm, lux=1)


def floor_runner(r, a, b, width, mat="hull_planks", lift=0.05, lux=1):
    """Lay an upward-facing non-solid walkway strip lifted cleanly above a floor or ramp."""
    dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    horiz = math.hypot(dx, dy)
    rx, ry = (dy / horiz) * (width * 0.5), (-dx / horiz) * (width * 0.5)
    # Clockwise order from above [la, lb, rb, ra] guarantees an upward (+z) lit normal.
    la = (a[0] - rx, a[1] - ry, a[2] + lift)
    lb = (b[0] - rx, b[1] - ry, b[2] + lift)
    rb = (b[0] + rx, b[1] + ry, b[2] + lift)
    ra = (a[0] + rx, a[1] + ry, a[2] + lift)
    r.poly([la, lb, rb, ra], mat, lux=lux, along=(dx, dy, dz))


def sea_window(r, at, yaw, width, height, mat="window_sea", frame_mat="shell", glow=True):
    """Place a flush-framed sea-lit lattice window against a wall, facing local -y (non-solid)."""
    hw = width * 0.5
    fw = 0.14
    with r.at(at, yaw):
        # Four crisp non-solid frame strips give sharp relief at 5 faces total and zero snag risk.
        r.poly([(-hw - fw, -0.04, 0.02), (hw + fw, -0.04, 0.02),
                (hw + fw, -0.04, -fw), (-hw - fw, -0.04, -fw)], frame_mat, lux=1)
        r.poly([(-hw - fw, -0.04, height + fw), (hw + fw, -0.04, height + fw),
                (hw + fw, -0.04, height), (-hw - fw, -0.04, height)], frame_mat, lux=1)
        r.poly([(-hw - fw, -0.04, height), (-hw, -0.04, height),
                (-hw, -0.04, 0.02), (-hw - fw, -0.04, 0.02)], frame_mat, lux=1)
        r.poly([(hw, -0.04, height), (hw + fw, -0.04, height),
                (hw + fw, -0.04, 0.02), (hw, -0.04, 0.02)], frame_mat, lux=1)
        mapped_panel(r, (0, -0.02, 0), 0, width, height, mat, GLOW if glow else 0, lux=1)


def tunnel_rib(r, at, yaw, width, height, depth=0.32, thick=0.24, mat="timber", sides=8):
    """Paint a curved non-solid arch rib hugging a round tunnel profile so nothing snags players."""
    hw = width * 0.5
    hd = depth * 0.5
    rise = min(hw, height * 0.88)
    spring = height - rise
    # Outer ring sits flush on the tunnel wall; inner ring steps inward by thick.
    outer = [(-hw, 0.0)]
    inner = [(-hw + thick, 0.0)]
    for k in range(sides + 1):
        t = math.pi * k / sides
        c, s = -math.cos(t), math.sin(t)
        outer.append((hw * c, spring + rise * s))
        inner.append(((hw - thick) * c, spring + (rise - thick) * s))
    outer.append((hw, 0.0))
    inner.append((hw - thick, 0.0))
    with r.at(at, yaw):
        for i in range(len(outer) - 1):
            a0, a1 = outer[i], outer[i + 1]
            b0, b1 = inner[i], inner[i + 1]
            # Front face (-y), back face (+y), and inner soffit strip.
            r.poly([(a0[0], -hd, a0[1]), (a1[0], -hd, a1[1]), (b1[0], -hd, b1[1]), (b0[0], -hd, b0[1])], mat, lux=1)
            r.poly([(a0[0], hd, a0[1]), (a1[0], hd, a1[1]), (b1[0], hd, b1[1]), (b0[0], hd, b0[1])][::-1], mat, lux=1)
            r.poly([(b0[0], -hd, b0[1]), (b1[0], -hd, b1[1]), (b1[0], hd, b1[1]), (b0[0], hd, b0[1])], mat, lux=1)


def hull_arch(r, at, yaw, width, height, depth=0.45, mat="wave_stone", crown_mat="shell", leg_w=0.42, knee=1.1):
    """Build a three-sided hull-ribbed arch frame with canted knees, centred on the floor."""
    hw = width * 0.5
    hd = depth * 0.5
    with r.at(at, yaw):
        for sx in (-1, 1):
            x0 = sx * hw if sx < 0 else sx * hw - leg_w
            x1 = x0 + leg_w
            r.block((x0, -hd, 0), (x1, hd, height - knee), mat, lux=1)
            r.beam((sx * (hw - leg_w * 0.5), 0, height - knee - 0.1),
                   (sx * (hw - leg_w - knee * 0.9), 0, height - 0.12),
                   depth * 0.85, leg_w * 0.85, mat=crown_mat, lux=1)
        r.block((-hw + leg_w * 0.3, -hd, height - 0.38), (hw - leg_w * 0.3, hd, height), crown_mat, lux=1)


def net_frame(r, at, yaw, width, height):
    """Place a timber drying rack draped with empty fishing-net webbing, facing local -y."""
    hw = width * 0.5
    with r.at(at, yaw):
        r.block((-hw - 0.09, -0.18, 0), (-hw + 0.09, 0.0, height), "timber", lux=1)
        r.block((hw - 0.09, -0.18, 0), (hw + 0.09, 0.0, height), "timber", lux=1)
        r.block((-hw - 0.16, -0.20, height - 0.14), (hw + 0.16, 0.02, height + 0.04), "timber", lux=1)
        r.poly(
            [(-hw, -0.09, height - 0.14), (hw, -0.09, height - 0.14),
             (hw, -0.09, 0.32), (-hw, -0.09, 0.32)],
            "web", CLEAR | BOTH, lux=1, density=(128 / width, 128 / (height - 0.46)),
        )


def upturned_boat_piece(r, at, yaw, length=4.2, beam=1.6, height=1.1):
    """Sculpt a small boat hull hung upside down from ceiling rafters (deck up, keel down)."""
    hl = length * 0.5
    hb = beam * 0.5
    with r.at(at, yaw):
        # Tapered hull prism with keel ridge pointing downward.
        top = [(-hb, -hl * 0.65, height), (hb, -hl * 0.65, height),
               (hb * 0.85, hl * 0.45, height), (0, hl, height),
               (-hb * 0.85, hl * 0.45, height)]
        keel = [(-hb * 0.38, -hl * 0.55, 0.22), (hb * 0.38, -hl * 0.55, 0.22),
                (hb * 0.25, hl * 0.35, 0.12), (0, hl * 0.88, 0.45),
                (-hb * 0.25, hl * 0.35, 0.12)]
        r.hull(top + keel, {"wall": "hull_planks", "floor": "hull_planks", "ceiling": "timber"}, lux=1)
        r.beam((0, -hl * 0.58, 0.14), (0, hl * 0.78, 0.22), 0.14, 0.16, mat="timber", lux=1)


def floating_anchor(r, at, yaw, scale=1.0):
    """Sculpt a stone-and-iron anchor hanging upside down as if floating upward."""
    s = scale
    with r.at(at, yaw):
        # Shank pointing upward with flukes at the top and ring at the bottom.
        r.block((-0.09 * s, -0.09 * s, 0), (0.09 * s, 0.09 * s, 2.2 * s), "iron_plate", lux=1)
        r.block((-0.78 * s, -0.08 * s, 0.35 * s), (0.78 * s, 0.08 * s, 0.53 * s), "timber", lux=1)
        for sx in (-1, 1):
            r.beam((0, 0, 2.1 * s), (sx * 0.82 * s, 0, 1.55 * s), 0.16 * s, 0.14 * s, mat="iron_plate", lux=1)
            r.beam((sx * 0.82 * s, 0, 1.55 * s), (sx * 0.96 * s, 0, 1.18 * s), 0.22 * s, 0.10 * s, mat="iron_rust", lux=1)


def door_leaf(r, name, at, yaw, width, height, thick, mat, flags=0, single_span=True):
    """Create a centered moving door leaf piece aligned to a doorway throat."""
    with r.at(at, yaw), r.piece(name, (0, 0, 0), moves=True):
        w = width * 0.5
        t = thick * 0.5
        if single_span:
            r.block((-w, -t, 0), (w, t, height), "iron_plate", lux=1)
            mapped_panel(r, (0, -t - 0.01, 0), 0, width, height, mat, flags, lux=1)
            mapped_panel(r, (0, t + 0.01, 0), 180, width, height, mat, flags, lux=1)
        else:
            r.block((-w, -t, 0), (w, t, height), mat, flags=flags, lux=1)


def coral_fan(r, x, y, z, width, height, phase=12):
    """Place a crossed upright coral-paper cutout anchored at its root."""
    for ang in (phase, phase + 90):
        with r.at((x, y, z), ang):
            hw = width * 0.5
            with r.at((-hw, 0, height)):
                r.poly(
                    [(0, 0, 0), (width, 0, 0), (width, 0, -height), (0, 0, -height)],
                    "coral_paper",
                    CLEAR | BOTH,
                    lux=1,
                    density=(128 / width, 128 / height),
                    offset=(0, 0),
                )


def sculpted_wave(r, x0, x1, y0, y1, height, depth, profile, *, distant=False):
    """Sweep a curled breaker between two points in plan.

    The section runs up the back, over the crown and back into the hollow.
    Scaling the entire section at each station keeps adjacent edges parallel,
    so that even a bending, tapering fold can be drawn with one quad.
    """
    dx, dy = x1 - x0, y1 - y0
    length = math.hypot(dx, dy)
    nx, ny = dy / length, -dx / length
    side = 0 if abs(dy) > abs(dx) else (1 if x0 < 0 else -1)
    # Bring the wall below the curl out to the solid's front. At low
    # tide even a swimmer on the bed can see above the waterline, so
    # the wall must rise all the way to the underside of the lip.
    front = 1.62
    section = [(-1, 0), (-.90, .68), (.19, .94), (1, 1),
               (front, .93), (1.87, .74), (1.14, .86), (front, .76), (front, 0)]
    # On the skyline a long back and a painted strip suffice. Only the
    # two nearest waves need the end of the curl in cross-section.
    if distant:
        section = [section[i] for i in (0, 3, 4, 5, 7, 8)]
    crest = 1 if distant else 3
    high_tide = 4
    bed = -6.2 - high_tide
    last = None
    for t, scale, drift in profile:
        row = []
        for across, rise in section:
            offset = depth * (drift + scale * across)
            # Break toward the pier. The nose reaches past the foot of the
            # wave, leaving a ribbon of shadow between lit ridges.
            x = x0 + dx * t + nx * offset + side * depth * scale * (across - .25)
            y = y0 + dy * t + ny * offset
            z = bed + (height + high_tide) * scale * rise
            row.append((x, y, z))
        if last:
            # A solid from crown straight to bed leaves no moving undercut
            # to trap a swimmer. At high tide the bed is four metres lower
            # in the piece's frame than it is at the middle tide.
            hull = []
            for edge in (last, row):
                for i in (0, crest + 1):
                    hull.append((*edge[i][:2], bed))
                hull.extend(edge[1:crest + 2])
            r.hull(list(dict.fromkeys(hull)), dict.fromkeys(("wall", "ceiling", "floor")))
            for i in range(len(section) - 1):
                # A zero-height station closes to a point on the bed.
                points = list(dict.fromkeys([last[i], row[i], row[i+1], last[i+1]]))
                along = np.subtract(row[i], last[i])
                mat = "ice" if i == crest else "wave_stone"
                r.poly(points, mat, density=(9, 14), along=along, lux=2)
        last = row
    if not distant and profile[-1][1]:
        # Cover the cut end from the bed to the crown. The triangle
        # stops at the inner corner of the curl to keep the panels convex.
        for i, panel in enumerate(((0, 8, 7, 1), (1, 7, 6, 2), (2, 6, 3), (3, 6, 5, 4))):
            r.poly([row[k] for k in panel], "ice" if i == crest else "wave_stone",
                   density=(15, 24), along=np.subtract(row[i+1], row[i]), lux=2)


def build_ship(r):
    """The wake travels on the same piece as the hull, sails and cabins."""
    with r.at((-7.8, 5.2, 3.8), -34), r.piece("Ship", (0, 0, 0), moves=True, near_first=(0, 0, 3.2)):
        keel_bow = [(-1.3, -1.0, -1.5), (1.3, -1.0, -1.5), (1.5, 2.2, -1.2), (0.0, 6.2, -0.4)]
        deck_bow = [(-2.6, -1.0, 1.3), (2.6, -1.0, 1.3), (2.7, 2.4, 1.5), (0.0, 7.6, 2.2)]
        r.hull(keel_bow + deck_bow, {"wall": "wave_stone", "floor": "hull_planks", "ceiling": "wave_stone"}, lux=1)

        keel_stern = [(-1.6, -5.4, -1.2), (1.6, -5.4, -1.2), (1.3, -1.0, -1.5), (-1.3, -1.0, -1.5)]
        deck_stern = [(-2.5, -5.8, 1.6), (2.5, -5.8, 1.6), (2.6, -1.0, 1.3), (-2.6, -1.0, 1.3)]
        r.hull(keel_stern + deck_stern, {"wall": "hull_planks", "floor": "hull_planks", "ceiling": "wave_stone"}, lux=1)

        # A green fold of the swell is caught under the keel.
        for sign in (-1, 1):
            edge = []
            for y, z, width in ((-8, -4.7, .2), (-4, -.55, 1.7), (1, -.06, 2), (6, -.48, .1)):
                edge.append([(sign * width, y, z), (sign * (width + 1.2), y, z - .55),
                             (sign * (width + 3), y, -5.55)])
            for a, b in zip(edge, edge[1:]):
                for i in (0, 1):
                    for tri in ([a[i], b[i], b[i+1]], [a[i], b[i+1], a[i+1]]):
                        r.poly(tri, "wave_stone", BOTH, density=16, lux=2)

        # Stern quarterdeck cabin with warm glowing windows & stern lantern.
        r.block((-2.35, -5.7, 1.5), (2.35, -2.5, 3.25), "hull_planks", lux=1)
        r.poly([(-1.7, -5.74, 2.88), (1.7, -5.74, 2.88), (1.7, -5.74, 2.02), (-1.7, -5.74, 2.02)], "window_warm", GLOW, lux=1)
        r.poly([(2.38, -3.2, 2.82), (2.38, -5.0, 2.82), (2.38, -5.0, 2.02), (2.38, -3.2, 2.02)], "window_warm", GLOW, lux=1)
        r.block((-0.24, -6.45, 3.3), (0.24, -5.95, 3.85), "window_warm", flags=GLOW, lux=1)

        # Raised forecastle bow deck (Silent Scene 5 stands here!) & bowsprit with jib.
        r.prism([(-2.2, 2.4), (2.2, 2.4), (0.0, 7.2)], 1.4, 2.35, "sand_marble", lux=1)
        r.beam((0, 5.6, 2.1), (0, 10.2, 4.3), 0.24, mat="timber", lux=1)
        r.poly([(0, 9.6, 4.1), (0, 3.2, 7.8), (0, 3.2, 3.2)], "lighthouse_white", BOTH, lux=1)

        # Twin masts + billowing 3-panel curved stone sails.
        for my, mh, sw in ((-0.8, 9.6, 5.4), (2.5, 7.6, 4.0)):
            r.block((-0.18, my - 0.18, 1.3), (0.18, my + 0.18, 1.5 + mh), "timber", lux=1)
            r.beam((-sw * 0.55, my + 0.22, 1.5 + mh - 0.8), (sw * 0.55, my + 0.22, 1.5 + mh - 0.8), 0.18, mat="timber", lux=1)
            w = sw * 0.5
            zs = (3.6, 5.4, 1.5 + mh - 2.2, 1.5 + mh - 0.85)
            ys = (my + 0.28, my + 1.25, my + 1.22, my + 0.28)
            for k in range(3):
                r.poly(
                    [(-w, ys[k + 1], zs[k + 1]), (w, ys[k + 1], zs[k + 1]),
                     (w, ys[k], zs[k]), (-w, ys[k], zs[k])],
                    "lighthouse_white", BOTH, lux=1,
                )


def entry_and_stairs(r):
    """Shaft landing, High Overlook (the great view), and cliff descent stairs."""
    # Shaft_Landing (z=12..17.5): damp arrival chamber with child-sized 18cm steps and bolted shaft gate.
    with r.zone("Shaft_Landing", (0, -32.5, 14)):
        r.box((-4.5, -36, 12), (4.5, -29, 17.5), {"wall": "rock_rough", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Shaft_Trim", (0, -32.5, 14)):
            # Three child-sized worn entrance steps (18 cm risers) at the south shaft wall.
            for k in range(3):
                r.block((-2.2, -36.0, 12.0), (2.2, -34.9 - k * 0.34, 12.0 + 0.18 * (k + 1)), "sand_marble", lux=1)
            # Blind arch framing the shaft arrival on the south wall, with guide timbers and frieze.
            r.block((-2.5, -36.0, 12.0), (-2.1, -35.45, 16.4), "wave_stone", lux=1)
            r.block((2.1, -36.0, 12.0), (2.5, -35.45, 16.4), "wave_stone", lux=1)
            r.block((-2.6, -36.0, 16.2), (2.6, -35.35, 16.9), "shell", lux=1)
            r.block((-1.15, -36.0, 12.54), (-0.95, -35.78, 15.25), "timber", lux=1)
            r.block((0.95, -36.0, 12.54), (1.15, -35.78, 15.25), "timber", lux=1)
            # The way back up: planks between the timbers, as in the Wood.
            r.poly([(-0.95, -35.93, 15.0), (0.95, -35.93, 15.0), (0.95, -35.93, 12.54), (-0.95, -35.93, 12.54)][::-1],
                   "door_mine", density=(128 / 1.9, 128 / 2.46), offset=(64, 128), along=(1, 0, 0), lux=2)
            frieze_strip(r, (0, -35.94, 15.25), 180, 4.2, 0.72, "lime_trim_3")
            # Curved hull-ribbed ceiling frames and low timber tide-mark skirting on side walls.
            hull_arch(r, (0, -33.4, 12.0), 0, 9.0, 5.5, depth=0.45, mat="wave_stone", crown_mat="timber", leg_w=0.40, knee=1.15)
            hull_arch(r, (0, -30.5, 12.0), 0, 9.0, 5.5, depth=0.45, mat="wave_stone", crown_mat="timber", leg_w=0.40, knee=1.15)
            r.block((-4.5, -35.8, 12.0), (-4.34, -29.2, 13.1), "hull_planks", lux=1)
            r.block((4.34, -35.8, 12.0), (4.5, -29.2, 13.1), "hull_planks", lux=1)
            # Flush shell surround around Door_Shaft (non-solid poly so doorway throat stays 100% clear).
            r.poly([(-2.2, -29.03, 16.45), (-1.65, -29.03, 16.45), (-1.65, -29.03, 12.0), (-2.2, -29.03, 12.0)], "shell", lux=1)
            r.poly([(1.65, -29.03, 16.45), (2.2, -29.03, 16.45), (2.2, -29.03, 12.0), (1.65, -29.03, 12.0)], "shell", lux=1)
            r.poly([(-2.25, -29.03, 16.45), (2.25, -29.03, 16.45), (2.25, -29.03, 15.88), (-2.25, -29.03, 15.88)], "shell", lux=1)
            frieze_strip(r, (0, -29.04, 16.55), 0, 8.2, 0.68, "lime_trim_3")
            # Stone bench tucked against west wall for whoever paused before the sea.
            r.block((-4.34, -34.7, 12.0), (-3.55, -32.2, 12.48), "shell", lux=1)
        r.chain((-2.35, -35.4, 17.5), 4.6)
        r.chain((2.35, -35.4, 17.5), 4.6)
        r.thing("start", (0, -33.0, 12), 90, name="Entry")
        r.hanging_lamp((0, -32.5, 17.5), 1.4, AMBER, 10, style=1)
        r.lamp((1.4, -35.0, 14.2), (.13, .74, .99), 5)
        r.lamp((-.7, -28.9, 13.6), (.78, .43, .12), 5)

    r.doorway((0, -28.5, 12), 3.0, 3.8, 1.0, "Entry_Throat", door=1, shape="round", frame=False)
    door_leaf(r, "Door_Shaft", (0, -28.5, 12), 0, 2.9, 3.7, 0.22, "door_order")

    # High_Overlook (z=12..19.5): dark carved foreground framing the luminous Great Sea.
    with r.zone("High_Overlook", (0, -24.5, 14.5)):
        r.box((-7, -28, 12), (7, -21, 19.5), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Overlook_Frame", (0, -21.5, 15)):
            r.block((-7.0, -22.2, 12.0), (-5.4, -21.0, 19.5), "wave_stone", lux=1)
            r.block((5.4, -22.2, 12.0), (7.0, -21.0, 19.5), "wave_stone", lux=1)
            r.block((-7.0, -25.2, 18.8), (7.0, -24.4, 19.5), "wave_stone", lux=1)
            r.block((-5.5, -21.5, 12.0), (5.5, -21.0, 12.44), "sand_marble", lux=1)
            r.block((-5.3, -21.6, 12.44), (-4.7, -21.0, 13.25), "shell", lux=1)
            r.block((4.7, -21.6, 12.44), (5.3, -21.0, 13.25), "shell", lux=1)
            r.beam((-5.4, -21.6, 15.7), (-4.6, -21.6, 15.7), 0.14, mat="iron_plate", lux=1)
            r.block((-4.75, -21.78, 15.15), (-4.38, -21.42, 15.65), "window_warm", flags=GLOW, lux=1)
            r.block((4.8, -27.5, 12.0), (6.5, -26.5, 12.55), "shell", lux=1)
        r.lamp((-4.2, -22.4, 15.3), AMBER_BIG, 10)
        r.lamp((4.5, -25.0, 16.5), DEEP_TEAL, 10)
        r.lamp((5.8, -26.2, 13.4), CRYSTAL, 5)

    r.doorway((0, -20.5, 12), 10.8, 6.8, 1.0, "Vista_Arch", shape="round", frame=False)

    with r.at((7.5, -24.5, 12), -90):
        r.doorway((0, 0, 0), 2.8, 3.8, 1.0, "To_Cliff_Stair", shape="round", frame=False)
    with r.at((-7.5, -24.5, 12), 90):
        r.doorway((0, 0, 0), 2.8, 3.8, 1.0, "West_Shortcut", door=2, shape="round", frame=False)
    door_leaf(r, "Door_West_Short", (-7.5, -24.5, 12), 90, 2.7, 3.6, 0.16, "gate_iron", CLEAR | BOTH, single_span=False)

    # Cliff_Stair_Upper (z=12 down to z=6, x=8..14, y=-36..-21).
    with r.zone("Cliff_Stair_Upper", (11, -28, 10)):
        r.box((8, -36, 6), (14, -21, 17.5), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Cliff_Upper_Base", (11, -28, 9)):
            r.block((8, -26, 6), (14, -21, 12), "wave_stone", lux=1)
            # Fill the ramp solidly full-width to z=6 so nothing can crouch underneath or wedge at walls.
            r.hull([(x, y, z) for x in (8.0, 14.0)
                    for y, z in ((-26.0, 12.0), (-33.0, 6.0), (-26.0, 6.0))], "sand_marble", lux=1)
            # Full hull-ribbed arch frames stepping down the descent (legs rooted cleanly to floor/ramp).
            for ry, rz, base_z in ((-24.0, 17.5, 12.0), (-29.0, 15.2, 6.0), (-33.5, 12.4, 6.0)):
                hull_arch(r, (11.0, ry, base_z), 0, 6.0, rz - base_z, depth=0.48, mat="wave_stone", crown_mat="shell", leg_w=0.38, knee=0.95)
            # Sloped baluster handrails hugging the side walls (rail & foot are in the balusters picture).
            for bx in (8.24, 13.76):
                r.poly(
                    [(bx, -26.0, 12.82), (bx, -33.0, 6.82), (bx, -33.0, 6.0), (bx, -26.0, 12.0)],
                    "balusters", CLEAR | BOTH, lux=1, density=(64, 118), along=(0, -7, -6),
                )
            # Tall glowing sea-slit windows on the west (seaward) cliff wall.
            sea_window(r, (8.04, -27.2, 11.8), 90, 1.35, 2.75)
            sea_window(r, (8.04, -31.2, 8.6), 90, 1.35, 2.75)
            # High tide-mark cornice and wave frieze along the east wall (2.3 m headroom, zero crouch trap).
            r.block((13.78, -26.0, 14.35), (14.0, -21.2, 14.55), "shell", lux=1)
            frieze_strip(r, (13.94, -23.6, 13.62), -90, 4.6, 0.65, "lime_trim_3")
            frieze_strip(r, (13.94, -34.5, 9.8), -90, 2.6, 0.62, "lime_trim_3")
            # Focal niche on the south landing wall (y=-36) facing the player as they descend.
            r.block((9.55, -36.0, 6.0), (12.45, -35.45, 6.42), "shell", lux=1)
            r.block((9.45, -36.0, 6.0), (9.85, -35.55, 10.1), "shell", lux=1)
            r.block((12.15, -36.0, 6.0), (12.55, -35.55, 10.1), "shell", lux=1)
            r.block((9.35, -36.0, 9.9), (12.65, -35.45, 10.45), "shell", lux=1)
            frieze_strip(r, (11.0, -35.94, 9.2), 180, 2.3, 0.65, "lime_trim_3")
            # Fork distinction: coral fan peeking right by east shortcut gate (clear of doorway!).
            coral_fan(r, 13.45, -35.65, 6.0, 1.25, 1.9, phase=22)
        r.lamp((11, -23.5, 15.2), AMBER_BIG, 10)
        r.lamp((11, -30.0, 12.0), WARM_SOFT, 9, style=1)
        r.lamp((11, -34.4, 9.2), SEA_MIST, 10)
        r.lamp((13.4, -34.8, 7.8), CORAL_GLOW, 5)

    with r.at((14.5, -34.5, 6), -90):
        r.doorway((0, 0, 0), 2.8, 3.6, 1.0, "Coral_Shortcut", door=3, shape="round", frame=False)
    door_leaf(r, "Door_Coral_Short", (14.5, -34.5, 6), -90, 2.7, 3.5, 0.16, "gate_iron", CLEAR | BOTH, single_span=False)

    with r.at((7.5, -34.5, 6), 90):
        r.doorway((0, 0, 0), 3.0, 3.8, 1.0, "Mid_Landing", shape="round", frame=False)

    # Cliff_Stair_Lower: runs west underneath High_Overlook from z=6 down to z=0.
    with r.zone("Cliff_Stair_Lower", (-5.5, -28, 3)):
        r.box((-8, -37, 0), (7, -32, 10.5), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        r.box((-8, -32, 0), (-3, -21, 6.0), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Cliff_Lower_Ramp", (0, -34.5, 3)):
            r.block((4.5, -37, 0), (7, -32, 6), "wave_stone", lux=1)
            # Fill the ramp solidly full-width down to z=0 so no crouching player can wedge beneath it.
            r.hull([(x, y, z) for y in (-37.0, -32.0)
                    for x, z in ((4.5, 6.0), (-4.0, 0.0), (4.5, 0.0))], "sand_marble", lux=1)
            # Ship-hull timber ribs stepping down the ramp (legs rooted cleanly to z=0) and plank wainscoting.
            for rx in (3.2, -0.4, -3.8):
                hull_arch(r, (rx, -34.5, 0.0), 90, 5.0, 10.5, depth=0.42, mat="timber", crown_mat="shell", leg_w=0.34, knee=1.0)
            r.block((-7.9, -37.0, 0.0), (-3.8, -36.85, 1.35), "hull_planks", lux=1)
            # Boat-builder's chocks tucked in the southwest bend corner (clear of x=-5.5 path!).
            r.block((-7.85, -36.6, 0.0), (-6.85, -34.2, 0.28), "timber", lux=1)
            # North approach to Beach_Gate: sand laid in neat side rows, shell arches, wave friezes.
            for ry in (-29.4, -24.4):
                hull_arch(r, (-5.5, ry, 0.0), 0, 5.0, 6.0, depth=0.38, mat="wave_stone", crown_mat="shell", leg_w=0.34, knee=0.85)
            # Low raked sand curbs hugging the side margins (leaving 3.6 m clean centre walk).
            r.block((-7.92, -31.8, 0.0), (-7.35, -22.2, 0.14), "sand_marble", lux=1)
            r.block((-3.65, -31.8, 0.0), (-3.08, -22.2, 0.14), "sand_marble", lux=1)
            floor_runner(r, (-5.5, -31.8, 0.0), (-5.5, -21.4, 0.0), 2.0, "hull_planks", lift=0.04)
            frieze_strip(r, (-7.94, -26.5, 2.65), 90, 9.6, 0.62, "lime_trim_3")
            frieze_strip(r, (-3.06, -26.5, 2.65), -90, 9.6, 0.62, "lime_trim_3")
            # Flush shell portal frame around Beach_Gate (non-solid poly so doorway throat stays clear).
            r.poly([(-7.95, -21.03, 4.85), (-7.42, -21.03, 4.85), (-7.42, -21.03, 0.0), (-7.95, -21.03, 0.0)], "shell", lux=1)
            r.poly([(-3.58, -21.03, 4.85), (-3.05, -21.03, 4.85), (-3.05, -21.03, 0.0), (-3.58, -21.03, 0.0)], "shell", lux=1)
            r.poly([(-7.95, -21.03, 4.85), (-3.05, -21.03, 4.85), (-3.05, -21.03, 4.28), (-7.95, -21.03, 4.28)], "shell", lux=1)
        r.lamp((3, -34.5, 9.0), AMBER_BIG, 10, style=2)
        r.lamp((-6.4, -35.2, 2.4), AMBER, 8)
        r.lamp((-5.5, -25.0, 4.2), SKY_SIGN, 10)

    r.doorway((-5.5, -20.5, 0), 3.6, 4.2, 1.0, "Beach_Gate", shape="round", frame=False)


def sea_cavern(r):
    """The vast central Sea Cavern: vaulted roof, Beach, Shells, Pier, Waves, Water, Ship."""
    with r.zone("Sea_Main", (0, 8, 6)):
        r.box(
            (-28, -20, -6), (28, 40, 24),
            {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"},
            density=12, lux=4,
        )

        # Solid Marble Beach terrace (south y=-20..-11, z=0) & East coastal shelf (x=+19..+28, z=0).
        r.box((-28, -20, -6), (28, -11, 0), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, op="add", density=32, lux=2)
        r.box((19, -11, -6), (28, 40, 0), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, op="add", density=32, lux=2)

        # Solid rock headlands on east & west cliffs screen side-wing portals cleanly from High_Overlook!
        # (Reduces Great View visible zones from 10 down to ~4-5!)
        r.box((25.0, -10.0, 0.0), (28.0, -7.2, 10.0), "wave_stone", op="add", density=32, lux=2)
        r.box((25.0, 10.0, 0.0), (28.0, 13.5, 12.0), "wave_stone", op="add", density=32, lux=2)
        r.box((-28.0, 6.0, -6.0), (-24.65, 11.5, 12.0), "wave_stone", op="add", density=32, lux=2)

        # Vaulted cavern ceiling ribs & Basin Sea-Mouth flanking sea-stacks as ONE fixed piece.
        with r.piece("Cavern_Ribs", (0, 10, 20)):
            ry = 10
            r.block((-28, ry - 1.2, 21.8), (28, ry + 1.2, 24.0), "wave_stone", density=32, lux=2)
            for sx in (-1, 1):
                r.hull(
                    [(sx * 28, ry - 1.2, 14.5), (sx * 28, ry + 1.2, 14.5),
                     (sx * 28, ry - 1.2, 21.8), (sx * 28, ry + 1.2, 21.8),
                     (sx * 16, ry - 1.2, 21.8), (sx * 16, ry + 1.2, 21.8)],
                    "wave_stone", density=32, lux=2,
                )
            for sx in (-7.5, 10.5):
                r.prism(oct_plan(sx, 38.2, 2.8, 6), -6, 15, "wave_stone", density=32, lux=2)

        # Smooth ramp from Marble Beach (-22,-11,0) down onto the stone landing right before Grotto_Mouth (-15,-11.5,-4).
        with r.piece("West_Shore_Ramp", (-18, -9.5, -2)):
            r.block((-24.0, -11.0, -6.0), (-21.0, -8.0, 0.0), "sand_marble", lux=1)
            # Fill both slopes down to the bed. Thin slabs left room for a
            # crouching player to slip underneath the west landing.
            r.hull([(x, y, z) for y in (-11, -8)
                    for x, z in ((-21, 0), (-16.5, -4), (-16.5, -6), (-21, -6))], "sand_marble", lux=1)
            r.block((-17.2, -11.4, -6.0), (-12.8, -7.8, -4.0), "sand_marble", lux=1)
            # Sand has slid off the landing on all three sides, so one gets up from wherever one comes.
            r.hull([(-17.2, -7.8, -4), (-12.8, -7.8, -4), (-20.4, -7.8, -6), (-9.6, -7.8, -6),
                    (-18.2, -3.6, -6), (-11.8, -3.6, -6)], "sand_marble", lux=1)

        with r.piece("Beach_Shells", (-10, -15, 2.0)):
            r.hull(
                [(*p, 0.0) for p in oct_plan(-24.5, -11.5, 3.4, 6)]
                + [(*p, 2.6) for p in oct_plan(-24.0, -11.5, 2.3, 6)]
                + [(-23.2, -11.5, 3.9)],
                "shell", lux=1,
            )
            r.hull(
                [(12.5, -18.5, 0), (16.5, -18.5, 0), (16.5, -14.2, 0), (14.5, -14.2, 0),
                 (15.2, -17.5, 2.8), (16.4, -15.5, 2.4)],
                "shell", lux=1,
            )

        # Tide Stone monolith right in front of Beach_Gate with exact 1:1 RISE sign panel!
        with r.piece("Tide_Stone", (-5.5, -15.0, 1.4), near_first=(-5.5, -16.5, 1.6)):
            r.block((-6.3, -15.4, 0), (-4.7, -14.6, 2.8), "wave_stone", lux=1)
            r.block((-6.5, -15.6, 0), (-4.5, -14.4, 0.35), "shell", lux=1)
            # The outer eight texels of sign_rise are transparent at
            # every mip. Keep a texel of guard for the close-up dither.
            mapped_panel(r, (-5.5, -15.42, 1.12), 0, 1.15, 1.15, "sign_rise", CLEAR | GLOW, lux=0.5, tex_size=64, inset=7)

        # Wooden Pier marching north from Beach into the open waves (x=+4.5, y=-11..+9, z=+1.5).
        with r.piece("Sea_Pier", (4.5, -1, 0.5)):
            r.block((2.7, -11.5, 1.18), (6.3, 9.2, 1.5), "hull_planks", lux=1)
            r.ramp((4.5, -14.5, 0), (4.5, -11.5, 1.5), width=3.2, mat="hull_planks", thickness=0.35)
            # At this scale a piling is a few pixels wide. Keep the square
            # collision posts, but paint the shafts with crossed boards.
            for py in (-10, -3.5, 3.0, 8.6):
                for px in (2.95, 6.05):
                    with r.at((px, py, 0)):
                        r.block((-.16, -.16, -6), (.16, .16, 1.85),
                                {"wall": None, "floor": "timber", "ceiling": None}, lux=1)
                        for d in (-.16, .16):
                            r.poly([(-.16, -d, -6), (-.16, -d, 1.85), (.16, d, 1.85), (.16, d, -6)],
                                   "timber", BOTH, lux=2, density=20)
            for py in (-8, 0, 8):
                r.block((6.0, py - 0.10, 1.5), (6.22, py + 0.10, 3.05), "iron_plate", lux=1)
                r.block((5.92, py - 0.18, 3.05), (6.30, py + 0.18, 3.55), "window_warm", flags=GLOW, lux=1)

        # Vivid crimson coral paper reef crowning the east shoreline & headland!
        with r.piece("Vista_Coral_Fans", (18, 0, 2.5)):
            coral_spots = (
                (17.5, -8.5, 0.0, 3.2, 4.2),
                (19.8, -5.0, 0.0, 3.6, 5.2),
                (18.5, 0.5, 0.0, 3.4, 4.8),
                (20.5, 5.5, 0.0, 3.8, 5.6),
                (19.5, 12.0, 0.0, 3.2, 4.4),
            )
            for cx, cy, cz, cw, ch in coral_spots:
                coral_fan(r, cx, cy, cz, cw, ch)

        # At high tide four more metres of stone emerge from the bed.
        # Order the folds for the view from the deck at its first mooring.
        deck_eye = (-7.8, 5.2, 7)
        # Stations along each breaker give distance, relative height and
        # displacement toward the beach. The nearer crests frame the ship.
        with r.piece("Sea_Wave_1", (-13, -5, 0), moves=True, rise_from=-6, near_first=deck_eye):
            sculpted_wave(r, -25, -6, 2.2, -5.55, 15.6, 2.15,
                          [(0, 0, 0), (.25, .78, -.48), (.56, 1, -1.1),
                           (.73, .81, -.55), (1, .67, -.36)])
        with r.piece("Sea_Wave_2", (14, -1.5, 0), moves=True, rise_from=-6, near_first=deck_eye):
            sculpted_wave(r, 14.6, 14.1, 5, -5.6, 16.8, 3.85,
                          [(0, 0, 0), (.36, .84, -.16), (.64, 1, .12),
                           (.82, .975, -.08), (1, .94, -.05)])
        with r.piece("Sea_Wave_3", (-12, 11.5, 0), moves=True, rise_from=-6, near_first=deck_eye):
            sculpted_wave(r, -22, 1.8, 14.5, 9.2, 16.6, 2.25,
                          [(0, 0, 0), (.23, .84, -.42), (.42, .99, .09), (.57, .80, -.32),
                           (.81, .57, -.52), (1, 0, 0)])
        with r.piece("Sea_Wave_4", (13, 10, 0), moves=True, rise_from=-6, near_first=deck_eye):
            sculpted_wave(r, 7.7, 20, 8, 12.2, 17, 2.55,
                          [(0, 0, 0), (.31, .87, .08),
                           (.58, 1, .04), (.78, .78, -.02), (1, 0, 0)])
        with r.piece("Sea_Wave_5", (-10, 20.5, 0), moves=True, rise_from=-6, near_first=deck_eye):
            sculpted_wave(r, -25.5, 3.2, 22, 17.8, 18, 3.5,
                          [(0, 0, 0), (.26, .69, -.18), (.46, .94, 0),
                           (.62, .98, .13), (.82, .68, -.22), (1, 0, 0)], distant=True)
        with r.piece("Sea_Wave_6", (-6, 30, 0), moves=True, rise_from=-6, near_first=deck_eye):
            sculpted_wave(r, -22, 4.5, 29, 31.5, 20, 3.6,
                          [(0, 0, 0), (.24, .76, 0), (.52, 1, -.1),
                           (.75, .87, .05), (.88, .84, 0), (1, 0, 0)], distant=True)

        with r.piece("Sea_Water", (0, 14, -1.5), moves=True):
            r.poly([(-27, -10, -1.5), (-27, 39, -1.5), (19, 39, -1.5), (19, -10, -1.5)], "water", WATER | BOTH, density=16, lux=3)

        build_ship(r)
        # The distant ridge catches the last light below the roof.
        with r.piece("Sea_Haze", (0, 39.8, 13)):
            for x in (-28, 0):
                with r.at((x, 39.85, 22)):
                    r.poly([(0,0,0), (28,0,0), (28,0,-16), (0,0,-16)], "sky_rain",
                           0, density=(128/28, 6.5), lux=4)

        # Amber along the pier and red in the coral keep the two paths distinct.
        r.lamp((-5.5, -16.5, 3.2), SKY_SIGN, 11)
        r.lamp((-21, -14, 4.5), AMBER_BIG, 15)
        r.lamp((13.5, -16.2, 2.2), CRYSTAL, 7)
        r.lamp((6.1, -8.0, 4.0), AMBER_BIG, 12)
        r.lamp((6.1, 0.0, 4.0), AMBER_BIG, 13)
        r.lamp((6.1, 8.0, 4.0), AMBER_BIG, 13)
        r.lamp((16.0, -5.0, 4.5), CORAL_GLOW, 16)
        r.lamp((16.5, 4.5, 5.5), CORAL_GLOW, 16)
        # The cold light is highest at the rear. The pockets under the curls
        # get their colour from light reflected upward off the water.
        for x in (-23, -15, -7, 1, 9, 17, 25):
            r.lamp((x, 35, 11.4), (13, 16, 14), 16)
        for x in (-23, 23):
            for y in (6, 16, 26):
                r.lamp((x, y, 10), (1.4, 4.8, 5.4), 15)
        r.lamp((-10, -12, 8), (1.1, 4.2, 4.8), 14)
        r.lamp((-8, -9, 7.5), (.35, 1.8, 2.5), 11)
        r.lamp((-13, 3, 9.5), TURQ_HUGE, 15)
        r.lamp((-7, -4, 4), (1.0, 3, 3.2), 11)
        r.lamp((-15, 7, 4), TURQ_BIG, 11)
        r.lamp((6, 1, 5), (.6, 2.5, 3), 9)
        r.lamp((-.6, 7, 6), TURQ_BIG, 11)
        r.lamp((11, 3, 9), TURQ_HUGE, 12)
        r.lamp((9, -3, 4), TURQ_BIG, 11)
        r.lamp((-2, 15, 9.5), TURQ_HUGE, 16)
        r.lamp((2, 23, 8.5), TURQ_HUGE, 15)
        r.lamp((5, 8, .2), TURQ_BIG, 14)
        r.lamp((10, 18, 3.3), AMBER_BIG, 13)
        r.lamp((-5, -5, 1.4), TURQ_BIG, 11)
        r.lamp((13, -6, 8), TURQ_BIG, 13)
        r.lamp((-14, 15, 11), TURQ_BIG, 18)
        r.lamp((13, 14, 10), TURQ_BIG, 18)
        r.lamp((-7, 22, 13), TURQ_HUGE, 15)
        r.lamp((-6, 32, 14), TURQ_HUGE, 16)
        for x, y in ((-15, -3), (-2, 2), (6, 14), (-7, 15)):
            r.lamp((x, y, 1.4), (1.6, 5, 5.6), 13)
        for pos in ((-12, -5, 11), (9, -10, 8), (-5, -10, 8), (-6, -7, 8), (8, -6, 11),
                    (11, -7, 12), (-13, 8, 14), (9, 6, 13), (-5, 16, 13), (-5, 25, 16)):
            r.lamp(pos, (3, 11, 13), 10)
        # Warm ship stern lantern + dramatic top/bottom Inverted Lighthouse lighting.
        r.lamp((-10.8, .8, 7.2), AMBER_HUGE, 14)
        r.lamp((-7, 2, 12), (6, 3, 1.1), 10)
        r.lamp((-4.0, 8.5, 11.2), TURQ_BIG, 18)
        r.lamp((9.5, 15.0, 16.0), TURQ_HUGE, 24)
        r.lamp((3.2, 19.5, 18.0), AMBER_HUGE, 18)
        r.lamp((9.5, 16.5, 5.8), TURQ_HUGE, 22, name="Lighthouse_Sea_Glow", style="own")
        r.lamp((9.5, 18.0, 1.5), TURQ_BIG, 14)
        r.lamp((16.5, 22.0, 12.0), SEA_MIST, 18)
        r.lamp((0, 4.0, 20.5), DEEP_TEAL, 24)
        r.lamp((0.5, 22.0, 21.0), TURQ_BIG, 20)


def beach_and_grotto(r):
    """Shell Hut (Bed 1), Under-Pier Tide Grotto (chalk_05), and Wreck Passage."""
    with r.at((-28.8, -16.5, 0), 90):
        r.doorway((0, 0, 0), 3.0, 3.6, 2.2, "Shell_Mouth", shape="round", frame=False)

    with r.zone("Shell_Hut", (-33.5, -16.5, 2)):
        r.prism(oct_plan(-33.5, -16.5, 4.5, 8), 0, 5.2, {"wall": "shell", "floor": "sand_marble", "ceiling": "shell"}, lux=1)
        with r.piece("Shell_Hut_Furn", (-33.5, -16.5, 1.5)):
            for ang in (45, 135, 225, 315):
                a = math.radians(ang)
                rx, ry = -33.5 + math.cos(a) * 4.1, -16.5 + math.sin(a) * 4.1
                tx, ty = -33.5 + math.cos(a) * 1.4, -16.5 + math.sin(a) * 1.4
                r.beam((rx, ry, 0), (-33.5 + math.cos(a) * 2.5, -16.5 + math.sin(a) * 2.5, 4.6), 0.28, mat="sand_marble", lux=1)
                r.beam((-33.5 + math.cos(a) * 2.5, -16.5 + math.sin(a) * 2.5, 4.6), (tx, ty, 5.15), 0.24, mat="sand_marble", lux=1)
            # Crown oculus ring around the hanging lamp and low west alcove shelf.
            r.prism(oct_plan(-33.5, -16.5, 1.55, 8), 4.92, 5.2, "sand_marble", lux=1)
            r.block((-37.45, -17.8, 0), (-36.75, -15.6, 0.92), "shell", lux=1)
            frieze_strip(r, (-37.55, -16.5, 3.1), 90, 3.2, 0.62, "lime_trim_3")
            # Sea-lit porthole on the clean north shell facet (clear of the 45-degree ribs).
            sea_window(r, (-33.5, -12.40, 1.95), 0, 1.25, 1.65)
            # Stone-and-blanket bed platform (Bed_Shell_Hut).
            r.block((-36.8, -15.4, 0), (-34.6, -13.9, 0.52), "sand_marble", lux=1)
            r.block((-36.7, -15.3, 0.52), (-34.7, -14.0, 0.66), "blanket", lux=1)
            # Plank table on four legs; a real chair figure sits beside it.
            r.block((-34.4, -19.8, 0.72), (-32.8, -18.8, 0.84), "hull_planks", lux=1)
            for lx, ly in ((-34.3, -19.7), (-32.9, -19.7), (-34.3, -18.9), (-32.9, -18.9)):
                r.block((lx - 0.06, ly - 0.06, 0), (lx + 0.06, ly + 0.06, 0.72), "timber", lux=1)
        r.hanging_lamp((-33.5, -16.5, 5.2), 1.4, (.96, .57, .24), 8, style=1)
        # The shell keeps the colour of the sea at its lip, even beside the lamp.
        r.lamp((-35.6, -15.1, 1.86), (1.04, .51, .19), 5)
        r.lamp((-30.3, -17.4, 2.2), (.11, .81, 1.18), 6)
        r.lamp((-35.3, -18.8, 2.8), (.14, .58, .89), 6)

    # Give the landing and the grotto one continuous flat soffit.
    r.doorway((-15, -11.5, -4), 5.0, 3.75, 1.2, "Grotto_Mouth", shape="flat", frame=False)
    with r.zone("Under_Pier_Grotto", (-10, -15.5, -2.5)):
        r.box((-19, -19, -4), (4, -12, -.25), {"wall": "rock_rough", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Grotto_Details", (-8, -15.5, -2.5)):
            # Cross-braced pier pilings and overhead wharf stringers beneath the jetty.
            for px, py in ((2.0, -14.0), (2.0, -17.0), (-2.0, -14.0), (-2.0, -17.0)):
                r.block((px - 0.22, py - 0.22, -4.0), (px + 0.22, py + 0.22, -0.25), "timber", lux=1)
            for px in (-2.0, 2.0):
                r.block((px - 0.26, -18.8, -0.72), (px + 0.26, -12.2, -0.25), "timber", lux=1)
                r.beam((px, -14.0, -1.8), (px, -17.0, -0.65), 0.14, mat="timber", lux=1)
            # Empty fishing net draped high between the east pilings (clear of walking floor).
            r.poly([(2.0, -14.1, -0.72), (2.0, -16.9, -0.72), (2.0, -16.9, -2.25), (2.0, -14.1, -2.25)], "web", CLEAR | BOTH, lux=1)
            # Full portal ribs bridging the pilasters across the vault.
            for gx in (-12.5, -6.5):
                r.block((gx - 0.35, -19.0, -4.0), (gx + 0.35, -18.3, -0.25), "wave_stone", lux=1)
                r.block((gx - 0.35, -12.7, -4.0), (gx + 0.35, -12.0, -0.25), "wave_stone", lux=1)
                r.block((gx - 0.35, -18.4, -0.82), (gx + 0.35, -12.6, -0.25), "timber", lux=1)
            # High tide-mark shell cornice on the north wall east of Grotto_Mouth (2.3 m headroom).
            r.block((-11.8, -12.22, -1.65), (3.8, -12.0, -1.45), "shell", lux=1)
            # Flush shell surround around Grotto_West (non-solid so doorway throat stays clear).
            door_surround(r, (-18.97, -15.5, -4.0), 90, 2.85, 2.82, jamb=0.45, lintel=0.52)
            # CHALK DRAWING 05 (Smiling Fish over waves) facing NORTH (+y, yaw=180!) at knee height!
            mapped_panel(r, (-9.5, -18.95, -3.72), 180, 1.5, 1.25, "chalk_05", lux=0.5)
            r.block((-10.5, -19.0, -4.0), (-8.5, -18.4, -3.82), "sand_marble", lux=1)
        r.lamp((-14.7, -13.5, -2.1), (.14, .89, 1.07), 7)
        r.lamp((-9.8, -17, -2.28), (1.48, .92, .41), 7, spot=((.15, -1, -.45), 33, 71), size=.54)
        r.lamp((-5.7, -15.2, -2.5), (.1, .57, .8), 6)
        r.lamp((1.5, -15.5, -2.2), CRYSTAL, 9)

    with r.at((-19.5, -15.5, -4), 90):
        r.doorway((0, 0, 0), 2.8, 2.8, 1.0, "Grotto_West", shape="round", frame=False)
    with r.zone("Wreck_Passage", (-33, -15.5, -2.5)):
        r.tunnel([(-20, -15.5, -4), (-34, -15.5, -4), (-34, 3, -4)], width=3.4, height=3.2, shape="round", mat={"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"})
        with r.piece("Wreck_Passage_Ribs", (-30, -12, -2.5)):
            # Spaced curved ship-rib timber frames hugging the tunnel vault (non-solid, zero snag).
            for rx in (-24.0, -29.0):
                tunnel_rib(r, (rx, -15.5, -4.0), 90, 3.36, 3.16, depth=0.30, thick=0.22, mat="timber", sides=6)
            for ry in (-11.0, -6.0, -1.0):
                tunnel_rib(r, (-34.0, ry, -4.0), 0, 3.36, 3.16, depth=0.30, thick=0.22, mat="timber", sides=6)
            # Weathered duckboard planks lifted cleanly above the tunnel floor on both legs.
            floor_runner(r, (-20.4, -15.5, -4.0), (-34.8, -15.5, -4.0), 1.6, "hull_planks", lift=0.04)
            floor_runner(r, (-34.0, -14.7, -4.0), (-34.0, 2.6, -4.0), 1.6, "hull_planks", lift=0.04)
        r.chain((-34.0, -15.5, -0.9), 0.85)
        r.lamp((-28, -15.5, -2.0), DEEP_TEAL, 11)
        r.lamp((-34, -15.5, -2.2), AMBER, 9, style=1)
        r.lamp((-34, -6.0, -2.0), AMBER, 11, style=2)


def west_wing(r):
    """Toy Wreck Cove, Chalk Door & Chalk Room (chalk_08), West Stack Stair, Loop 2 Balcony."""
    r.doorway((-34, 3.5, -4), 3.2, 3.2, 1.0, "Wreck_South_Gate", shape="round", frame=False)

    with r.zone("Wreck_Cove", (-40, 14, 2)):
        r.box((-50, 4, -4), (-30, 24, 12), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Wreck_Cove_Set", (-40, 14, 0)):
            r.block((-33.0, 11.0, -4.0), (-30.0, 12.2, 8.0), "wave_stone", lux=1)
            r.block((-33.0, 18.8, -4.0), (-30.0, 20.0, 8.0), "wave_stone", lux=1)
            # Vaulted coastal ribs & leaning cliff piers breaking up the 20m cavern walls.
            for ry in (10.5, 18.5):
                r.block((-50.0, ry - 0.55, 10.6), (-30.0, ry + 0.55, 12.0), "wave_stone", lux=1)
                r.beam((-49.6, ry, 2.5), (-45.5, ry, 11.2), 0.9, 0.9, mat="wave_stone", lux=1)
                r.beam((-30.4, ry, 2.5), (-34.5, ry, 11.2), 0.9, 0.9, mat="wave_stone", lux=1)
            # Empty drying net frame along the west cliff wall.
            net_frame(r, (-49.75, 14.5, -4.0), 90, 4.4, 4.6)
            # Flush shell portal frame marking Stack_Base (climb UP to Loop 2!, non-solid).
            door_surround(r, (-44.0, 4.03, -4.0), 180, 3.1, 3.8, jamb=0.58, lintel=0.65)
            frieze_strip(r, (-44.0, 4.06, 0.55), 180, 4.6, 0.65, "lime_trim_3")
            # Crooked Toy Ship Wreck ("first try, too small, like a toy") with bowsprit, cabin glow & tilted sail!
            with r.at((-40.5, 14.5, -3.7), 26):
                r.prism([(-1.2, -2.5), (1.2, -2.5), (1.3, 0.9), (0, 3.0), (-1.3, 0.9)], 0, 1.35, "hull_planks", lux=1)
                r.block((-1.0, -2.4, 1.35), (1.0, -1.0, 2.2), "hull_planks", lux=1)
                r.poly([(-0.62, -2.43, 2.02), (0.62, -2.43, 2.02), (0.62, -2.43, 1.52), (-0.62, -2.43, 1.52)], "window_warm", GLOW, lux=1)
                r.beam((0, 2.4, 1.25), (0, 4.9, 2.45), 0.16, mat="timber", lux=1)
                r.beam((0, 0.2, 1.3), (0.6, 0.5, 4.6), 0.22, mat="timber", lux=1)
                r.beam((-1.3, 0.3, 3.6), (1.5, 0.5, 3.2), 0.14, mat="timber", lux=1)
                r.poly([(-1.2, 0.52, 3.55), (1.4, 0.52, 3.2), (1.1, 0.52, 1.7), (-1.1, 0.52, 1.9)], "lighthouse_white", BOTH, lux=1)
                r.poly([(0, 4.6, 2.32), (0.45, 0.45, 4.25), (0, 0.45, 1.75)], "lighthouse_white", BOTH, lux=1)
            # Marble-sand mound burying the Sand Soldier up to his neck/shoulders!
            r.hull(
                [(*p, -4.0) for p in oct_plan(-36.0, 9.5, 2.2, 6)]
                + [(*p, -2.4) for p in oct_plan(-36.0, 9.5, 0.95, 6)],
                "sand_marble", lux=1,
            )
            # Upturned wooden skiff shelter over Bed 3 (Bed_Wreck_Cove).
            with r.at((-46.8, 8.2, -4.0), -18):
                r.block((-1.6, -2.2, 0), (-1.35, 2.2, 1.8), "timber", lux=1)
                r.hull(
                    [(-1.6, -2.3, 1.8), (1.4, -2.3, 2.2), (-1.6, 2.3, 1.8), (1.4, 2.3, 2.2),
                     (-0.2, -2.1, 2.85), (-0.2, 2.1, 2.85)],
                    "hull_planks", lux=1,
                )
                r.block((-1.1, -1.3, 0), (0.3, 1.1, 0.45), "sand_marble", lux=1)
                r.block((-1.0, -1.2, 0.45), (0.2, 1.0, 0.58), "blanket", lux=1)
            # Driftwood tripod holding the Wreck Bell at (-46, 18.5, -4).
            r.beam((-47.0, 18.5, -4.0), (-46.0, 18.5, -1.2), 0.16, mat="timber", lux=1)
            r.beam((-45.0, 18.5, -4.0), (-46.0, 18.5, -1.2), 0.16, mat="timber", lux=1)
            # Natural rough-rock outcrop & weathered doorframe cradling the uncanny Chalk Door!
            r.hull(
                [(-46.4, 24.0, -4.0), (-43.1, 24.0, -4.0), (-43.1, 23.4, -4.0), (-45.6, 23.6, -4.0),
                 (-45.8, 24.0, 0.6), (-43.1, 24.0, 1.4), (-43.1, 23.6, 1.0), (-44.8, 23.75, 0.3)],
                "rock_rough", lux=1,
            )
            r.hull(
                [(-40.9, 24.0, -4.0), (-37.4, 24.0, -4.0), (-38.2, 23.6, -4.0), (-40.9, 23.4, -4.0),
                 (-40.9, 24.0, 1.4), (-38.0, 24.0, 0.6), (-39.0, 23.75, 0.3), (-40.9, 23.6, 1.0)],
                "rock_rough", lux=1,
            )
            r.block((-43.3, 23.5, -1.02), (-40.7, 24.0, 1.25), "rock_rough", lux=1)
            # Thin weathered domestic doorcase bordering the rose chalk-door on the cliff.
            r.block((-43.22, 23.82, -4.0), (-43.06, 24.0, -0.95), "wainscot", lux=1)
            r.block((-40.94, 23.82, -4.0), (-40.78, 24.0, -0.95), "wainscot", lux=1)
            r.block((-43.28, 23.80, -1.04), (-40.72, 24.0, -0.84), "wainscot", lux=1)
            r.block((-43.25, 23.55, -4.0), (-40.75, 24.0, -3.90), "boards", lux=1)

        r.lamp((-40, 14, 9.5), MOON_COLD, 20)
        r.lamp((-40.5, 13.5, 0.6), AMBER_BIG, 12)
        r.lamp((-46.5, 8.2, -2.2), AMBER_BIG, 11, style=1)
        r.lamp((-44.0, 5.2, -1.0), WARM_SOFT, 8)
        r.lamp((-36.0, 9.5, -0.5), WARM_SOFT, 8)
        r.lamp((-42.0, 22.0, -1.6), SKY_SIGN, 8)
        r.lamp((-32.5, 15.0, 2.5), SEA_MIST, 13)

    with r.at((-29, 15, -4), -90):
        r.doorway((0, 0, 0), 4.6, 5.5, 2.0, "Wreck_Sea_Arch", shape="round", frame=False)

    # Secret Chalk_Room north of Wreck_Cove (behind chalk_door, mapped 1:1!).
    r.doorway((-42, 24.5, -4), 2.2, 3.0, 1.0, "Chalk_Door_Gate", door=4, shape="flat", frame=False)
    with r.piece("Door_Chalk", (-42, 24.05, -4), moves=True):
        r.block((-43.1, 24.0, -4.0), (-40.9, 24.3, -1.0), "rock_rough", lux=1)
        mapped_panel(r, (-42.0, 23.97, -4.0), 0, 2.1, 2.95, "chalk_door", lux=0.5)

    with r.zone("Chalk_Room", (-42, 29, -2)):
        r.box((-46, 25, -4), (-38, 33, 0.5), {"wall": "rock_rough", "floor": "sand_marble", "ceiling": "rock_rough"}, lux=1)
        with r.piece("Chalk_Room_Art", (-42, 32.9, -3)):
            # Rough stone vault ribs softening the square chamber corners.
            for cy in (27.4, 30.8):
                hull_arch(r, (-42.0, cy, -4.0), 0, 8.0, 4.5, depth=0.38, mat="rock_rough", crown_mat="timber", leg_w=0.36, knee=0.85)
            # A quiet memory of home bleeding onto the west rock wall: framed wallpaper & wainscot.
            r.block((-46.0, 27.6, -4.0), (-45.84, 30.6, -2.85), "wainscot", lux=1)
            r.poly([(-45.92, 27.6, -0.8), (-45.92, 30.6, -0.8), (-45.92, 30.6, -2.85), (-45.92, 27.6, -2.85)], "paper_rose", lux=1)
            r.block((-46.0, 27.5, -4.0), (-45.8, 27.65, -0.7), "timber", lux=1)
            r.block((-46.0, 30.55, -4.0), (-45.8, 30.7, -0.7), "timber", lux=1)
            r.block((-46.0, 27.5, -0.82), (-45.8, 30.7, -0.66), "timber", lux=1)
            # CHALK DRAWING 08 (The House) mapped exact 1:1 at knee height facing south!
            mapped_panel(r, (-42.0, 32.95, -3.72), 0, 1.5, 1.35, "chalk_08", lux=0.5)
            r.block((-43.2, 32.4, -4.0), (-40.8, 33.0, -3.82), "sand_marble", lux=1)
        r.lamp((-42.3, 31.2, -2.1), (1.31, .58, .18), 6, style=1)
        r.lamp((-44.6, 29.0, -1.8), HOUSE_WARM, 6)
        r.lamp((-44.5, 27.0, -2.8), CRYSTAL, 6)

    # West_Stack_Stair climbing south from Wreck_Cove (z=-4 -> +12) to West_Balcony (Loop 2).
    # Unmistakable landmark: "the stair with the boat on the ceiling" and an anchor that floats.
    r.doorway((-44, 3.5, -4), 3.0, 3.6, 1.0, "Stack_Base", shape="round", frame=False)
    with r.zone("West_Stack_Stair", (-44, -12, 6)):
        r.box((-48, -28, -4), (-40, 3, 17.5), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Stack_Ramps", (-44, -12, 4)):
            r.ramp((-44, 2, -4), (-44, -10, 4), width=7.8, mat="sand_marble", thickness=8.0)
            r.block((-48, -28, -4), (-40, -10, 4), "wave_stone", lux=1)
            r.ramp((-44, -13, 4), (-44, -24, 12), width=7.8, mat="sand_marble", thickness=8.0)
            r.block((-48, -28, 4), (-40, -24, 12), "wave_stone", lux=1)
            # Soaring sea-stack ribs stepping up the chimney walls.
            for sy, base_z, top_z in ((-2.5, -1.0, 10.5), (-7.5, 2.0, 12.2), (-11.5, 4.0, 14.5), (-18.0, 8.0, 17.5), (-23.5, 12.0, 17.5)):
                hull_arch(r, (-44.0, sy, base_z), 0, 8.0, top_z - base_z, depth=0.55, mat="wave_stone", crown_mat="timber", leg_w=0.65, knee=1.35)
            # Mid-landing tide-mark ledge (west) and glowing sea-slit window (east toward cavern).
            r.block((-48.0, -13.2, 4.0), (-47.05, -9.8, 4.85), "shell", lux=1)
            frieze_strip(r, (-47.94, -11.5, 5.1), 90, 3.4, 0.68, "lime_trim_3")
            sea_window(r, (-40.04, -11.5, 5.2), -90, 1.8, 3.2)
            # The boat on the ceiling: hung upside down prominently above the mid-landing.
            upturned_boat_piece(r, (-44.0, -11.0, 9.2), 20, length=5.4, beam=2.1, height=1.35)
            # The anchor that floats: suspended upside down above the lower climb.
            floating_anchor(r, (-45.8, -4.4, 2.5), 35, scale=1.12)
            # Plank walkway runners lifted cleanly above both wide sand ramps.
            floor_runner(r, (-44.0, 2.0, -4.0), (-44.0, -10.0, 4.0), 3.0, "hull_planks", lift=0.06)
            floor_runner(r, (-44.0, -13.0, 4.0), (-44.0, -24.0, 12.0), 3.0, "hull_planks", lift=0.06)
            # Top landing focal shell arch on the south wall and warm frame into West_Balcony.
            r.block((-46.2, -28.0, 12.0), (-45.75, -27.45, 16.2), "shell", lux=1)
            r.block((-42.25, -28.0, 12.0), (-41.8, -27.45, 16.2), "shell", lux=1)
            r.block((-46.3, -28.0, 16.0), (-41.7, -27.4, 16.6), "shell", lux=1)
            frieze_strip(r, (-44.0, -27.94, 15.2), 180, 3.5, 0.68, "lime_trim_3")
            # Low timber curbs along both edges of the ramps so the 8m chute feels crafted.
            for sx in (-47.65, -40.35):
                r.beam((sx, 2.0, -3.55), (sx, -10.0, 4.45), 0.24, 0.55, mat="hull_planks", lux=1)
                r.beam((sx, -13.0, 4.45), (sx, -24.0, 12.45), 0.24, 0.55, mat="hull_planks", lux=1)
        # Chains suspending the ceiling boat and tethering the floating anchor downward.
        r.chain((-44.6, -8.8, 14.5), 4.1)
        r.chain((-43.4, -13.2, 14.5), 4.1)
        r.chain((-45.8, -4.4, 2.55), 2.8)
        r.lamp((-44, -5, 3.2), DEEP_TEAL, 12)
        r.lamp((-44.0, -11.0, 8.2), AMBER_BIG, 13, style=1)
        r.lamp((-41.0, -11.5, 6.8), SEA_MIST, 9)
        r.lamp((-44, -26, 15.5), WARM_SOFT, 11)

    with r.at((-39.5, -26, 12), -90):
        r.doorway((0, 0, 0), 3.0, 3.8, 1.0, "To_West_Balcony", shape="round", frame=False)

    # West_Balcony: "the gallery of giant shell-chairs and empty nets" returning to High_Overlook.
    with r.zone("West_Balcony", (-22, -24.5, 14)):
        r.box((-39, -28, 12), (-8, -21, 18.5), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("West_Balcony_Arch", (-22, -24.5, 15)):
            for bx in (-32, -24, -16):
                hull_arch(r, (bx, -24.5, 12.0), 90, 7.0, 6.5, depth=0.62, mat="wave_stone", crown_mat="shell", leg_w=0.52, knee=1.2)
            # Continuous plank deck walkway down the centre and wave friezes above.
            r.block((-38.6, -25.8, 12.0), (-8.4, -23.2, 12.08), "hull_planks", lux=1)
            frieze_strip(r, (-23.5, -21.04, 16.5), 0, 29.0, 0.72, "lime_trim_3")
            frieze_strip(r, (-23.5, -27.96, 16.5), 180, 29.0, 0.72, "lime_trim_3")
            # Seaward north wall: luminous blue-green sea windows in every bay.
            for wx in (-35.5, -28.0, -20.0, -12.0):
                sea_window(r, (wx, -21.04, 13.0), 0, 2.2, 3.1)
            # South wall: tall timber drying racks holding empty fishing nets.
            net_frame(r, (-28.0, -27.82, 12.0), 180, 4.2, 4.1)
            net_frame(r, (-20.0, -27.82, 12.0), 180, 4.2, 4.1)
            # Flush shell surround around Door_West_Short at the east end (non-solid).
            door_surround(r, (-8.03, -24.5, 12.0), -90, 2.9, 3.85, jamb=0.52, lintel=0.58)
        r.lamp((-34.5, -22.6, 14.8), SEA_MIST, 12)
        r.lamp((-24.0, -25.8, 15.8), WARM_SOFT, 11)
        r.lamp((-11.5, -24.5, 15.6), AMBER_BIG, 14, style=1)


def east_wing(r):
    """Coral Paper Reef (Lower/Upper), Loop 1 Gallery, and Waterfall Gorge (COLD ice ladder)."""
    with r.at((29, -4, 0), -90):
        r.doorway((0, 0, 0), 4.6, 5.5, 2.0, "Coral_Entry", shape="round", frame=False)

    with r.zone("Coral_Lower", (39, -2, 4)):
        r.box((30, -14, 0), (48, 10, 12), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        r.box((41, -9, -1.2), (47, 1, 0), {"floor": "sand_marble", "wall": "wave_stone", "ceiling": "water"}, op="water")
        with r.piece("Coral_Lower_Set", (39, 0, 2)):
            r.ramp((39, 1, 0), (39, 9.5, 4), width=5.0, mat="sand_marble", thickness=0.5)
            floor_runner(r, (39.0, 1.0, 0.0), (39.0, 9.5, 4.0), 3.2, "hull_planks", lift=0.06)
            r.ramp((45, -12, 0), (34, -12, 6), width=3.2, mat="sand_marble", thickness=0.5)
            r.block((30, -14, 0), (34, -10, 6), "sand_marble", lux=1)
            r.block((32.5, -1.0, 0), (34.0, 4.5, 7.5), "wave_stone", lux=1)
            # Overhead sea-conservatory vault ribs framing the coral hall.
            for ry in (-7.0, 3.8):
                r.block((30.0, ry - 0.5, 10.7), (48.0, ry + 0.5, 12.0), "shell", lux=1)
                r.beam((30.4, ry, 4.5), (34.2, ry, 11.2), 0.75, 0.75, mat="wave_stone", lux=1)
                r.beam((47.6, ry, 4.5), (43.8, ry, 11.2), 0.75, 0.75, mat="wave_stone", lux=1)
            # Low shell coping rim edging the tidal pool.
            r.block((40.65, -9.2, 0.0), (41.0, 1.0, 0.22), "shell", lux=1)
            r.block((41.0, -9.32, 0.0), (47.0, -9.0, 0.22), "shell", lux=1)
            # A drowned harbour bell standing under water inside the tidal pool.
            with r.at((44.2, -4.0, -1.2), 18):
                r.block((-0.72, -0.10, 0.0), (-0.54, 0.10, 0.96), "timber", lux=1)
                r.block((0.54, -0.10, 0.0), (0.72, 0.10, 0.96), "timber", lux=1)
                r.block((-0.82, -0.12, 0.92), (0.82, 0.12, 1.08), "timber", lux=1)
                r.hull(
                    [(*p, 0.14) for p in ring((0, 0), 0.44, 6)]
                    + [(*p, 0.78) for p in ring((0, 0), 0.22, 6)]
                    + [(0, 0, 0.92)],
                    "gold_leaf", lux=1,
                )
            # Sculpted shell frame around Grotto_Grate on the east wall (secret crystal behind).
            r.block((47.0, 4.75, 0.0), (48.0, 5.2, 3.35), "shell", lux=1)
            r.block((47.0, 7.8, 0.0), (48.0, 8.25, 3.35), "shell", lux=1)
            r.block((46.9, 4.7, 3.0), (48.0, 8.3, 3.55), "shell", lux=1)
            # Flush shell arch framing Coral_Step_Gate (north, bright coral, non-solid).
            door_surround(r, (39.0, 9.97, 4.0), 0, 5.1, 5.1, jamb=0.62, lintel=0.65)
            frieze_strip(r, (39.0, 9.94, 9.85), 0, 8.0, 0.68, "lime_trim_3")
            # Layered crimson paper-coral grove crowning the reef floor.
            for cx, cy, cw, ch in (
                (33.5, -8.5, 2.8, 3.6), (37.5, -6.0, 3.2, 4.2), (43.5, -10.5, 2.6, 3.4),
                (35.5, 5.0, 2.8, 3.8), (45.5, 3.5, 3.4, 4.4),
                (31.8, -9.8, 2.2, 2.9), (34.8, 7.6, 2.5, 3.2),
            ):
                coral_fan(r, cx, cy, 0.0, cw, ch)
        with r.piece("Grotto_Grate", (47.5, 6.5, 1.5), moves=True):
            r.poly([(47.2, 5.2, 3.0), (47.2, 7.8, 3.0), (47.2, 7.8, 0.0), (47.2, 5.2, 0.0)], "gate_iron", CLEAR | BOTH, lux=1)
        r.lamp((36, -5, 5.5), CORAL_GLOW, 16)
        r.lamp((43.3, -4.0, -0.35), TURQ, 6)
        r.lamp((44, -4, 3.8), TURQ_BIG, 13)
        r.lamp((39.0, 7.5, 7.8), CORAL_GLOW, 11)
        r.lamp((32.5, -12.0, 8.2), AMBER, 9)
        r.lamp((47.0, 6.5, 1.8), CRYSTAL, 7)

    r.doorway((39, 10.5, 4), 5.0, 5.2, 1.0, "Coral_Step_Gate", shape="round", frame=False)

    with r.zone("Coral_Upper", (39, 20, 8)):
        r.box((30, 11, 4), (48, 28, 16), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Coral_Upper_Set", (39, 21, 6)):
            r.ramp((35, 13, 4), (35, 21, 8), width=3.8, mat="sand_marble", thickness=0.6)
            floor_runner(r, (35.0, 13.0, 4.0), (35.0, 21.0, 8.0), 2.8, "hull_planks", lift=0.06)
            r.block((30, 21, 4), (48, 28, 8), "sand_marble", lux=1)
            # Relief arcade, pilasters, wave frieze, and baluster parapet breaking the stark z=8 cliff face!
            for px in (38.2, 42.4, 46.6):
                r.block((px - 0.28, 20.65, 4.0), (px + 0.28, 21.0, 8.0), "shell", lux=1)
            frieze_strip(r, (42.5, 20.94, 7.22), 180, 10.2, 0.68, "lime_trim_3")
            r.block((37.4, 21.0, 8.0), (47.6, 21.25, 8.18), "shell", lux=1)
            r.poly([(37.5, 21.12, 8.98), (47.5, 21.12, 8.98), (47.5, 21.12, 8.16), (37.5, 21.12, 8.16)], "balusters", CLEAR | BOTH, lux=1, density=(64, 118))
            # Overhead conservatory ribs and a seaward glowing window high on the west cliff.
            for ry in (15.5, 24.2):
                r.block((30.0, ry - 0.5, 14.7), (48.0, ry + 0.5, 16.0), "shell", lux=1)
                r.beam((30.4, ry, 9.8), (34.0, ry, 15.2), 0.72, 0.72, mat="wave_stone", lux=1)
                r.beam((47.6, ry, 9.8), (44.0, ry, 15.2), 0.72, 0.72, mat="wave_stone", lux=1)
            sea_window(r, (30.04, 24.4, 10.1), 90, 2.0, 2.9)
            # Flush shell bridgehead framing Coral_Bridge_Gate on the north wall (non-solid).
            door_surround(r, (35.0, 27.97, 8.0), 0, 4.1, 5.0, jamb=0.55, lintel=0.62)
            # East cleft cool framing toward Waterfall_Gorge.
            r.block((47.4, 15.65, 4.0), (48.0, 16.1, 10.2), "wave_stone", lux=1)
            r.block((47.4, 19.9, 4.0), (48.0, 20.35, 10.2), "wave_stone", lux=1)
            # Sheltered shell alcove over Bed 2 (Bed_Coral_Grotto) with wave frieze trim.
            r.block((47.4, 12.0, 4.0), (47.8, 16.5, 7.2), "shell", lux=1)
            r.block((43.5, 12.0, 4.0), (47.8, 12.4, 7.2), "shell", lux=1)
            r.hull(
                [(43.2, 12.0, 7.0), (47.8, 12.0, 7.0), (47.8, 16.5, 7.0), (43.2, 16.5, 7.0),
                 (45.5, 14.2, 8.2)],
                "shell", lux=1,
            )
            frieze_strip(r, (45.5, 16.52, 6.42), 180, 4.2, 0.55, "lime_trim_3")
            r.block((45.0, 12.6, 4.0), (47.2, 14.2, 4.5), "sand_marble", lux=1)
            r.block((45.1, 12.7, 4.5), (47.1, 14.1, 4.64), "blanket", lux=1)
            # Coral garden clusters on both the lower retaining wall and upper roof terrace.
            coral_fan(r, 40.3, 20.1, 4.0, 2.6, 3.5, phase=18)
            coral_fan(r, 32.5, 24.5, 8.0, 3.0, 4.0)
            coral_fan(r, 44.5, 25.0, 8.0, 3.4, 4.4)
            coral_fan(r, 41.2, 26.2, 8.0, 2.4, 3.2, phase=35)
            coral_fan(r, 46.4, 22.8, 8.0, 2.5, 3.3, phase=5)
        with r.piece("Coral_Bridge", (37, 27.2, 8.0), moves=True):
            r.block((35.5, 26.2, 7.6), (36.8, 27.8, 8.0), "shell", lux=1)
        with r.piece("Coral_Bridge_whole", (37, 27.2, 8.0), moves=True, hidden=True):
            r.block((35.2, 26.0, 7.6), (38.8, 28.0, 8.1), "shell", lux=1)
        r.lamp((35, 17, 9.5), CORAL_GLOW, 16)
        r.lamp((45.5, 14.2, 6.0), (1.29, .62, .2), 7, style=1)
        r.lamp((47.2, 18.0, 7.2), TURQ, 8)
        r.lamp((41, 24, 12.0), TURQ, 14)

    with r.at((29, 17, 4), 90):
        r.doorway((0, 0, 0), 4.2, 4.8, 2.0, "Coral_Overlook", shape="round", frame=False)

    with r.at((32, -14.5, 6), 180):
        r.doorway((0, 0, 0), 3.0, 3.6, 1.0, "Gallery_East", shape="round", frame=False)
    with r.zone("Coral_Gallery", (25, -34.5, 8)):
        r.tunnel([(32, -15, 6), (32, -34.5, 6), (15, -34.5, 6)], width=3.2, height=3.8, shape="round", mat={"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"})
        with r.piece("Gallery_Coral", (32, -24, 7)):
            # Pale curved shell arch ribs and slate walkway runner distinguishing it from Wreck_Passage.
            for gy in (-19.5, -24.5, -29.5):
                tunnel_rib(r, (32.0, gy, 6.0), 0, 3.16, 3.74, depth=0.28, thick=0.20, mat="shell", sides=4)
            for gx in (27.5, 22.5, 18.0):
                tunnel_rib(r, (gx, -34.5, 6.0), 90, 3.16, 3.74, depth=0.28, thick=0.20, mat="shell", sides=4)
            floor_runner(r, (32.0, -15.4, 6.0), (32.0, -35.3, 6.0), 1.6, "slate_floor", lift=0.04)
            floor_runner(r, (31.2, -34.5, 6.0), (15.4, -34.5, 6.0), 1.6, "slate_floor", lift=0.04)
            coral_fan(r, 33.0, -24.0, 6.0, 1.6, 2.4)
            coral_fan(r, 31.1, -29.0, 6.0, 1.4, 2.1, phase=40)
            coral_fan(r, 24.0, -35.5, 6.0, 1.6, 2.4)
            coral_fan(r, 19.8, -33.6, 6.0, 1.3, 2.0, phase=28)
        r.chain((32.0, -34.5, 9.75), 1.2)
        r.lamp((32, -24, 8.5), (.92, .27, .16), 7)
        r.lamp((31.6, -33.8, 7.6), (.08, .78, .69), 6)
        r.lamp((23, -34.5, 8.5), (1.45, .65, .2), 9, style=2)

    with r.at((48.5, 18, 4), -90):
        r.doorway((0, 0, 0), 4.0, 6.0, 1.0, "Gorge_Cleft", shape="round", frame=False)
    with r.zone("Waterfall_Gorge", (55, 20, 10)):
        r.box((49, 12, 4), (61, 28, 20), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        r.box((55, 16, 2.8), (60.5, 24, 4.0), {"floor": "sand_marble", "wall": "wave_stone", "ceiling": "water"}, op="water")
        with r.piece("Waterfall_Fall", (59.5, 20, 10), moves=True):
            r.poly([(59.5, 18, 16), (59.5, 22, 16), (59.5, 22, 4), (59.5, 18, 4)], "water", WATER | FLOW | BOTH, lux=1)
        with r.piece("Waterfall_Fall_ice", (59.5, 20, 10), moves=True, hidden=True):
            r.block((59.1, 18.2, 4.0), (59.9, 21.8, 16.0), "ice", lux=1)
        with r.piece("Waterfall_Shrine_Set", (54, 20, 8)):
            r.block((55.0, 16.0, 2.8), (56.2, 24.0, 3.45), "sand_marble", lux=1)
            r.ramp((52, 14, 4), (52, 25, 12), width=3.0, mat="sand_marble", thickness=0.6)
            floor_runner(r, (52.0, 14.0, 4.0), (52.0, 25.0, 12.0), 2.0, "hull_planks", lift=0.06)
            # Sturdy stone viaduct pier supporting the upper end of the ramp (keeps y=18..21 underpass open!).
            r.block((50.6, 23.8, 4.0), (53.4, 25.0, 11.4), "wave_stone", lux=1)
            # Sloped baluster rail along the outer edge of the ramp and parapet along the shrine cliff.
            r.beam((53.42, 14.0, 4.86), (53.42, 25.0, 12.86), 0.14, mat="shell", lux=1)
            r.poly([(53.42, 14.0, 4.84), (53.42, 25.0, 12.84), (53.42, 25.0, 12.0), (53.42, 14.0, 4.0)], "balusters", CLEAR | BOTH, lux=1, density=(64, 118), along=(0, 11, 8))
            r.block((49, 25, 4), (61, 28, 12), "sand_marble", lux=1)
            # Vertical shell buttresses & wave frieze breaking the tall retaining cliff under the shrine.
            for bx in (54.4, 58.6):
                r.block((bx - 0.32, 24.55, 4.0), (bx + 0.32, 25.0, 12.0), "shell", lux=1)
            frieze_strip(r, (57.2, 24.94, 11.15), 180, 6.2, 0.72, "lime_trim_3")
            r.poly([(53.8, 25.12, 12.92), (60.6, 25.12, 12.92), (60.6, 25.12, 12.08), (53.8, 25.12, 12.08)], "balusters", CLEAR | BOTH, lux=1, density=(64, 118))
            # Sculpted shell spillway mouth at the top of the waterfall (z=16) & canted canyon ledges.
            r.hull(
                [(59.2, 17.4, 15.6), (61.0, 17.4, 15.6), (61.0, 22.6, 15.6), (59.2, 22.6, 15.6),
                 (58.7, 17.8, 16.5), (61.0, 17.8, 17.2), (61.0, 22.2, 17.2), (58.7, 22.2, 16.5)],
                "shell", lux=1,
            )
            r.block((49.0, 12.0, 4.0), (61.0, 13.4, 5.2), "wave_stone", lux=1)
            r.block((49.0, 12.0, 17.8), (61.0, 13.2, 20.0), "wave_stone", lux=1)
            r.block((49.0, 24.4, 17.8), (61.0, 25.4, 20.0), "wave_stone", lux=1)
            # Carved shell baldachin canopy crowning the high Shrine_Chest altar at z=12.
            r.block((54.0, 27.2, 12.0), (57.0, 27.9, 12.8), "shell", lux=1)
            r.block((53.8, 27.2, 12.0), (54.2, 27.9, 15.8), "shell", lux=1)
            r.block((56.8, 27.2, 12.0), (57.2, 27.9, 15.8), "shell", lux=1)
            r.block((53.6, 26.7, 15.6), (57.4, 28.0, 16.25), "shell", lux=1)
            frieze_strip(r, (55.5, 27.94, 14.9), 0, 3.0, 0.62, "lime_trim_3")
            # Shimmering diagonal shaft of mist-light beside the cascade.
            r.light_shaft((58.5, 20.0, 19.6), (55.2, 20.0, 4.1), width=1.6)
        r.crystals((58.5, 26.5, 12.0), 4, height=1.6)
        r.lamp((57, 20, 9.5), TURQ_BIG, 16)
        r.lamp((55.5, 26.2, 14.8), CRYSTAL, 13)
        r.lamp((55.5, 26.0, 13.8), AMBER, 7)
        r.lamp((52.0, 17.5, 9.0), AMBER, 10)


def north_and_lighthouse(r):
    """Tower Dock (z=8), North Terrace (z=16), and the Inverted Lighthouse (4 descending rooms)."""
    lx, ly = 9.5, 23.0

    r.doorway((35, 28.5, 8), 4.0, 5.0, 1.0, "Coral_Bridge_Gate", shape="round", frame=False)

    with r.zone("Tower_Dock", (35, 36, 12)):
        r.box((30, 29, 8), (42, 44, 21), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Dock_Set", (36, 36, 12)):
            r.ramp((37, 31, 8), (37, 42, 16), width=3.8, mat="sand_marble", thickness=0.6)
            floor_runner(r, (37.0, 31.0, 8.0), (37.0, 42.0, 16.0), 2.6, "hull_planks", lift=0.06)
            # Solid stone viaduct piers tucked cleanly beneath the ramp underside.
            r.block((35.2, 34.8, 8.0), (38.8, 36.2, 9.9), "wave_stone", lux=1)
            r.block((35.2, 38.8, 8.0), (38.8, 41.5, 12.8), "wave_stone", lux=1)
            r.block((35.1, 34.6, 9.65), (38.9, 36.4, 10.0), "shell", lux=1)
            # Sloped baluster railing on the dockside edge of the ramp and along the upper cliff lip.
            r.beam((35.15, 31.0, 8.86), (35.15, 42.0, 16.86), 0.14, mat="shell", lux=1)
            r.poly([(35.15, 31.0, 8.84), (35.15, 42.0, 16.84), (35.15, 42.0, 16.0), (35.15, 31.0, 8.0)], "balusters", CLEAR | BOTH, lux=1, density=(64, 118), along=(0, 11, 8))
            r.block((30, 41.5, 8), (42, 44, 16), "wave_stone", lux=1)
            r.poly([(30.4, 41.62, 16.92), (35.0, 41.62, 16.92), (35.0, 41.62, 16.08), (30.4, 41.62, 16.08)], "balusters", CLEAR | BOTH, lux=1, density=(64, 118))
            # Timber wharf decking & bollards along Dock_Arch.
            r.block((30.0, 30.5, 7.8), (33.5, 36.5, 8.2), "hull_planks", lux=1)
            for by in (31.2, 35.8):
                r.block((30.4, by - 0.2, 8.2), (30.9, by + 0.2, 9.2), "timber", lux=1)
            # Harbour loading crane / davit jib north of Dock_Arch (hidden from High Overlook vista).
            r.block((33.3, 38.5, 8.0), (33.85, 39.05, 15.6), "timber", lux=1)
            r.beam((33.6, 38.8, 14.9), (31.5, 36.1, 16.2), 0.28, mat="timber", lux=1)
            r.beam((33.6, 38.8, 12.6), (32.3, 37.1, 15.7), 0.18, mat="timber", lux=1)
            # Suspended wooden cargo sling hanging high from the crane jib (chain strips inside Dock_Set).
            r.block((31.05, 35.65, 11.4), (31.95, 36.55, 12.25), "planks", lux=1)
            for dx, dy in ((0.075, 0), (0, 0.075)):
                r.poly([(31.5 - dx, 36.1 - dy, 16.1), (31.5 + dx, 36.1 + dy, 16.1),
                        (31.5 + dx, 36.1 + dy, 12.2), (31.5 - dx, 36.1 - dy, 12.2)], "chain", CLEAR | BOTH, lux=1)
            # Overhead wharf beams, seaward glow window on the east wall, and north frieze.
            for ry in (36.5, 40.5):
                r.block((30.0, ry - 0.45, 19.7), (42.0, ry + 0.45, 21.0), "timber", lux=1)
            sea_window(r, (41.95, 36.0, 14.6), -90, 2.0, 3.0)
            frieze_strip(r, (36.0, 43.94, 19.2), 0, 11.0, 0.72, "lime_trim_3")
        r.lamp((32.5, 33.5, 12.0), AMBER_BIG, 13, style=1)
        r.lamp((40.4, 36.0, 16.0), SEA_MIST, 10)
        r.lamp((36.5, 42.5, 18.5), SEA_MIST, 13)

    with r.at((29, 33, 8), 90):
        r.doorway((0, 0, 0), 4.4, 5.2, 2.0, "Dock_Arch", shape="round", frame=False)

    with r.at((29.5, 43, 16), 90):
        r.doorway((0, 0, 0), 3.4, 4.2, 1.0, "Terrace_East", shape="round", frame=False)

    # North_Terrace: white limewash & iron-banded lighthouse gallery (visually distinct from West_Balcony!).
    with r.zone("North_Terrace", (16, 44, 18)):
        r.box((5, 41, 16), (29, 47, 22.5), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("North_Terrace_Trim", (16, 44, 18)):
            for tx in (14, 20, 26):
                hull_arch(r, (tx, 44.0, 16.0), 90, 6.0, 6.5, depth=0.58, mat="lighthouse_white", crown_mat="iron_plate", leg_w=0.46, knee=1.05)
            # Slate flagstone runner bordered by pale limewash curbs leading west to the tower.
            r.block((7.2, 42.8, 16.0), (28.6, 45.2, 16.08), "slate_floor", lux=1)
            r.block((7.2, 42.55, 16.0), (28.6, 42.8, 16.16), "lighthouse_white", lux=1)
            r.block((7.2, 45.2, 16.0), (28.6, 45.45, 16.16), "lighthouse_white", lux=1)
            # Iron-framed sea-lookout windows on the south (seaward) wall and limewash shelves on the north.
            for wx in (17.0, 23.0):
                sea_window(r, (wx, 41.05, 17.1), 180, 2.2, 3.0, frame_mat="iron_plate")
                r.block((wx - 1.5, 46.55, 16.0), (wx + 1.5, 47.0, 19.6), "slate_shelf", lux=1)
                r.block((wx - 1.62, 46.45, 16.0), (wx - 1.46, 47.0, 19.75), "iron_plate", lux=1)
                r.block((wx + 1.46, 46.45, 16.0), (wx + 1.62, 47.0, 19.75), "iron_plate", lux=1)
                r.block((wx - 1.65, 46.4, 19.55), (wx + 1.65, 47.0, 19.85), "iron_plate", lux=1)
            frieze_strip(r, (17.0, 46.94, 20.6), 0, 22.0, 0.72, "lime_trim_3")
            # Bold white-and-iron lighthouse entrance frame around Tower_Bridge (non-solid).
            door_surround(r, (9.5, 41.03, 16.0), 180, 2.9, 3.9, jamb=0.58, lintel=0.62, mat="lighthouse_white", lintel_mat="iron_plate")
            # Upturned wooden boat resting high on timber wall brackets at the west end (x=5.8).
            upturned_boat_piece(r, (6.0, 44.0, 19.0), 90, length=4.2, beam=1.45, height=1.05)
            r.block((5.0, 42.6, 18.85), (6.5, 42.9, 19.1), "timber", lux=1)
            r.block((5.0, 45.1, 18.85), (6.5, 45.4, 19.1), "timber", lux=1)
        r.chain((17.0, 44.0, 22.5), 1.4)
        r.chain((23.0, 44.0, 22.5), 1.4)
        r.lamp((10, 44, 20.0), AMBER_BIG, 14, style=1)
        r.lamp((17.0, 43.0, 19.2), TURQ, 11)
        r.lamp((24.5, 44, 20.0), SEA_MIST, 13)

    # --- INVERTED LIGHTHOUSE EXTERIOR ---
    r.box((lx - 3.6, ly + 4.0, 14.0), (lx + 3.6, 40.2, 23.5), "lighthouse_white", op="add", density=32, lux=2)
    r.hull(
        [(*p, 24.0) for p in oct_plan(lx, ly, 6.6, 8)]
        + [(*p, 7.0) for p in oct_plan(lx, ly, 4.5, 8)],
        "lighthouse_white", op="add", density=32, lux=2,
    )
    r.prism(oct_plan(lx, ly, 4.3, 8), 2.8, 7.0, "iron_plate", op="add", lux=1)
    # The iron hoops are thin wraps on the tapered stone.
    with r.piece("Lighthouse_Trim", (lx, ly - 5.2, 12)):
        for bz in (21.8, 15.6, 7.4):
            radii = [4.55 + (z - 7) * 2.1 / 17 for z in (bz-.25, bz+.25)]
            bottom, top = [oct_plan(lx, ly, br, 8) for br in radii]
            for i in range(8):
                r.poly([(*top[i-1], bz+.25), (*top[i], bz+.25),
                        (*bottom[i], bz-.25), (*bottom[i-1], bz-.25)], "iron_plate", lux=2, density=20)
        r.hull([(*p, 2.8) for p in oct_plan(lx, ly, 4.4, 8)] + [(lx, ly, 0.3)], "iron_plate", lux=1)
        for wz, wr, ang_deg in ((18.2, 5.73, -112), (13.4, 5.16, -68), (9.2, 4.60, -112)):
            a = math.radians(ang_deg)
            wx, wy = lx + math.cos(a) * wr, ly + math.sin(a) * wr
            with r.at((wx, wy, wz), ang_deg + 90):
                r.poly([(-0.42, -0.38, 0.52), (0.42, -0.38, 0.52), (0.42, -0.38, -0.52), (-0.42, -0.38, -0.52)], "window_warm", GLOW, lux=1)
        for ang_deg in (-135, -45):
            a = math.radians(ang_deg)
            wx, wy = lx + math.cos(a) * 4.05, ly + math.sin(a) * 4.05
            with r.at((wx, wy, 5.0), ang_deg + 90):
                r.poly([(-1.25, -0.05, 1.4), (1.25, -0.05, 1.4), (1.25, -0.05, -1.4), (-1.25, -0.05, -1.4)], "glass", GLOW | BOTH, lux=1)

    # Translucent additive sweeping beam from the Inverted Lighthouse lantern (shown & turned once lit!).
    with r.piece("Lighthouse_Beam", (lx, ly, 5.4), moves=True, hidden=True):
        # Twin crossed additive light fans radiating 34m outward along +X so it cuts across the waves.
        r.poly(
            [(lx + 3.8, ly - 0.5, 5.8), (lx + 34.0, ly - 3.8, 9.2),
             (lx + 34.0, ly + 3.8, 9.2), (lx + 3.8, ly + 0.5, 5.8)],
            "water", ADD | GLOW | BOTH, lux=1,
        )
        r.poly(
            [(lx + 3.8, ly, 6.2), (lx + 34.0, ly, 10.2),
             (lx + 34.0, ly, 2.2), (lx + 3.8, ly, 4.4)],
            "water", ADD | GLOW | BOTH, lux=1,
        )

    r.doorway((lx, 40.5, 16), 2.8, 3.8, 1.0, "Tower_Bridge", shape="round", frame=False)
    with r.zone("Tower_Causeway", (lx, 34, 17.5)):
        r.box((lx - 2.4, ly + 4.9, 14.8), (lx + 2.4, 40.0, 20.2), {"wall": "lighthouse_white", "floor": "sand_marble", "ceiling": "lighthouse_white"}, lux=1)
        with r.piece("Causeway_Step", (lx, 36, 15.4)):
            r.block((lx - 2.4, 36.5, 14.8), (lx + 2.4, 40.0, 16.0), "sand_marble", lux=1)
            r.ramp((lx, 36.5, 16.0), (lx, 33.5, 14.8), width=4.6, mat="sand_marble", thickness=0.4)
            # Weathered plank gangway runner lifted cleanly above the top-porch entry.
            floor_runner(r, (lx, 39.8, 16.0), (lx, 36.5, 16.0), 2.2, "hull_planks", lift=0.04)
            floor_runner(r, (lx, 36.5, 16.0), (lx, 33.5, 14.8), 2.2, "hull_planks", lift=0.05)
            floor_runner(r, (lx, 33.5, 14.8), (lx, 28.2, 14.8), 2.2, "hull_planks", lift=0.04)
            # Heavy iron-banded porch ribs echoing the lighthouse exterior hoops.
            for cy, base_z in ((37.2, 16.0), (33.0, 14.8), (29.3, 14.8)):
                hull_arch(r, (lx, cy, base_z), 0, 4.8, 20.2 - base_z, depth=0.36, mat="iron_plate", crown_mat="timber", leg_w=0.28, knee=0.82)
            # Flanking sea-lit porthole windows looking out over the high cavern vault.
            sea_window(r, (lx - 2.36, 31.1, 16.1), 90, 1.5, 2.0, frame_mat="iron_plate")
            sea_window(r, (lx + 2.36, 31.1, 16.1), -90, 1.5, 2.0, frame_mat="iron_plate")
            # Flush iron-and-shell doorway surround crowning Door_Tower_Top (non-solid).
            door_surround(r, (lx, ly + 4.93, 14.8), 180, 2.5, 3.65, jamb=0.45, lintel=0.52, mat="iron_plate", lintel_mat="shell")
        r.chain((lx - 1.45, ly + 5.4, 20.2), 3.6)
        r.chain((lx + 1.45, ly + 5.4, 20.2), 3.6)
        r.lamp((lx, 36.2, 19.2), AMBER, 10)
        r.lamp((lx, 30.8, 18.4), SEA_MIST, 9)
    r.doorway((lx, ly + 4.55, 14.8), 2.4, 3.6, 1.4, "Tower_Top_Door", door=5, shape="round", frame=False)
    door_leaf(r, "Door_Tower_Top", (lx, ly + 4.55, 14.8), 0, 2.3, 3.5, 0.20, "door_mine")

    # --- INVERTED LIGHTHOUSE 4 DESCENDING INTERIOR ROOMS (stepped gently at 14.8 -> 11.4 -> 8.0 -> 4.6 -> 4.0!) ---
    # Each ramp is a clean 10-step flight with 34 cm risers so player navigation walks smoothly BOTH UP AND DOWN!

    with r.zone("Lighthouse_Log", (lx, ly, 16.8)):
        r.prism(oct_plan(lx, ly, 4.6, 8), 14.8, 19.2, {"wall": "lighthouse_white", "floor": "hull_planks", "ceiling": "lighthouse_white"}, lux=1)
        with r.piece("Log_Furn", (lx, ly, 16.2)):
            r.block((lx - 3.6, ly - 1.2, 14.8), (lx - 2.8, ly + 1.4, 18.4), "slate_shelf", lux=1)
            r.block((lx - 1.5, ly - 2.6, 14.8), (lx + 0.6, ly - 1.6, 15.75), "hull_planks", lux=1)
            r.block((lx - 1.7, ly - 2.7, 15.75), (lx + 0.8, ly - 1.5, 15.92), "wood_dark", lux=1)
        r.hanging_lamp((lx - 0.5, ly, 19.2), 1.1, (1.49, .74, .2), 8, style=1)
        # Blue down the stairwell, with isolated warm light over the log.
        r.lamp((lx + 2.5, ly, 16.8), (.11, .59, .81), 6)
        r.lamp((lx - 1, ly - 1.66, 17.41), (1.39, .76, .19), 6,
               spot=((.32, -.44, -1), 25, 68))

    with r.zone("Lighthouse_Quarters", (lx, ly, 12.8)):
        r.prism(oct_plan(lx, ly, 4.2, 8), 11.2, 14.4, {"wall": "lighthouse_white", "floor": "hull_planks", "ceiling": "lighthouse_white"}, lux=1)
        with r.piece("Quarters_Furn", (lx, ly, 12.4)):
            r.block((lx - 1.2, ly + 2.0, 11.2), (lx + 1.4, ly + 3.4, 11.75), "sand_marble", lux=1)
            r.block((lx - 1.1, ly + 2.1, 11.75), (lx + 0.8, ly + 3.3, 11.90), "blanket", lux=1)
            r.block((lx + 0.85, ly + 2.2, 11.75), (lx + 1.35, ly + 3.2, 12.02), "sand_marble", lux=1)
            r.block((lx + 2.3, ly - 0.8, 11.2), (lx + 3.4, ly + 0.8, 12.8), "iron_plate", lux=1)
            r.block((lx + 2.15, ly - 0.45, 11.4), (lx + 2.32, ly + 0.45, 12.2), "soot", lux=1)
            r.block((lx - 1.0, ly - 3.1, 12.05), (lx + 0.9, ly - 1.9, 12.2), "hull_planks", lux=1)
            r.block((lx - 0.9, ly - 3.0, 11.2), (lx - 0.72, ly - 2.0, 12.05), "timber", lux=1)
            r.block((lx + 0.72, ly - 3.0, 11.2), (lx + 0.9, ly - 2.0, 12.05), "timber", lux=1)
        r.lamp((lx - 1.4, ly + 1.7, 13.6), (.14, .65, .91), 6, style=1)
        r.lamp((lx + 1.9, ly, 12.0), (1.87, .41, .1), 6, name="Keeper_Hearth", style="own")

    # Open stair well 1 (cleanly inside both Log & Quarters octagons!).
    r.box((lx + 0.3, ly - 2.1, 11.2), (lx + 1.9, ly + 2.1, 15.1), "lighthouse_white", lux=1)
    r.portal([(lx + 0.3, ly - 2.1, 14.6), (lx + 1.9, ly - 2.1, 14.6), (lx + 1.9, ly + 2.1, 14.6), (lx + 0.3, ly + 2.1, 14.6)], "Hatch_1")
    with r.piece("Tower_Ramp_1", (lx + 1.1, ly, 13.0)):
        r.stairs((lx + 1.1, ly - 2.1, 14.8), (lx + 1.1, ly + 1.7, 11.2), width=1.5, steps=9, mat="hull_planks")

    with r.zone("Lighthouse_Clockwork", (lx, ly, 9.2)):
        r.prism(oct_plan(lx, ly, 3.7, 8), 7.6, 10.8, {"wall": "iron_plate", "floor": "iron_plate", "ceiling": "lighthouse_white"}, lux=1)
        with r.piece("Lighthouse_Wheel", (lx, ly, 8.2), moves=True):
            r.prism(ring((lx, ly), 1.15, 8), 7.95, 8.35, "iron_rust", lux=1)
            r.prism(ring((lx, ly), 0.28, 6), 7.6, 10.7, "iron_plate", lux=1)
        r.chain((lx - 1.8, ly + 1.4, 10.8), 2.6)
        r.chain((lx + 1.6, ly - 1.5, 10.8), 2.6)
        with r.piece("Clock_Bridge", (lx, ly - 2.1, 7.7), moves=True):
            r.block((lx - 0.8, ly - 2.4, 7.6), (lx - 0.2, ly - 1.8, 7.75), "iron_rust", lux=1)
        with r.piece("Clock_Bridge_whole", (lx, ly - 2.1, 7.7), moves=True, hidden=True):
            r.block((lx - 1.4, ly - 2.5, 7.6), (lx + 1.4, ly - 1.7, 7.8), "iron_plate", lux=1)
        r.lamp((lx, ly, 10.1), (.11, .84, .96), 7)
        r.lamp((lx + 1.5, ly + 1.3, 8.8), AMBER, 7, style=2)

    r.box((lx - 2.1, ly - 2.0, 7.6), (lx - 0.6, ly + 2.0, 11.5), "lighthouse_white", lux=1)
    r.portal([(lx - 2.1, ly - 2.0, 11.0), (lx - 0.6, ly - 2.0, 11.0), (lx - 0.6, ly + 2.0, 11.0), (lx - 2.1, ly + 2.0, 11.0)], "Hatch_2")
    with r.piece("Tower_Ramp_2", (lx - 1.35, ly, 9.4)):
        r.stairs((lx - 1.35, ly + 2.0, 11.2), (lx - 1.35, ly - 1.6, 7.6), width=1.4, steps=9, mat="hull_planks")

    # Room 4: Lighthouse_Lantern (mirrors angled at 155, 25, 220 so the center lamp & south sea view are framed cleanly!).
    with r.zone("Lighthouse_Lantern", (lx, ly, 5.4)):
        r.prism(oct_plan(lx, ly, 3.4, 8), 4.0, 7.2, {"wall": "iron_plate", "floor": "iron_plate", "ceiling": "iron_plate"}, lux=1)
        with r.piece("Lantern_Pedestal", (lx, ly, 4.9)):
            r.prism(ring((lx, ly), 0.50, 6), 4.0, 5.1, "iron_plate", lux=1)
            r.prism(ring((lx, ly), 0.30, 6), 5.1, 5.75, "glass", flags=GLOW, collision="glass", lux=1)
        for idx, ang_deg in enumerate((155, 25, 220), 1):
            a = math.radians(ang_deg)
            mx, my = lx + math.cos(a) * 1.65, ly + math.sin(a) * 1.65
            with r.at((mx, my, 4.0), ang_deg + 90), r.piece(f"Mirror_{idx}", (0, 0, 1.2), moves=True):
                r.block((-0.48, -0.08, 0.25), (0.48, 0.08, 2.25), "gold_leaf", lux=1)
                r.poly([(-0.38, -0.10, 2.12), (0.38, -0.10, 2.12), (0.38, -0.10, 0.35), (-0.38, -0.10, 0.35)], "glass", GLOW, lux=1)
        r.lamp((lx, ly, 6.2), (.51, 2.18, 2.34), 12, name="Lighthouse_Lamp", style="own")
        r.lamp((lx, ly - 1.4, 6.4), (.64, .31, .08), 6)

    r.box((lx + 0.5, ly - 1.9, 4.0), (lx + 1.9, ly + 1.9, 7.9), "iron_plate", lux=1)
    r.portal([(lx + 0.5, ly - 1.9, 7.4), (lx + 1.9, ly - 1.9, 7.4), (lx + 1.9, ly + 1.9, 7.4), (lx + 0.5, ly + 1.9, 7.4)], "Hatch_3")
    with r.piece("Tower_Ramp_3", (lx + 1.2, ly, 5.8), near_first=(lx, ly, 5.6)):
        r.stairs((lx + 1.2, ly - 1.9, 7.6), (lx + 1.2, ly + 1.5, 4.0), width=1.3, steps=9, mat="iron_plate")

    r.doorway((lx, ly - 3.55, 4.0), 2.5, 2.8, 1.4, "Lantern_South_View", shape="flat", frame=False)
    with r.at((lx + 3.55, ly, 4.0), -90):
        r.doorway((0, 0, 0), 2.3, 2.9, 1.4, "Lantern_Exit", shape="flat", frame=False)
    with r.piece("Lantern_Bridge", (15.5, ly, 2.0)):
        r.ramp((lx + 3.95, ly, 4.0), (19.5, ly, 0.0), width=2.4, mat="iron_plate", thickness=0.35)


def basin_and_exit(r):
    """Deep Basin Arena (Big Fish), Basin Watch Alcove (Bed 5), House Threshold, and Fish Belly."""
    r.doorway((2, 41, -6), 11.0, 11.0, 2.0, "Basin_Sea_Mouth", shape="round", frame=False)
    r.doorway((22, 41, 0), 3.4, 4.0, 2.0, "Pier_Short_Gate", door=7, shape="round", frame=False)
    door_leaf(r, "Door_Pier_Short", (22, 41, 0), 0, 3.3, 3.9, 0.18, "gate_iron", CLEAR | BOTH, single_span=False)

    # Deep_Basin: grand octagonal amphitheatre & kindness pool with warm braziers vs turquoise bowl light!
    with r.zone("Deep_Basin", (2, 57, 2)):
        r.prism(oct_plan(2, 57, 16.25, 8), -6, 14, {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, density=32, lux=2)
        with r.piece("Basin_Rims", (2, 57, -3), near_first=(2, 57, -4.2)):
            r.block((10, 42, -6), (18, 72, 0), "sand_marble", lux=1)
            r.block((-14, 42, -6), (-6, 72, 0), "sand_marble", lux=1)
            r.block((-6, 65, -6), (10, 73, 0), "sand_marble", lux=1)
            r.ramp((10, 52, 0), (3, 52, -6), width=4.0, mat="sand_marble", thickness=0.6)
            r.ramp((-6, 52, 0), (1, 52, -6), width=4.0, mat="sand_marble", thickness=0.6)
            r.ramp((-9, 54, 0), (-9, 64, 4), width=3.0, mat="sand_marble", thickness=0.5)
            r.block((-13, 64, 3.5), (-4, 70, 4.0), "wave_stone", lux=1)
            # Sea-shell triumphal arch framing Door_House_Gate on the north wall.
            r.block((-1.0, 71.2, 0), (-0.2, 72.0, 5.2), "shell", lux=1)
            r.block((4.2, 71.2, 0), (5.0, 72.0, 5.2), "shell", lux=1)
            r.block((-1.2, 71.0, 4.6), (5.2, 72.0, 5.4), "shell", lux=1)
            # Warm brazier plinths along the arena rim.
            for bx, by in ((11.0, 53.5), (11.0, 62.5), (-7.0, 53.5), (2.0, 69.5)):
                r.prism(ring((bx, by), 0.42, 6), 0, 1.1, "iron_plate", lux=1)
                r.block((bx - 0.22, by - 0.22, 1.1), (bx + 0.22, by + 0.22, 1.45), "window_warm", flags=GLOW, lux=1)
        for px, py in ((12.0, 49), (12.0, 58), (12.0, 66), (-8.0, 49), (-8.0, 58)):
            r.column((px, py, 0), 8.0, 0.72, 6, mat="wave_stone", trim="shell")
        with r.piece("Basin_Water", (2, 57, -3.0), moves=True):
            r.poly([(-12, 43, -3.0), (-12, 70, -3.0), (15, 70, -3.0), (15, 43, -3.0)], "water", WATER | BOTH, density=16, lux=3)
        r.lamp((2, 57, 9.5), TURQ_BIG, 24)
        r.lamp((2, 57, -1.5), TURQ_BIG, 16)
        r.lamp((11.0, 53.5, 3.0), AMBER_BIG, 14)
        r.lamp((11.0, 62.5, 3.0), AMBER_BIG, 14)
        r.lamp((-7.0, 53.5, 3.0), AMBER_BIG, 14)
        r.lamp((2.0, 69.5, 3.5), HOUSE_WARM, 15)

    with r.zone("Basin_Watch", (22.5, 48, 2)):
        r.box((18, 42, 0), (27, 56, 5.2), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Watch_Furn", (22.5, 47, 1.5)):
            # Harbourmaster's timber hull-ribs, wainscoting, and wave frieze.
            for wy in (45.2, 49.5, 53.4):
                hull_arch(r, (22.5, wy, 0.0), 0, 9.0, 5.2, depth=0.38, mat="timber", crown_mat="shell", leg_w=0.32, knee=0.92)
            r.block((26.86, 42.2, 0.0), (27.0, 55.8, 1.25), "hull_planks", lux=1)
            r.block((18.0, 42.2, 0.0), (18.14, 51.0, 1.25), "hull_planks", lux=1)
            frieze_strip(r, (26.94, 49.0, 3.85), -90, 13.0, 0.65, "lime_trim_3")
            # Sheltered bed platform (Bed_Basin_Watch).
            r.block((24.6, 45.5, 0), (26.6, 48.2, 0.50), "sand_marble", lux=1)
            r.block((24.7, 45.6, 0.50), (26.5, 48.1, 0.64), "blanket", lux=1)
            # Central hearth brazier with glowing coals & tapered iron chimney hood suspended overhead!
            r.prism(ring((22.0, 49.5), 0.48, 6), 0, 1.0, "iron_plate", lux=1)
            r.prism(ring((22.0, 49.5), 0.34, 6), 1.0, 1.18, "window_warm", flags=GLOW, lux=1)
            r.hull(
                [(*p, 2.72) for p in ring((22.0, 49.5), 1.15, 6)]
                + [(*p, 3.85) for p in ring((22.0, 49.5), 0.42, 6)],
                "iron_plate", lux=1,
            )
            r.prism(ring((22.0, 49.5), 0.36, 6), 3.85, 5.2, "soot", lux=1)
            # North watch-wall lookout window & flush shell frame around Watch_To_Basin (non-solid).
            sea_window(r, (22.5, 55.94, 1.55), 0, 2.4, 2.5)
            door_surround(r, (18.03, 53.0, 0.0), 90, 3.25, 3.85, jamb=0.48, lintel=0.55)
        r.lamp((22.0, 49.5, 1.75), (1.85, .92, .25), 8, style=1)
        r.lamp((20.0, 53.0, 3.6), SEA_MIST, 10)
        r.lamp((25.7, 46.1, 2.4), (.13, .76, 1.03), 6)
    with r.at((17.5, 53.0, 0), 90):
        r.doorway((0, 0, 0), 3.2, 3.8, 2.2, "Watch_To_Basin", shape="round", frame=False)

    # Door_House_Gate north behind Deep_Basin -> House_Threshold (wet stone giving way to rose wallpaper!).
    r.doorway((2, 73.0, 0), 3.6, 4.5, 2.2, "House_Gate", door=6, shape="round", frame=False)
    door_leaf(r, "Door_House_Gate", (2, 73.0, 0), 0, 3.5, 4.4, 0.32, "door_seal")

    with r.zone("House_Threshold", (2, 82, 2)):
        r.box((-3, 74, 0), (7, 79, 5.8), {"wall": "wave_stone", "floor": "sand_marble", "ceiling": "wave_stone"}, lux=1)
        r.box((-3, 79, 0), (7, 90, 5.8), {"wall": "paper_rose", "floor": "boards", "ceiling": "ceiling_plaster"}, lux=1)
        with r.piece("Threshold_House_Trim", (2, 84, 2)):
            # Sea-side coastal rib before the threshold.
            hull_arch(r, (2.0, 76.4, 0.0), 0, 10.0, 5.8, depth=0.42, mat="wave_stone", crown_mat="shell", leg_w=0.45, knee=1.0)
            # Double-faced transitional arch at y=79 where wet sea stone becomes domestic hallway!
            r.block((-3.0, 78.6, 0.0), (-2.25, 79.0, 5.8), "shell", lux=1)
            r.block((6.25, 78.6, 0.0), (7.0, 79.0, 5.8), "shell", lux=1)
            r.block((-3.0, 78.6, 4.9), (7.0, 79.0, 5.8), "shell", lux=1)
            r.block((-3.0, 79.0, 0.0), (-2.32, 79.42, 5.8), "wainscot", lux=1)
            r.block((6.32, 79.0, 0.0), (7.0, 79.42, 5.8), "wainscot", lux=1)
            r.block((-3.0, 79.0, 5.0), (7.0, 79.42, 5.8), "ceiling_plaster", lux=1)
            frieze_strip(r, (2.0, 78.56, 4.98), 0, 8.6, 0.65, "lime_trim_3")
            # House-side wainscot, ceiling beams, cornice, and quiet dark-glass domestic windows.
            r.block((-3.0, 79.0, 0), (-2.88, 90.0, 1.25), "wainscot", lux=1)
            r.block((6.88, 79.0, 0), (7.0, 90.0, 1.25), "wainscot", lux=1)
            r.block((-3.0, 79.4, 5.5), (-2.78, 90.0, 5.8), "ceiling_plaster", lux=1)
            r.block((6.78, 79.4, 5.5), (7.0, 90.0, 5.8), "ceiling_plaster", lux=1)
            for hy in (82.0, 85.4, 88.2):
                r.block((-3.0, hy - 0.16, 5.38), (7.0, hy + 0.16, 5.8), "wood_dark", lux=1)
            sea_window(r, (-2.94, 83.6, 1.8), 90, 1.8, 2.5, mat="window_dark", frame_mat="wainscot", glow=False)
            sea_window(r, (6.94, 83.6, 1.8), -90, 1.8, 2.5, mat="window_dark", frame_mat="wainscot", glow=False)
            # Moulded doorframe around Exit_House and hallway carpet.
            r.block((0.2, 89.6, 0), (3.8, 89.95, 4.2), "wainscot", lux=1)
            r.block((0.0, 89.5, 4.15), (4.0, 89.95, 4.48), "wood_dark", lux=1)
            mapped_panel(r, (2.0, 89.55, 0.0), 0, 2.8, 3.9, "door_leaf", lux=0.5)
            r.poly([(0.6, 79.5, 0.02), (0.6, 89.2, 0.02), (3.4, 89.2, 0.02), (3.4, 79.5, 0.02)], "carpet", lux=1)
        r.lamp((2, 76.5, 4.2), SEA_MIST, 10)
        r.hanging_lamp((2, 84.5, 5.8), 1.3, HOUSE_WARM, 13, style=1)
        r.lamp((2, 88.2, 2.8), AMBER, 8)

    with r.zone("Fish_Belly", (92, 0, -9)):
        r.box((88, -6, -11), (96, 6, -6.5), {"wall": "wave_stone", "floor": "hull_planks", "ceiling": "wave_stone"}, lux=1)
        with r.piece("Belly_Ribs_And_Boat", (92, 0, -9)):
            for by in (-4.0, -1.5, 1.5, 4.0):
                for sx in (-1, 1):
                    r.beam((92 + sx * 3.8, by, -11.0), (92 + sx * 3.1, by, -7.2), 0.35, mat="shell", lux=1)
                    r.beam((92 + sx * 3.1, by, -7.2), (92, by, -6.6), 0.35, mat="shell", lux=1)
            # Dark gullet opening framed by curving shell ribs at the far end (y=6).
            r.poly([(90.2, 5.94, -7.5), (93.8, 5.94, -7.5), (93.8, 5.94, -10.8), (90.2, 5.94, -10.8)], "black", lux=1)
            r.beam((89.6, 5.85, -11.0), (90.2, 5.85, -7.5), 0.42, mat="shell", lux=1)
            r.beam((94.4, 5.85, -11.0), (93.8, 5.85, -7.5), 0.42, mat="shell", lux=1)
            r.beam((90.1, 5.85, -7.45), (93.9, 5.85, -7.45), 0.42, mat="shell", lux=1)
            # Swallowed tattered sail draped across an upper rib.
            r.poly([(88.8, 1.5, -7.4), (91.4, 1.5, -6.8), (90.8, 1.5, -9.2), (88.9, 1.5, -9.6)], "lighthouse_white", BOTH, lux=1)
            with r.at((91.2, 1.5, -11.0), 18):
                r.prism([(-0.85, -1.8), (0.85, -1.8), (0.95, 0.8), (0, 2.1), (-0.95, 0.8)], 0, 0.72, "hull_planks", lux=1)
        r.hanging_lamp((92, -0.5, -6.5), 1.5, AMBER, 9, style=1)
        r.lamp((92.5, 3.8, -9.8), CRYSTAL, 6)


def place_marks(r):
    """Place all kinds.py marks: exits, goals, title, beds, signs, doors, beasts, drawings, scene, crystals, audio."""
    lx, ly = 9.5, 23.0

    r.thing("title", (0, -24.5, 12), 90, name="The_Sea")
    r.thing("exit", (0, -35.4, 12.6), 270, 1, 4, 100, name="Exit_Shaft")
    r.thing("exit", (2, 88.8, 0), 90, 6, 0, 220, 1, name="Exit_House")

    r.thing("goal", (0, -23.0, 12), 90, 1, name="Goal_Look")
    r.thing("goal", (-5.5, -16.5, 0), 90, 2, name="Goal_Tide", target="sea_tide")
    r.thing("goal", (-7.8, 5.2, 5.4), 60, 3, name="Goal_Ship", target="ship_sail")
    r.thing("goal", (lx, ly - 1.5, 4.0), 270, 4, name="Goal_Lighthouse", target="lighthouse_lit")
    r.thing("goal", (2, 57, -5.8), 90, 5, name="Goal_Basin", target="Door_House_Gate")
    r.thing("goal", (2, 88.0, 0), 90, 6, name="Goal_House")

    r.thing("bed", (-35.7, -14.6, 0.66), 315, 1, 2, name="Bed_Shell_Hut")
    r.thing("bed", (46.1, 13.4, 4.64), 135, 2, 2, name="Bed_Coral_Grotto")
    r.thing("bed", (-46.5, 8.2, -3.42), 45, 3, 1, name="Bed_Wreck_Cove")
    r.thing("bed", (lx, ly + 2.7, 11.90), 270, 4, 2, name="Bed_Lighthouse_Keeper")
    r.thing("bed", (25.6, 46.8, 0.64), 180, 5, 2, name="Bed_Basin_Watch")

    r.thing("sign", (-5.5, -15.6, 0), 270, 10, 110, 0, name="Tide_Sign", target="sea_tide")
    r.thing("sign", (33.0, -4.0, 0), 180, 10, 110, 0, name="Tide_Sign_Coral", target="sea_tide")
    r.thing("sign", (12.0, 51.0, 0), 180, 10, 110, 0, name="Tide_Sign_Basin", target="sea_tide")

    r.thing("door", (0, -28.5, 12), 90, 1, 0, 0, 1, 360, name="Door_Shaft")
    r.thing("door", (-7.5, -24.5, 12), 180, 2, 0, 2, 1, 350, name="Door_West_Short")
    r.thing("door", (14.5, -34.5, 6), 0, 3, 0, 2, 1, 340, name="Door_Coral_Short")
    r.thing("door", (-42, 24.5, -4), 270, 4, 0, 0, 2, 300, name="Door_Chalk")
    r.thing("door", (lx, ly + 4.55, 14.8), 90, 5, 0, 0, 1, 350, name="Door_Tower_Top")
    r.thing("door", (2, 73.0, 0), 270, 6, 0, 1, 3, 440, name="Door_House_Gate", target="Exit_House")
    r.thing("door", (22, 41, 0), 90, 7, 0, 2, 1, 380, name="Door_Pier_Short")

    r.thing("lamp", (lx, ly, 5.8), 270, 6, 0, 0, 0, name="Lighthouse_Lamp", target="lighthouse_lit")
    r.thing("light", (9.5, 16.5, 5.8), 270, 0, name="Lighthouse_Sea_Glow")
    r.thing("lamp", (lx + 2.0, ly, 11.8), 180, 5, 0, 1, 0, name="Keeper_Hearth")

    r.thing("wheel", (-9.5, 3.0, 5.6), 30, 0, 0, name="Ship_Wheel", target="ship_sail")
    r.thing("wheel", (lx, ly, 8.2), 0, 0, 0, name="Lighthouse_Wheel", target="mirror_turn")
    r.thing("bell", (-46.0, 18.5, -1.6), 0, 3, name="Wreck_Bell")
    r.thing("bell", (lx - 0.5, ly - 2.1, 15.95), 90, 5, name="Tower_Bell")
    r.thing("ring", (4.5, 9.0, 3.8), 90, 18, name="Pier_Ring")
    r.thing("ring", (35.0, 25.5, 11.5), 180, 18, name="Reef_Ring")
    r.thing("ring", (-9.0, 65.0, 6.5), 0, 18, name="Basin_Ring_W")
    r.thing("ring", (12.0, 62.0, 6.5), 180, 18, name="Basin_Ring_E")
    r.thing("ruin", (37.0, 27.2, 8.0), 90, 0, 0, name="Coral_Bridge")
    r.thing("ruin", (lx, ly - 2.1, 7.7), 0, 0, 0, name="Clock_Bridge")
    r.thing("fall", (59.3, 20.0, 4.0), 180, 45, name="Waterfall_Fall")
    r.thing("crack", (47.2, 6.5, 1.5), 180, 0, name="Grotto_Grate")

    r.thing("picture", (-9.5, -18.5, -3.2), 90, 4, name="Draw_Fish")
    r.thing("picture", (-42.0, 32.5, -3.2), 270, 7, name="Draw_House")
    r.thing("scene", (-5.2, 9.8, 6.2), 56, 5, 450, name="Scene_Ship_Bow")

    r.thing("beast", (4.5, 4.0, 3.2), 270, 5, 0, 0, 100, 6, name="Pier_Fish")
    r.thing("beast", (40.0, -3.0, 2.8), 180, 5, 0, 0, 100, 6, name="Coral_Fish")
    r.thing("beast", (-37.0, 16.0, 1.5), 0, 5, 0, 0, 100, 5, name="Wreck_Fish")
    r.thing("beast", (2.0, 56.0, 2.5), 270, 5, 0, 0, 100, 5, name="Basin_Fish")
    r.thing("beast", (18.0, 16.0, 12.5), 180, 3, 0, 0, 100, 3, name="Cavern_Birds")
    r.thing("beast", (-40.0, 14.0, 6.5), 270, 4, 0, 0, 100, 1, name="Wreck_Moon")
    r.thing("beast", (-36.0, 9.5, -2.4), 315, 6, 1, 11, 100, 1, name="Sand_Soldier")
    r.thing("beast", (lx + 0.5, ly + 1.6, 7.6), 270, 6, 1, 3, 100, 1, name="Clock_Soldier")
    r.thing("beast", (1.5, 11.5, 1.2), 140, 14, 2, 0, 100, 1, name="Big_Fish", target="Door_House_Gate")
    r.thing("way", (-10.0, 14.0, 1.5), 90, name="Big_Fish_1")
    r.thing("way", (2.0, 28.0, 1.5), 0, name="Big_Fish_2")
    r.thing("way", (12.0, 10.0, 1.5), 270, name="Big_Fish_3")
    r.thing("way", (2.0, 57.0, -2.5), 90, name="Big_Fish_4")

    r.thing("way", (-7.8, 5.2, 3.8), -34, name="Ship_Stop_0")
    r.thing("way", (0.2, 4.2, 3.8), 0, name="Ship_Stop_1")
    r.thing("way", (-22.0, 14.5, 3.8), 160, name="Ship_Stop_2")
    r.thing("way", (25.2, 33.0, 7.8), 0, name="Ship_Stop_3")

    r.thing("chest", (-40.2, 14.2, -2.35), 206, 3, name="Wreck_Chest")
    r.thing("chest", (55.5, 26.2, 12.0), 270, 3, name="Shrine_Chest")
    r.thing("loose", (3.2, -13.0, 0.0), 0, 2, name="Beach_Barrel")
    r.thing("loose", (-11.0, -16.5, 0.0), 0, 3, name="Beach_Ball")
    r.thing("loose", (lx - 1.8, ly + 2.0, 14.8), 0, 2, name="Log_Barrel")
    r.thing("figure", (93.2, -1.8, -11.0), 220, 0, 0, 38, 0, 0, name="horse")

    crystals = [
        ("Crys_Overlook", (5.5, -26.0, 12.0), 1),
        ("Crys_HalfShell", (13.4, -16.2, 0.0), 1),
        ("Crys_Grotto_1", (2.8, -17.8, -4.0), 1),
        ("Crys_Grotto_2", (-17.5, -18.2, -4.0), 1),
        ("Crys_Ship_Hold", (-8.5, 3.5, 5.3), 1),
        ("Crys_Wreck_1", (-48.5, 22.0, -4.0), 1),
        ("Crys_Wreck_2", (-32.0, 6.0, -4.0), 1),
        ("Crys_Chalk_1", (-44.8, 31.8, -4.0), 1),
        ("Crys_Chalk_2", (-39.2, 31.8, -4.0), 2),
        ("Crys_West_Balc", (-37.5, -22.2, 12.0), 1),
        ("Crys_Coral_Low", (46.5, -11.5, 0.0), 1),
        ("Crys_Coral_Grate", (47.6, 6.5, 0.0), 2),
        ("Crys_Coral_Up", (31.5, 26.8, 8.0), 1),
        ("Crys_Waterfall_1", (59.5, 26.8, 12.0), 1),
        ("Crys_Waterfall_2", (51.0, 26.8, 12.0), 2),
        ("Crys_Tower_Log", (lx - 3.3, ly + 2.2, 14.8), 1),
        ("Crys_Tower_Clock", (lx + 2.2, ly - 1.8, 7.6), 1),
        ("Crys_Lantern_Walk", (17.5, ly, 0.0), 1),
        ("Crys_Basin_Floor", (2.0, 60.0, -6.0), 1),
        ("Crys_Belly", (92.8, 4.2, -11.0), 2),
    ]
    for cname, pos, worth in crystals:
        r.thing("crystal", pos, 0, worth, name=cname)

    r.thing("area", (2, 57, -2.0), 0, 1200, 1200, 400, 1, name="Basin_Kind_Area", target="basin_water_check")
    r.thing("area", (92, 0, -9.0), 0, 400, 500, 200, 1, name="Belly_Zone_Area", target="belly_light_check")

    r.thing("sound", (0, 6, 2.0), 0, 0, 180, 45, name="Hum_Sea_Waves")
    r.thing("sound", (59.0, 20.0, 10.0), 0, 0, 210, 22, name="Hum_Waterfall")
    r.thing("sound", (-9.0, -15.5, -2.5), 0, 0, 140, 16, name="Hum_Grotto")
    r.thing("sound", (2, 57, 0.0), 0, 0, 160, 26, name="Hum_Basin")
    r.thing("sound", (-42.0, 31.0, -2.5), 0, 6, 110, 10, name="Hum_Chalk_Crys")

    for rname, pos, rtype in (
        ("Ac_Shaft", (0, -32.5, 14), 3),
        ("Ac_Overlook", (0, -24.5, 14), 6),
        ("Ac_Sea", (0, 8, 6), 6),
        ("Ac_Shell", (-33.5, -16.5, 2), 1),
        ("Ac_Grotto", (-10, -15.5, -2.5), 6),
        ("Ac_Wreck", (-40, 14, 2), 6),
        ("Ac_Chalk", (-42, 29, -2), 1),
        ("Ac_Coral_L", (39, -2, 4), 6),
        ("Ac_Coral_U", (39, 20, 8), 6),
        ("Ac_Waterfall", (55, 20, 10), 6),
        ("Ac_Tower_Log", (lx, ly, 16.8), 1),
        ("Ac_Tower_Qtr", (lx, ly, 12.8), 1),
        ("Ac_Tower_Clk", (lx, ly, 9.2), 4),
        ("Ac_Tower_Lan", (lx, ly - 1.5, 4.5), 6),
        ("Ac_Basin", (2, 57, 2), 6),
        ("Ac_Watch", (22.5, 47, 2), 1),
        ("Ac_House", (2, 84, 2), 8),
        ("Ac_Belly", (92, 0, -9), 1),
    ):
        r.thing("room", pos, 0, rtype, name=rname)

    # Decorative storytelling figures (appended after all gameplay marks so indices stay fixed).
    # Shaft_Landing: quiet supplies & a small shell beside the entrance bench.
    r.thing("figure", (-3.6, -35.2, 12.0), 35, 0, 0, 75, 0, 0, name="giant_shell")
    r.thing("figure", (-3.7, -31.7, 12.0), 20, 0, 0, 100, 0, 0, name="bucket")
    r.thing("figure", (3.55, -30.5, 12.0), 15, 0, 0, 100, 0, 0, name="crate")
    r.thing("figure", (3.6, -31.6, 12.0), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (3.55, -30.5, 12.82), 50, 0, 0, 115, 0, 0, name="cup")

    # Cliff_Stair_Upper: giant shell seat & tea left on the south landing plinth.
    r.thing("figure", (11.15, -35.55, 6.42), 125, 0, 0, 125, 0, 0, name="giant_shell")
    r.thing("figure", (9.95, -35.62, 6.42), 30, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (10.35, -35.55, 6.42), 120, 0, 0, 115, 0, 0, name="cup")

    # Cliff_Stair_Lower: small boat propped on chocks at the bend with barrel and bucket.
    r.thing("figure", (-7.15, -35.3, 0.28), 65, 0, 0, 88, 0, 0, name="boat")
    r.thing("figure", (-6.35, -36.35, 0.0), 0, 0, 0, 95, 0, 0, name="barrel")
    r.thing("figure", (-5.65, -36.35, 0.0), 40, 0, 0, 100, 0, 0, name="bucket")

    # West_Stack_Stair: mid-landing shell & barrel, top-landing supply nook.
    r.thing("figure", (-47.35, -11.5, 4.85), 0, 0, 0, 95, 0, 0, name="giant_shell")
    r.thing("figure", (-46.55, -12.6, 4.0), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (-46.8, -26.8, 12.0), 25, 0, 0, 100, 0, 0, name="crate")
    r.thing("figure", (-46.8, -26.8, 12.82), 80, 0, 0, 120, 0, 0, name="teapot")
    r.thing("figure", (-46.4, -26.9, 12.82), 15, 0, 0, 120, 0, 0, name="cup")

    # West_Balcony: giant shells set as chairs along the sea windows, with a small tea table.
    r.thing("figure", (-35.2, -21.85, 12.0), 285, 0, 0, 135, 0, 0, name="giant_shell")
    r.thing("figure", (-28.0, -21.85, 12.0), 260, 0, 0, 145, 0, 0, name="giant_shell")
    r.thing("figure", (-20.0, -21.85, 12.0), 280, 0, 0, 140, 0, 0, name="giant_shell")
    r.thing("figure", (-24.0, -22.2, 12.0), 0, 0, 0, 95, 0, 0, name="table")
    r.thing("figure", (-24.15, -22.2, 12.78), 35, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (-23.65, -22.1, 12.78), 110, 0, 0, 115, 0, 0, name="cup")
    r.thing("figure", (-12.5, -26.9, 12.0), 75, 0, 0, 100, 0, 0, name="chair")

    # Shell_Hut: lived-in tea table, rag rug, curtains by bed, book & spinning top on shell shelf.
    r.thing("figure", (-33.5, -16.4, 0.02), 15, 0, 0, 115, 0, 0, name="rag_rug")
    r.thing("figure", (-33.6, -18.2, 0.0), 270, 0, 0, 95, 0, 0, name="chair")
    r.thing("figure", (-33.9, -19.3, 0.84), 25, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (-33.3, -19.2, 0.84), 110, 0, 0, 115, 0, 0, name="cup")
    r.thing("figure", (-33.6, -19.55, 0.84), 0, 0, 0, 110, 0, 0, name="bowl")
    r.thing("figure", (-37.1, -16.3, 0.92), 18, 0, 0, 110, 0, 0, name="book")
    r.thing("figure", (-37.1, -17.1, 0.92), 0, 0, 0, 62, 0, 0, name="spinning_top")
    r.thing("figure", (-36.1, -13.85, 0.45), 225, 0, 0, 95, 0, 0, name="curtains")

    # Under_Pier_Grotto: beached rowboat & barrels under the pilings, toy block & cup by chalk_05.
    r.thing("figure", (0.2, -13.2, -4.0), 165, 0, 0, 92, 0, 0, name="boat")
    r.thing("figure", (2.6, -15.4, -4.0), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (2.5, -16.3, -4.0), 35, 0, 0, 100, 0, 0, name="bucket")
    r.thing("figure", (-3.5, -12.8, -4.0), 210, 0, 0, 90, 0, 0, name="giant_shell")
    r.thing("figure", (-8.05, -18.45, -4.0), 20, 0, 0, 26, 0, 0, name="toy_block")
    r.thing("figure", (-8.05, -18.45, -3.43), 80, 0, 0, 115, 0, 0, name="cup")

    # Wreck_Passage: stranded shell, barrel & bucket tucked cleanly inside the bend floor.
    r.thing("figure", (-34.65, -15.65, -4.0), 40, 0, 0, 78, 0, 0, name="giant_shell")
    r.thing("figure", (-34.0, -16.35, -4.0), 0, 0, 0, 88, 0, 0, name="barrel")
    r.thing("figure", (-34.75, -14.8, -4.0), 15, 0, 0, 95, 0, 0, name="bucket")

    # Wreck_Cove: washed-up cargo round the Toy Wreck, warm rug by Bed 3, shell & toy near Chalk Door.
    r.thing("figure", (-43.2, 13.8, -4.0), 35, 0, 0, 105, 0, 0, name="crate")
    r.thing("figure", (-43.5, 14.9, -4.0), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (-37.8, 17.5, -4.0), 22, 0, 0, 115, 0, 0, name="floe")
    r.thing("figure", (-45.0, 9.2, -3.98), 20, 0, 0, 105, 0, 0, name="rag_rug")
    r.thing("figure", (-45.8, 11.1, -4.0), 10, 0, 0, 95, 0, 0, name="crate")
    r.thing("figure", (-45.8, 11.1, -3.22), 65, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (-45.5, 10.9, -3.22), 140, 0, 0, 115, 0, 0, name="cup")
    r.thing("figure", (-32.2, 21.8, -4.0), 225, 0, 0, 135, 0, 0, name="giant_shell")
    r.thing("figure", (-44.7, 22.8, -4.0), 310, 0, 0, 32, 0, 0, name="toy_block")
    r.thing("figure", (-39.0, 22.7, -4.0), 240, 0, 0, 88, 0, 0, name="giant_shell")

    # Chalk_Room: a quiet child-scaled memory of home before the House drawing.
    r.thing("figure", (-42.0, 30.2, -3.98), 0, 0, 0, 120, 0, 0, name="rag_rug")
    r.thing("figure", (-39.5, 30.1, -4.0), 165, 0, 0, 72, 0, 0, name="table")
    r.thing("figure", (-39.5, 29.1, -4.0), 85, 0, 0, 75, 0, 0, name="chair")
    r.thing("figure", (-39.65, 30.1, -3.41), 40, 0, 0, 105, 0, 0, name="teapot")
    r.thing("figure", (-39.2, 30.0, -3.41), 115, 0, 0, 105, 0, 0, name="cup")
    r.thing("figure", (-39.45, 30.35, -3.41), 0, 0, 0, 100, 0, 0, name="bowl")
    r.thing("figure", (-44.6, 29.6, -4.0), 25, 0, 0, 28, 0, 0, name="toy_block")
    r.thing("figure", (-44.2, 28.7, -4.0), 0, 0, 0, 62, 0, 0, name="spinning_top")

    # Coral_Lower: giant shell overlooking the drowned bell pool, floe, and barrels by the rock pier.
    r.thing("figure", (39.6, -9.8, 0.0), 45, 0, 0, 120, 0, 0, name="giant_shell")
    r.thing("figure", (40.3, -10.2, 0.0), 15, 0, 0, 105, 0, 0, name="crate")
    r.thing("figure", (40.3, -10.2, 0.85), 90, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (42.8, -0.3, -0.18), 18, 0, 0, 110, 0, 0, name="floe")
    r.thing("figure", (31.5, 3.6, 0.0), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (31.6, 2.6, 0.0), 30, 0, 0, 100, 0, 0, name="bucket")

    # Coral_Upper: lived-in Bed 2 alcove, shell seat at the retaining wall, and garden bench above.
    r.thing("figure", (44.4, 14.6, 4.02), 135, 0, 0, 105, 0, 0, name="rag_rug")
    r.thing("figure", (43.8, 12.9, 4.0), 70, 0, 0, 95, 0, 0, name="chair")
    r.thing("figure", (42.8, 19.8, 4.0), 260, 0, 0, 118, 0, 0, name="giant_shell")
    r.thing("figure", (44.6, 23.2, 8.0), 180, 0, 0, 95, 0, 0, name="bench")

    # Coral_Gallery: small shell & censer accent tucked inside the southeast bend.
    r.thing("figure", (32.6, -34.0, 6.0), 215, 0, 0, 75, 0, 0, name="giant_shell")
    r.thing("figure", (32.0, -34.5, 8.2), 0, 1, -1, 88, 0, 0, name="censer")

    # Waterfall_Gorge: ice floe & giant shell beside the plunge pool, small bowl on shrine ledge.
    r.thing("figure", (57.2, 14.4, 4.0), 32, 0, 0, 115, 0, 0, name="floe")
    r.thing("figure", (55.0, 14.2, 4.0), 65, 0, 0, 112, 0, 0, name="giant_shell")
    r.thing("figure", (54.2, 26.8, 12.0), 20, 0, 0, 120, 0, 0, name="bowl")
    r.thing("figure", (56.8, 26.8, 12.0), 110, 0, 0, 120, 0, 0, name="cup")

    # Tower_Dock: wharf cargo beneath the crane and keeper's rest nook on the east apron.
    r.thing("figure", (31.5, 36.0, 8.2), 18, 0, 0, 100, 0, 0, name="crate")
    r.thing("figure", (32.4, 35.8, 8.2), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (31.8, 35.0, 8.2), 45, 0, 0, 100, 0, 0, name="bucket")
    r.thing("figure", (40.5, 31.2, 8.0), 180, 0, 0, 95, 0, 0, name="bench")
    r.thing("figure", (40.6, 42.9, 16.0), 12, 0, 0, 100, 0, 0, name="crate")
    r.thing("figure", (39.6, 43.1, 16.0), 0, 0, 0, 100, 0, 0, name="barrel")

    # North_Terrace: keeper's log lectern, oil barrels & crates tucked against the north wall.
    r.thing("figure", (23.0, 45.9, 16.0), 270, 0, 0, 100, 0, 0, name="lectern")
    r.thing("figure", (17.0, 45.9, 16.0), 270, 0, 0, 100, 0, 0, name="bench")
    r.thing("figure", (12.4, 46.1, 16.0), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (11.3, 46.1, 16.0), 22, 0, 0, 100, 0, 0, name="crate")
    r.thing("figure", (11.3, 46.1, 16.82), 60, 0, 0, 115, 0, 0, name="book")

    # Tower_Causeway: oil barrel & keeper's waiting chair beside the top lighthouse door.
    r.thing("figure", (7.65, 30.2, 14.8), 0, 0, 0, 95, 0, 0, name="barrel")
    r.thing("figure", (7.75, 29.2, 14.8), 35, 0, 0, 95, 0, 0, name="bucket")
    r.thing("figure", (11.2, 30.8, 14.8), 180, 0, 0, 95, 0, 0, name="chair")

    # Basin_Watch: harbourmaster's tea desk, warm rug & curtains by Bed 5.
    r.thing("figure", (23.6, 46.8, 0.02), 90, 0, 0, 110, 0, 0, name="rag_rug")
    r.thing("figure", (26.75, 46.8, 0.72), 180, 0, 0, 100, 0, 0, name="curtains")
    r.thing("figure", (24.9, 54.4, 0.0), 180, 0, 0, 95, 0, 0, name="table")
    r.thing("figure", (24.8, 53.3, 0.0), 90, 0, 0, 95, 0, 0, name="chair")
    r.thing("figure", (25.1, 54.4, 0.78), 45, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (24.55, 54.35, 0.78), 130, 0, 0, 115, 0, 0, name="cup")
    r.thing("figure", (24.8, 54.65, 0.78), 15, 0, 0, 105, 0, 0, name="book")
    r.thing("figure", (19.0, 44.2, 0.0), 0, 0, 0, 100, 0, 0, name="barrel")
    r.thing("figure", (19.1, 45.3, 0.0), 25, 0, 0, 100, 0, 0, name="crate")

    # House_Threshold: warm domestic hallway furnishings & one last shell on the floorboards.
    r.thing("figure", (2.0, 78.7, 0.02), 0, 0, 0, 125, 0, 0, name="rag_rug")
    r.thing("figure", (-2.6, 83.6, 1.4), 0, 0, 0, 115, 0, 0, name="curtains")
    r.thing("figure", (6.6, 83.6, 1.4), 180, 0, 0, 115, 0, 0, name="curtains")
    r.thing("figure", (-1.85, 86.2, 0.0), 0, 0, 0, 95, 0, 0, name="table")
    r.thing("figure", (-1.85, 85.1, 0.0), 85, 0, 0, 95, 0, 0, name="chair")
    r.thing("figure", (-1.95, 86.2, 0.78), 30, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (-1.55, 86.1, 0.78), 110, 0, 0, 115, 0, 0, name="cup")
    r.thing("figure", (-1.8, 86.45, 0.78), 0, 0, 0, 105, 0, 0, name="bowl")
    r.thing("figure", (5.85, 86.0, 0.0), 180, 0, 0, 95, 0, 0, name="bench")
    r.thing("figure", (6.8, 81.8, 1.65), 180, 0, 0, 120, 0, 0, name="coat_hook")
    r.thing("figure", (5.7, 80.6, 0.0), 215, 0, 0, 78, 0, 0, name="giant_shell")

    # Fish_Belly: swallowed shore debris tucked around the plank boat and wooden horse.
    r.thing("figure", (94.3, 1.8, -11.0), 0, 0, 0, 95, 0, 0, name="barrel")
    r.thing("figure", (94.4, 0.6, -11.0), 35, 0, 0, 95, 0, 0, name="crate")
    r.thing("figure", (94.4, 0.6, -10.22), 70, 0, 0, 115, 0, 0, name="teapot")
    r.thing("figure", (89.5, -2.5, -11.0), 40, 0, 0, 92, 0, 0, name="chair")
    r.thing("figure", (89.6, 3.6, -11.0), 320, 0, 0, 95, 0, 0, name="giant_shell")
    r.thing("figure", (90.2, -4.2, -11.0), 15, 0, 0, 100, 0, 0, name="bucket")


def build(r):
    """Build The Sea That Was Told in excavation order."""
    r.emit("ambient", (0.046, 0.081, 0.12))
    r.storeys = {
        "grotto_low": -3,
        "beach_mid": 1,
        "reef_upper": 5,
        "dock_clock": 9,
        "overlook_high": 13.5,
    }
    r.sections = {
        "north_south": ("x", 0),
        "east_west": ("y", 6),
        "lighthouse": ("x", 9.5),
    }
    with r.palette("sea"):
        entry_and_stairs(r)
        sea_cavern(r)
        beach_and_grotto(r)
        west_wing(r)
        east_wing(r)
        north_and_lighthouse(r)
        basin_and_exit(r)
        place_marks(r)
