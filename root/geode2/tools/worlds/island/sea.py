"""Four distant sea places around the island, reached by boat or a long swim:
a hollow chalk sea stack with a skylight, a drowned steeple with its bell,
a sandbank wreck where birds nest, and a glowing night ring over something
large that sleeps beneath the water. No lamps, no hanging lights, and
nothing that looks like a way on.
"""
import numpy as np
import worldkit as k
from .land import B, X, Z, dist


def stack(w):
    """SW hollow chalk sea stack (30, 198): arched water entry facing the pier,
    open skylight at the crown, and a mossy inner shelf holding Mote 3.
    """
    cx, cz = 30, 198
    r = dist(cx, cz)
    ang = np.arctan2(Z - cz, X - cx)
    flute = 1.0 + 0.14 * np.sin(5 * ang + 0.4) + 0.08 * np.cos(9 * ang)

    # Outer tapering chalk-and-tidestone spire rising from seabed (y=19) to y=55.
    for y in range(19, 56):
        t = (y - 19) / 36.0
        rad = (11.5 * (1.0 - 0.34 * t) + 0.8 * np.sin(t * np.pi)) * flute
        ring = r <= rad
        mat = "tidestone" if y <= 31 else ("chalk" if y <= 53 else "grass")
        w.type[:, :, y][ring] = k.block(mat)

    # Hollow cathedral grotto inside (y=22..50), flooded to sea level (y=29).
    for y in range(22, 51):
        t = (y - 22) / 28.0
        in_r = 6.8 * (1.0 - 0.45 * t)
        cav = r <= in_r
        w.type[:, :, y][cav] = k.block("water" if y < 30 else "air")

    # Round skylight punched cleanly through the summit (y=50..56) so sky light pours in.
    sky = r <= 2.9
    for y in range(50, 57):
        w.type[:, :, y][sky] = k.block("air")

    # Wide arched sea entrance facing NE toward the boathouse pier (+x, -z) so a boat
    # rows straight into the sunlit pool without catching on rock.
    for step in range(4, 15):
        ex = cx + int(round(step * 0.72))
        ez = cz - int(round(step * 0.69))
        for dx in range(-3, 4):
            for dz in range(-3, 4):
                if dx * dx + dz * dz > 10:
                    continue
                arch_top = 39 - (dx * dx + dz * dz) // 2
                for y in range(24, arch_top + 1):
                    w.type[ex + dx, ez + dz, y] = k.block("water" if y < 30 else "air")

    # Narrow secondary tide-slit to the south-west so water light glints through.
    B(w, (cx - 12, 26, cz + 2), (cx - 5, 29, cz + 3), "water")
    B(w, (cx - 12, 30, cz + 2), (cx - 5, 34, cz + 3), "air")

    # Low mossy rock shelf curving along the back-west wall (step from water y=29 -> 30 -> 31).
    B(w, (cx - 5, 29, cz + 1), (cx - 3, 30, cz + 4), "tidestone")
    B(w, (cx - 6, 30, cz + 2), (cx - 4, 31, cz + 4), "mossrock")
    B(w, (cx - 6, 32, cz + 1), (cx - 3, 35, cz + 4), "air")
    B(w, (cx - 6, 32, cz + 4), (cx - 6, 32, cz + 4), "fern")
    w.mark("mote", cx - 4.5, 32, cz + 2.5, number=3)


def steeple(w):
    """NW sunken steeple (34, 44): drowned stone nave on the seabed, weathered
    belfry arches rising out of the tide, hanging bell, and Mote 6 up by the bell.
    """
    cx, cz = 34, 44

    # Submerged nave ruins resting on the seabed (y=19..26) east of the tower.
    B(w, (cx + 4, 19, cz - 4), (cx + 15, 20, cz + 4), "old_slab")
    for z in (cz - 4, cz + 4):
        B(w, (cx + 4, 21, z), (cx + 15, 25, z), "old_brick")
        for x in (cx + 7, cx + 11):
            B(w, (x, 22, z), (x + 1, 24, z), "water")
    B(w, (cx + 15, 21, cz - 4), (cx + 15, 26, cz + 4), "old_brick")
    B(w, (cx + 15, 22, cz - 1), (cx + 15, 25, cz + 1), "water")

    # Square stone tower shaft rising from seabed (y=19) to belfry floor (y=36).
    B(w, (cx - 4, 19, cz - 4), (cx + 4, 36, cz + 4), "old_brick")
    B(w, (cx - 3, 21, cz - 3), (cx + 3, 29, cz + 3), "water")
    B(w, (cx - 3, 30, cz - 3), (cx + 3, 35, cz + 3), "air")
    # Tidestone algae collar right at the waterline (y=28..30).
    for y in (28, 29, 30):
        for x in range(cx - 4, cx + 5):
            for z in (cz - 4, cz + 4):
                w.type[x, z, y] = k.block("tidestone")
        for z in range(cz - 4, cz + 5):
            for x in (cx - 4, cx + 4):
                w.type[x, z, y] = k.block("tidestone")

    # Broken water-level archway on the south and east sides so one can row inside.
    B(w, (cx - 2, 26, cz + 4), (cx + 2, 29, cz + 4), "water")
    B(w, (cx - 2, 30, cz + 4), (cx + 2, 34, cz + 4), "air")
    B(w, (cx + 4, 26, cz - 2), (cx + 4, 29, cz + 2), "water")
    B(w, (cx + 4, 30, cz - 2), (cx + 4, 33, cz + 2), "air")

    # Belfry floor (y=36) with central rope-hatch opening and carved cornice.
    B(w, (cx - 4, 36, cz - 4), (cx + 4, 36, cz + 4), "old_carved")
    B(w, (cx - 3, 36, cz - 3), (cx + 3, 36, cz + 3), "old_slab")
    B(w, (cx - 1, 36, cz - 3), (cx + 1, 36, cz - 1), "air")

    # Four slender corner piers (y=37..43) framing the open belfry arches on all four sides.
    for dx in (-3, 3):
        for dz in (-3, 3):
            B(w, (cx + dx, 37, cz + dz), (cx + dx, 43, cz + dz), "old_pillar")
            B(w, (cx + dx, 37, cz + dz), (cx + dx, 37, cz + dz), "old_slab")
    # Arched lintels at y=43 and dark timber bell-yoke beam across the belfry.
    B(w, (cx - 3, 43, cz - 3), (cx + 3, 43, cz + 3), "old_carved")
    B(w, (cx - 2, 43, cz - 2), (cx + 2, 43, cz + 2), "air")
    B(w, (cx - 3, 42, cz), (cx + 3, 42, cz), "beam")
    # Ringable bronze bell suspended from the yoke beam.
    B(w, (cx, 41, cz), (cx, 41, cz), "bell2")
    w.mark("prop", cx + 0.5, 39.5, cz + 0.5, model="bell", yaw=0)

    # Steep stepped pyramidal slate spire rising y=44..50 (one side weathered away).
    for step in range(4):
        s = 3 - step
        y = 44 + step * 2
        B(w, (cx - s, y, cz - s), (cx + s, y + 1, cz + s), "old_roof")
    B(w, (cx, 51, cz), (cx, 53, cz), "old_carved")
    # Weather-worn gap in the north-east roof slope.
    B(w, (cx + 1, 45, cz - 3), (cx + 3, 47, cz - 1), "air")

    # Damp bell-rope ladder along the north inner wall from water (y=29) up into the belfry (y=37).
    B(w, (cx - 2, 30, cz - 3), (cx + 2, 30, cz - 2), "old_slab")
    k.ladder(w, (cx, 29, cz - 3), 9, "ropework")
    w.mark("mote", cx + 0.5, 37, cz + 1.5, number=6)


def wreck(w):
    """SE sandbank wreck (196, 194): crescent golden shoal, tilted timber hull
    ribs and snapped mast, with nesting island birds and a shore crab.
    """
    cx, cz = 196, 194
    # Crescent shoal rising gently from seabed (y=19) to dry sand crest (y=30..31).
    for ox, oz, rad, top in (
        (-5, 3, 9.0, 30), (0, 0, 10.5, 31), (5, -4, 8.5, 30), (9, -7, 6.0, 29),
    ):
        d = dist(cx + ox, cz + oz)
        for y in range(19, top + 1):
            frac = max(0.0, 1.0 - (y - 19) / max(1, top - 18))
            m = d <= rad * (0.45 + 0.55 * frac)
            w.type[:, :, y][m] = k.block("sand" if y >= 27 else "seabed")
    # Clear air above the sand crest so nothing overhangs.
    dry = dist(cx, cz) <= 13.0
    for y in range(32, 42):
        w.type[:, :, y][dry] = k.block("air")

    # Half-buried tilted ship keel & deck planks along NW-SE axis.
    for i in range(-5, 6):
        hx = cx + i
        hz = cz - i // 2
        hy = 30 + (1 if i >= 0 else 0)
        # Keel and canted plank hull floor.
        B(w, (hx, hy, hz - 1), (hx, hy, hz + 2), "planks")
        # Starboard side buried low; port side lifted high with exposed curved ribs.
        B(w, (hx, hy + 1, hz + 2), (hx, hy + 1, hz + 2), "palewood")
        if i % 2 == 0 and abs(i) <= 4:
            rib_h = 4 - abs(i) // 2
            B(w, (hx, hy + 1, hz - 2), (hx, hy + rib_h, hz - 2), "beam")
            B(w, (hx, hy + rib_h, hz - 1), (hx, hy + rib_h, hz - 1), "beam")
    # Bowed prow timber jutting skyward at the SE end.
    for step in range(5):
        B(w, (cx + 5 + step // 2, 31 + step, cz - 2 - step // 2),
          (cx + 5 + step // 2, 31 + step, cz - 2 - step // 2), "beam")

    # Snapped leaning mast stub with a tattered strip of weathered sailcloth & rope.
    B(w, (cx - 1, 31, cz), (cx - 1, 37, cz), "log")
    B(w, (cx, 35, cz), (cx + 2, 35, cz), "palewood")
    B(w, (cx + 1, 33, cz), (cx + 2, 34, cz), "sailcloth")
    B(w, (cx - 1, 34, cz - 1), (cx - 1, 36, cz - 1), "ropework")
    B(w, (cx - 4, 31, cz + 3), (cx - 4, 31, cz + 3), "crate")

    # Woven nest of windgrass & blossom tucked high inside the upturned prow ribs.
    B(w, (cx + 2, 32, cz - 1), (cx + 3, 32, cz), "windgrass")
    B(w, (cx + 3, 33, cz - 1), (cx + 3, 33, cz - 1), "blossom")
    w.mark("prop", cx + 2.5, 33, cz - 0.5, model="island_bird", yaw=135)
    w.mark("prop", cx - 0.5, 38, cz + 0.5, model="island_bird", yaw=310)
    w.mark("prop", cx - 5.5, 31, cz + 3.5, model="crab", yaw=45)


def sleeper(w):
    """NE ring of glowing water (200, 36): deep dark basin ringed on the seabed
    by recessed blue crystal and glowcaps, framing a huge sleeping coiled form
    completely submerged beneath calm water.
    """
    cx, cz = 200, 36
    r = dist(cx, cz)

    # Deepen the seabed locally down to y=16 inside r<=16 so the deep water reads rich and dark.
    basin = r <= 16.0
    for y in range(17, 30):
        w.type[:, :, y][basin] = k.block("water")
    w.type[:, :, 16][basin] = k.block("seabed")

    # Submerged luminous seabed ring (r=9.8..12.2 at y=24..25, 4-5 blocks under
    # calm water — clearly glows on the dark sea at night with zero lamps).
    ring = (r >= 9.8) & (r <= 12.2)
    ang = np.arctan2(Z - cz, X - cx)
    ring_bright = ring & (np.sin(ang * 12) > -0.35)
    for y in range(17, 25):
        w.type[:, :, y][ring] = k.block("tidestone")
    w.type[:, :, 25][ring_bright] = k.block("crystal_blue")
    # Scatter pale underwater glowcaps right along the inner rim of the stone ring.
    for i in range(16):
        a = i * (2.0 * np.pi / 16.0)
        gx = int(round(cx + 10.2 * np.cos(a)))
        gz = int(round(cz + 10.2 * np.sin(a)))
        w.type[gx, gz, 25] = k.block("glowcap")

    # Monumental coiled sleeping sea creature completely submerged inside the ring (y=17..27),
    # 2 to 5 blocks beneath the calm y=29 water surface so a boat glides right over it
    # while one looks straight down on its sleeping silhouette.
    for step in range(44):
        t = step / 43.0
        a = 0.4 + t * 5.05
        sr = 7.4 - 4.3 * t
        bx = cx + sr * np.cos(a)
        bz = cz + sr * np.sin(a)
        thick = 1.2 + 2.3 * np.sin(t * np.pi)
        top_y = int(round(23 + 3.8 * np.sin(t * np.pi)))
        d = dist(bx, bz)
        for y in range(17, top_y + 1):
            frac = max(0.30, 1.0 - (y - 17) / max(1.0, top_y - 16.0))
            m = d <= thick * frac
            mat = "bone" if (step % 3 == 0 and y >= top_y - 1) else ("basalt" if y < top_y else "tidestone")
            w.type[:, :, y][m] = k.block(mat)

    # Tucked sleeping head near center (cx+2, cz-2, y=22..26) with two pale opal eye slits.
    w.fill(k.ellipsoid((cx + 2.2, 24.0, cz - 1.8), (3.4, 2.6, 2.5)), "basalt")
    B(w, (cx + 4, 26, cz - 3), (cx + 4, 26, cz - 3), "crystal_opal")
    B(w, (cx + 4, 26, cz - 1), (cx + 4, 26, cz - 1), "crystal_opal")
    # Ensure every block above y=27 remains calm open water up to y=29 so boats clear cleanly.
    for y in range(28, 30):
        w.type[:, :, y][basin] = k.block("water")


def build(w):
    """Add all four distant offshore places to the island's sea."""
    stack(w)
    steeple(w)
    wreck(w)
    sleeper(w)
