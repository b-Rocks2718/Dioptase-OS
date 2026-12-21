#!/usr/bin/env python3
"""
OVERDRIVE Build-Time Asset, 3D Mesh, Font, Sprite & Music Generator.

Generates:
  - assets.s       (Dioptase assembly read-only tables: palettes, shade tables,
                    3D supercar meshes, roadside sprites, tile font, HW sprites,
                    trig LUTs, compiled songs, mu-law mix tables)
  - assets_data.h  (C extern declarations & sizes shared by guest & host builds)
  - assets_host.c  (C data file for native gcc host tests & preview renderer)
  - music.dat      (8-bit mu-law instrument sample bank loaded at runtime)
"""

import math
import os
import struct
import sys
import zlib
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import songs

SAMPLE_RATE = 25000

def rgb8_to_bgr12(r, g, b):
    """Pack 8-bit RGB into Dioptase 12-bit 0x0BGR."""
    r4 = max(0, min(15, int(round(r * 15.0 / 255.0))))
    g4 = max(0, min(15, int(round(g * 15.0 / 255.0))))
    b4 = max(0, min(15, int(round(b * 15.0 / 255.0))))
    return (b4 << 8) | (g4 << 4) | r4

def lerp(a, b, t):
    return a + (b - a) * t

# ---------------------------------------------------------------------------
# 1. Master 256-color Palette + 6 Biome 16-level Shade/Fog Tables
# ---------------------------------------------------------------------------

def build_palette():
    """
    256 RGB8 colors arranged in 16 semantic 16-color ramps:
      0: Transparent(0) + Neutral Grays / Chrome (1..15)
      1: Asphalt / Dark Slate (16..31)
      2: Emerald / Dioptase Teal (32..47)
      3: Electric Cyan / Sky (48..63)
      4: Deep Cobalt / Ocean Blue (64..79)
      5: Neon Magenta / Violet (80..95)
      6: Racing Crimson / Red (96..111)
      7: Sunset Orange / Flame (112..127)
      8: Solar Gold / Yellow (128..143)
      9: Desert Sand / Ochre / Canyon (144..159)
     10: Palm / Alpine Forest Green (160..175)
     11: Ice / Snow / Cool White (176..191)
     12: Volcanic Magma / Ember (192..207)
     13: Bark / Bronze / Earth (208..223)
     14: Tinted Canopy / Glossy Glass (224..239)
     15: Neon Accents / Special Emissive (240..255)
    """
    ramps = [
        # (dark_rgb, mid_rgb, bright_rgb)
        ((10, 12, 16),   (120, 126, 138), (255, 255, 255)),  # 0: Grays / Chrome
        ((14, 16, 22),   (56, 60, 72),    (168, 174, 188)),  # 1: Asphalt / Slate
        ((4, 38, 30),    (14, 178, 132),  (138, 255, 218)),  # 2: Dioptase Emerald
        ((6, 36, 58),    (16, 196, 245),  (180, 252, 255)),  # 3: Electric Cyan
        ((8, 20, 62),    (24, 108, 224),  (140, 212, 255)),  # 4: Cobalt / Ocean
        ((40, 8, 58),    (218, 32, 202),  (255, 160, 248)),  # 5: Neon Magenta
        ((52, 6, 12),    (218, 20, 26),   (255, 84, 42)),    # 6: Racing Crimson
        ((58, 18, 4),    (246, 112, 18),  (255, 212, 124)),  # 7: Sunset Orange
        ((64, 44, 6),    (248, 204, 24),  (255, 250, 176)),  # 8: Solar Gold
        ((64, 38, 20),   (212, 148, 86),  (252, 226, 172)),  # 9: Sand / Canyon
        ((8, 40, 14),    (38, 156, 56),   (148, 236, 120)),  # 10: Palm / Grass Green
        ((44, 66, 98),   (152, 194, 232), (242, 248, 255)),  # 11: Ice / Snow
        ((42, 8, 6),     (238, 66, 14),   (255, 222, 92)),   # 12: Magma / Ember
        ((32, 18, 10),   (126, 78, 42),   (216, 168, 120)),  # 13: Wood / Bronze
        ((8, 14, 28),    (26, 54, 96),    (148, 214, 255)),  # 14: Glossy Dark Canopy Glass
        ((24, 16, 48),   (128, 255, 48),  (255, 255, 255)),  # 15: Neon Lime/Special
    ]
    pal = []
    for r_idx, (c0, c1, c2) in enumerate(ramps):
        for i in range(16):
            if r_idx == 0 and i == 0:
                pal.append((0, 0, 0))
                continue
            t = i / 15.0
            if t < 0.5:
                u = t * 2.0
                c = (lerp(c0[0], c1[0], u), lerp(c0[1], c1[1], u), lerp(c0[2], c1[2], u))
            else:
                u = (t - 0.5) * 2.0
                c = (lerp(c1[0], c2[0], u), lerp(c1[1], c2[1], u), lerp(c1[2], c2[2], u))
            pal.append((int(round(c[0])), int(round(c[1])), int(round(c[2]))))
    return pal

BIOME_FOGS = [
    (228, 192, 138),  # 0: Emerald Coast (warm sunlit coastal horizon mist)
    (28, 16, 62),     # 1: Neon Metropolis (deep electric indigo night haze)
    (234, 158, 96),   # 2: Red Rock Canyon (warm golden desert haze)
    (22, 42, 74),     # 3: Alpine Midnight (cold starlit blue mist)
    (118, 36, 18),    # 4: Volcanic Caldera (smoky ember glow haze)
    (12, 18, 46),     # 5: Starlight Skyway (deep orbital cosmos)
]

def build_shade_tables(pal):
    """
    For each biome (0..5), build 16 shade levels of 256 12-bit 0x0BGR entries:
      levels 0..9:  normal -> distance fog blend (0 = crisp near, 9 = soft horizon haze)
      levels 10..11: dark shadow / tunnel interior shading
      levels 12..15: subtle headlight / lamp / metallic highlight boost
    """
    tables = []
    for b_idx, fog in enumerate(BIOME_FOGS):
        btab = []
        for lv in range(16):
            row = []
            for ci, (r, g, b) in enumerate(pal):
                if lv <= 9:
                    f = (lv / 9.0) ** 1.35 * 0.88
                    nr = lerp(r, fog[0], f)
                    ng = lerp(g, fog[1], f)
                    nb = lerp(b, fog[2], f)
                elif lv == 10:
                    nr, ng, nb = r * 0.58, g * 0.58, b * 0.65
                elif lv == 11:
                    nr, ng, nb = r * 0.34, g * 0.34, b * 0.42
                else:
                    boost = (lv - 11) * 0.10
                    nr = lerp(r, 255.0, boost)
                    ng = lerp(g, 255.0, boost)
                    nb = lerp(b, 255.0, boost)
                row.append(rgb8_to_bgr12(nr, ng, nb))
            btab.append(row)
        tables.append(btab)
    return tables

# ---------------------------------------------------------------------------
# 2. True 3D Sculpted Supercar Meshes
# ---------------------------------------------------------------------------

MAT_BODY = 0
MAT_BODY_DARK = 1
MAT_STRIPE = 2
MAT_CANOPY = 3
MAT_WING = 4
MAT_WHEEL = 5
MAT_TAILLIGHT = 6
MAT_HEADLIGHT = 7
MAT_EXHAUST = 8
MAT_DIFFUSER = 9

def make_car_mesh(style='gtr'):
    """
    Build a watertight, non-overlapping, sculpted 3D arcade supercar / F1 mesh:
      X: -1060..+1060 (right positive)
      Y: 0..+800      (up positive, 0 = tire contact plane)
      Z: -1560..+1660 (forward positive; camera looks toward +Z from behind -Z)
    Each triangle is (a, b, c, nx, ny, nz, mat, sort_bias).
    """
    verts = []
    tris = []

    def add_v(x, y, z):
        idx = len(verts)
        verts.append((int(round(x)), int(round(y)), int(round(z))))
        return idx

    def add_tri(a, b, c, mat, force_normal=None, bias=0):
        va, vb, vc = verts[a], verts[b], verts[c]
        ux, uy, uz = vb[0] - va[0], vb[1] - va[1], vb[2] - va[2]
        wx, wy, wz = vc[0] - va[0], vc[1] - va[1], vc[2] - va[2]
        nx = uy * wz - uz * wy
        ny = uz * wx - ux * wz
        nz = ux * wy - uy * wx
        ln = math.sqrt(nx * nx + ny * ny + nz * nz)
        if ln < 1e-6:
            return
        nx, ny, nz = nx / ln, ny / ln, nz / ln
        if force_normal is not None:
            dot = nx * force_normal[0] + ny * force_normal[1] + nz * force_normal[2]
            if dot < 0:
                b, c = c, b
                nx, ny, nz = -nx, -ny, -nz
        tris.append((a, b, c, int(round(nx * 256)), int(round(ny * 256)), int(round(nz * 256)), mat, int(bias)))

    def add_quad(a, b, c, d, mat, outward, bias=0):
        add_tri(a, b, c, mat, outward, bias)
        add_tri(a, c, d, mat, outward, bias)

    def add_wheel(x0, x1, y0, y1, z0, z1, is_left, open_top=False):
        """Chamfered 6-sided round-reading slick tire with subtle hexagonal metallic alloy rim."""
        ym = (y0 + y1) * 0.5
        zm = (z0 + z1) * 0.5
        yr = (y1 - y0) * 0.5
        zr = (z1 - z0) * 0.5
        # 6-point chamfered octagon-like profile in (y, z)
        cz = zr * 0.56
        cy = yr * 0.42
        pts_yz = [
            (y0,      zm - cz),  # 0: bottom-rear
            (y0,      zm + cz),  # 1: bottom-front
            (ym - cy, z1),       # 2: lower-front
            (ym + cy, z1),       # 3: upper-front
            (y1,      zm + cz),  # 4: top-front
            (y1,      zm - cz),  # 5: top-rear
            (ym + cy, z0),       # 6: upper-rear
            (ym - cy, z0),       # 7: lower-rear
        ]
        # Compact 6-sided silhouette (skip lower-front/lower-rear split to stay super lean!)
        p6 = [
            (y0,      zm - cz),  # 0: bottom-rear
            (y0,      zm + cz),  # 1: bottom-front
            (ym,      z1),       # 2: mid-front
            (y1,      zm + cz),  # 3: top-front
            (y1,      zm - cz),  # 4: top-rear
            (ym,      z0),       # 5: mid-rear
        ]
        vi = [add_v(x0, py, pz) for (py, pz) in p6]
        vo = [add_v(x1, py, pz) for (py, pz) in p6]

        # Tread bands around circumference (rear, top-rear, top, top-front, front)
        # Normal points outward from wheel center
        add_quad(vi[0], vo[0], vo[5], vi[5], MAT_WHEEL, (0, -0.35, -0.93))
        add_quad(vi[5], vo[5], vo[4], vi[4], MAT_WHEEL, (0,  0.45, -0.89))
        if open_top:
            add_quad(vi[4], vo[4], vo[3], vi[3], MAT_WHEEL, (0, 1.0, 0))
        add_quad(vi[3], vo[3], vo[2], vi[2], MAT_WHEEL, (0,  0.45,  0.89))
        add_quad(vi[2], vo[2], vo[1], vi[1], MAT_WHEEL, (0, -0.35,  0.93))

        # Outer sidewall (chamfered 6-gon = 4 tris) + clean hexagonal metallic alloy rim (4 tris)
        ox = x0 if is_left else x1
        sgn = -1.0 if is_left else 1.0
        sv = vi if is_left else vo
        add_tri(sv[0], sv[1], sv[2], MAT_WHEEL, (sgn, 0.15, 0))
        add_tri(sv[0], sv[2], sv[3], MAT_WHEEL, (sgn, 0.15, 0))
        add_tri(sv[0], sv[3], sv[4], MAT_WHEEL, (sgn, 0.15, 0))
        add_tri(sv[0], sv[4], sv[5], MAT_WHEEL, (sgn, 0.15, 0))

        # Inner sidewall for exposed F1 wheels so wheels look solid from every garage angle!
        if open_top:
            iv = vo if is_left else vi
            add_tri(iv[0], iv[2], iv[1], MAT_WHEEL, (-sgn, 0.1, 0))
            add_tri(iv[0], iv[3], iv[2], MAT_WHEEL, (-sgn, 0.1, 0))
            add_tri(iv[0], iv[4], iv[3], MAT_WHEEL, (-sgn, 0.1, 0))
            add_tri(iv[0], iv[5], iv[4], MAT_WHEEL, (-sgn, 0.1, 0))

        # Small round-reading hexagonal silver alloy rim centered on outer face
        hx = ox + sgn * 10
        ry = yr * 0.44
        rz = zr * 0.44
        h = [
            add_v(hx, ym - ry * 0.85, zm - rz * 0.45),
            add_v(hx, ym - ry * 0.85, zm + rz * 0.45),
            add_v(hx, ym,             zm + rz * 0.92),
            add_v(hx, ym + ry * 0.85, zm + rz * 0.45),
            add_v(hx, ym + ry * 0.85, zm - rz * 0.45),
            add_v(hx, ym,             zm - rz * 0.92),
        ]
        add_tri(h[0], h[1], h[2], MAT_HEADLIGHT, (sgn, 0.15, 0), bias=-320)
        add_tri(h[0], h[2], h[3], MAT_HEADLIGHT, (sgn, 0.15, 0), bias=-320)
        add_tri(h[0], h[3], h[4], MAT_HEADLIGHT, (sgn, 0.15, 0), bias=-320)
        add_tri(h[0], h[4], h[5], MAT_HEADLIGHT, (sgn, 0.15, 0), bias=-320)

    # =========================================================================
    # STYLE 'f1': TRUE OPEN-WHEEL FORMULA 1 RACER (real gaps between wheels & body!)
    # =========================================================================
    if style == 'f1':
        # --- 1. Long Slender Tapered F1 Monocoque & Nose Cone (z = +260..+1640) ---
        # Narrow all the way from cockpit to tip -> huge visible open gap beside front wheels!
        n_bl = add_v(-240,  90,  240); n_br = add_v( 240,  90,  240)
        n_tl = add_v(-220, 320,  240); n_tr = add_v( 220, 320,  240)
        m_bl = add_v(-175,  95,  960); m_br = add_v( 175,  95,  960)
        m_tl = add_v(-155, 255,  960); m_tr = add_v( 155, 255,  960)
        t_bl = add_v(-115,  90, 1630); t_br = add_v( 115,  90, 1630)
        t_tl = add_v(-100, 185, 1615); t_tr = add_v( 100, 185, 1615)

        add_quad(n_tl, n_tr, m_tr, m_tl, MAT_BODY, (0, 0.96, 0.25))     # Upper monocoque
        add_quad(m_tl, m_tr, t_tr, t_tl, MAT_BODY, (0, 0.95, 0.30))     # Tapered nose top
        add_quad(n_bl, n_tl, m_tl, m_bl, MAT_BODY, (-0.97, 0.12, 0.15)) # Left nose rear
        add_quad(m_bl, m_tl, t_tl, t_bl, MAT_BODY, (-0.97, 0.12, 0.15)) # Left nose tip
        add_quad(n_br, m_br, m_tr, n_tr, MAT_BODY, ( 0.97, 0.12, 0.15)) # Right nose rear
        add_quad(m_br, t_br, t_tr, m_tr, MAT_BODY, ( 0.97, 0.12, 0.15)) # Right nose tip
        add_quad(t_bl, t_tl, t_tr, t_br, MAT_BODY_DARK, (0, 0.1, 1.0))  # Nose cone tip

        # Crisp center F1 nose stripe
        ns0 = add_v(-44, 195, 1560); ns1 = add_v( 44, 195, 1560)
        ns2 = add_v( 70, 328,  280); ns3 = add_v(-70, 328,  280)
        add_quad(ns0, ns3, ns2, ns1, MAT_STRIPE, (0, 0.97, 0.22), bias=-550)

        # --- 2. Iconic Wide Low-Slung F1 Front Aero Wing (spans full wheel-to-wheel width!) ---
        fw_fl = add_v(-960,  58, 1680); fw_fr = add_v( 960,  58, 1680)
        fw_ft = add_v(-960,  96, 1665); fw_frt = add_v( 960,  96, 1665)
        fw_rl = add_v(-940, 128, 1340); fw_rr = add_v( 940, 128, 1340)
        fw_rb = add_v(-940,  72, 1340); fw_rrb = add_v( 940,  72, 1340)
        add_quad(fw_ft, fw_rl, fw_rr, fw_frt, MAT_WING, (0, 0.95, 0.30), bias=-420)   # Wide red mainplane top
        add_quad(fw_fl, fw_ft, fw_frt, fw_fr, MAT_BODY_DARK, (0, 0.1, 1.0), bias=-450)# Crisp leading edge
        add_quad(fw_rb, fw_rrb, fw_rr, fw_rl, MAT_BODY_DARK, (0, 0.1, -1.0))          # Trailing edge

        # Sleek compact red F1 Front Wing Endplates (low aero profile, NOT giant yellow boxes!)
        for sgn in (-1, 1):
            ex = sgn * 965
            fe0 = add_v(ex,  52, 1685)
            fe1 = add_v(ex, 148, 1650)
            fe2 = add_v(ex, 162, 1330)
            fe3 = add_v(ex,  58, 1335)
            add_quad(fe0, fe1, fe2, fe3, MAT_WING, (sgn, 0, 0), bias=-500)
            add_quad(fe0, fe3, fe2, fe1, MAT_BODY_DARK, (-sgn, 0, 0), bias=-460)

        # --- 3. Compact Sculpted Mid-Body F1 Sidepods (z = -840..+240 -> REAL GAP to front & rear wheels!) ---
        s_rbl = add_v(-640,  68, -840); s_rbr = add_v( 640,  68, -840)
        s_rtl = add_v(-600, 325, -820); s_rtr = add_v( 600, 325, -820)
        s_fbl = add_v(-760,  68,  240); s_fbr = add_v( 760,  68,  240)
        s_ftl = add_v(-715, 335,  210); s_ftr = add_v( 715, 335,  210)

        # Sidepod outer walls, dark front radiator intakes, and coke-bottle rear taper into gearbox!
        add_quad(s_rbl, s_rtl, s_ftl, s_fbl, MAT_BODY, (-0.98, 0.15, 0))   # Left sidepod outer
        add_quad(s_rbr, s_fbr, s_ftr, s_rtr, MAT_BODY, ( 0.98, 0.15, 0))   # Right sidepod outer
        add_quad(s_fbl, s_ftl, n_tl, n_bl, MAT_DIFFUSER, (0, 0, 1))        # Left dark radiator mouth
        add_quad(n_br, n_tr, s_ftr, s_fbr, MAT_DIFFUSER, (0, 0, 1))        # Right dark radiator mouth

        # Narrow central rear gearbox/engine tail (z = -1390..-840) cleanly between fat rear slicks!
        g_bl = add_v(-420,  62, -1390); g_br = add_v( 420,  62, -1390)
        g_tl = add_v(-380, 325, -1360); g_tr = add_v( 380, 325, -1360)
        add_quad(g_bl, g_br, g_tr, g_tl, MAT_BODY_DARK, (0, 0, -1))        # Narrow rear tail fascia
        add_quad(g_bl, g_tl, s_rtl, s_rbl, MAT_BODY_DARK, (-0.92, 0.1, -0.35)) # Left coke-bottle taper
        add_quad(g_br, s_rbr, s_rtr, g_tr, MAT_BODY_DARK, ( 0.92, 0.1, -0.35)) # Right coke-bottle taper

        # Non-overlapping sidepod & rear engine top decks flanking central cockpit/airbox
        a_bl = add_v(-175, 330, -840); a_br = add_v( 175, 330, -840)
        a_fl = add_v(-215, 330,  220); a_fr = add_v( 215, 330,  220)
        add_quad(s_rtl, a_bl, a_fl, s_ftl, MAT_BODY, (0, 1, 0))            # Left sidepod top
        add_quad(a_br, s_rtr, s_ftr, a_fr, MAT_BODY, (0, 1, 0))            # Right sidepod top
        add_quad(g_tl, g_tr, s_rtr, s_rtl, MAT_BODY, (0, 1, 0))            # Rear tail top deck

        # --- 4. Open-Cockpit Dark Visor + Compact Sculpted F1 Airbox / Engine Spine ---
        ah_tl = add_v(-135, 555, -220); ah_tr = add_v( 135, 555, -220)
        ah_rl = add_v(-105, 455, -840); ah_rr = add_v( 105, 455, -840)
        ck_fl = add_v(-190, 415,  210); ck_fr = add_v( 190, 415,  210)

        add_quad(ah_rl, ah_rr, ah_tr, ah_tl, MAT_BODY, (0, 0.95, -0.25), bias=-220)    # Compact airbox top
        add_quad(a_bl, a_br, ah_rr, ah_rl, MAT_BODY_DARK, (0, 0.35, -0.94), bias=-220) # Airbox rear
        add_quad(a_bl, ah_rl, ah_tl, a_fl, MAT_BODY, (-0.95, 0.25, 0), bias=-220)      # Airbox left
        add_quad(a_br, a_fr, ah_tr, ah_rr, MAT_BODY, ( 0.95, 0.25, 0), bias=-220)      # Airbox right
        # Glossy dark cockpit halo / visor
        add_quad(ck_fl, ck_fr, ah_tr, ah_tl, MAT_CANOPY, (0, 0.65, 0.76), bias=-260)
        add_quad(a_fl, ah_tl, ck_fl, n_tl, MAT_CANOPY, (-0.85, 0.4, 0.3), bias=-260)
        add_quad(a_fr, n_tr, ck_fr, ah_tr, MAT_CANOPY, ( 0.85, 0.4, 0.3), bias=-260)

        # --- 5. Low Carbon F1 Rear Diffuser, Twin Rear Brake LEDs & Exhausts ---
        dl0 = add_v(-400,  55, -1412); dr0 = add_v( 400,  55, -1412)
        dr1 = add_v( 375, 190, -1404); dl1 = add_v(-375, 190, -1404)
        add_quad(dl0, dr0, dr1, dl1, MAT_DIFFUSER, (0, 0, -1), bias=-1100)

        tl_l0 = add_v(-350, 225, -1425); tl_l1 = add_v(-115, 225, -1425)
        tl_l2 = add_v(-110, 295, -1415); tl_l3 = add_v(-340, 295, -1415)
        add_quad(tl_l0, tl_l1, tl_l2, tl_l3, MAT_TAILLIGHT, (0, 0, -1), bias=-1250)
        tl_r0 = add_v( 115, 225, -1425); tl_r1 = add_v( 350, 225, -1425)
        tl_r2 = add_v( 340, 295, -1415); tl_r3 = add_v( 110, 295, -1415)
        add_quad(tl_r0, tl_r1, tl_r2, tl_r3, MAT_TAILLIGHT, (0, 0, -1), bias=-1250)

        ex_l0 = add_v(-240, 92, -1432); ex_l1 = add_v(-125, 92, -1432)
        ex_l2 = add_v(-125, 155, -1426); ex_l3 = add_v(-240, 155, -1426)
        add_quad(ex_l0, ex_l1, ex_l2, ex_l3, MAT_EXHAUST, (0, 0, -1), bias=-1300)
        ex_r0 = add_v( 125, 92, -1432); ex_r1 = add_v( 240, 92, -1432)
        ex_r2 = add_v( 240, 155, -1426); ex_r3 = add_v( 125, 155, -1426)
        add_quad(ex_r0, ex_r1, ex_r2, ex_r3, MAT_EXHAUST, (0, 0, -1), bias=-1300)

        # --- 6. High-Set F1 Rear Wing + Closed Front/Underside + Solid Deck-Mounted Pylons ---
        wing_w, wing_h, wing_z = 740, 585, -1290
        wl0 = add_v(-wing_w, wing_h,      wing_z - 95); wr0 = add_v( wing_w, wing_h,      wing_z - 95)
        wr1 = add_v( wing_w, wing_h - 18, wing_z + 135); wl1 = add_v(-wing_w, wing_h - 18, wing_z + 135)
        wl_b = add_v(-wing_w, wing_h - 52, wing_z - 102); wr_b = add_v( wing_w, wing_h - 52, wing_z - 102)
        wl_fb = add_v(-wing_w, wing_h - 52, wing_z + 135); wr_fb = add_v( wing_w, wing_h - 52, wing_z + 135)
        add_quad(wl0, wr0, wr1, wl1, MAT_WING, (0, 0.98, -0.18), bias=-700)       # Top airfoil
        add_quad(wl_b, wr_b, wr0, wl0, MAT_WING, (0, 0, -1), bias=-700)           # Rear flap face
        add_quad(wl_fb, wl1, wr1, wr_fb, MAT_WING, (0, 0.15, 1.0), bias=-700)     # Front leading edge (visible front-3/4!)
        add_quad(wl_b, wl_fb, wr_fb, wr_b, MAT_BODY_DARK, (0, -1, 0), bias=-660)  # Closed underside

        for sgn in (-1, 1):
            ex = sgn * (wing_w + 10)
            ep0 = add_v(ex, wing_h - 125, wing_z - 115)
            ep1 = add_v(ex, wing_h + 18,  wing_z - 100)
            ep2 = add_v(ex, wing_h + 6,   wing_z + 150)
            ep3 = add_v(ex, wing_h - 105, wing_z + 135)
            add_quad(ep0, ep1, ep2, ep3, MAT_WING, (sgn, 0, 0), bias=-720)
            add_quad(ep0, ep3, ep2, ep1, MAT_BODY_DARK, (-sgn, 0, 0), bias=-680)

        # Sturdy F1 swan-neck pylons planted firmly ON the rear gearbox deck (z=-1345..-1170 -> y=wing_h-10!)
        for sx in (-190, 190):
            st_b0 = add_v(sx - 34, 315, wing_z - 55); st_b1 = add_v(sx + 34, 315, wing_z - 55)
            st_t1 = add_v(sx + 30, wing_h - 10, wing_z - 65); st_t0 = add_v(sx - 30, wing_h - 10, wing_z - 65)
            st_f0 = add_v(sx - 28, 315, wing_z + 120); st_f1 = add_v(sx + 28, 315, wing_z + 120)
            st_ft0 = add_v(sx - 24, wing_h - 10, wing_z + 110); st_ft1 = add_v(sx + 24, wing_h - 10, wing_z + 110)
            add_quad(st_b0, st_b1, st_t1, st_t0, MAT_BODY_DARK, (0, 0, -1), bias=-120)
            add_quad(st_f0, st_ft0, st_ft1, st_f1, MAT_BODY_DARK, (0, 0, 1), bias=-120)
            add_quad(st_b0, st_t0, st_ft0, st_f0, MAT_BODY_DARK, (-1, 0, 0), bias=-120)
            add_quad(st_b1, st_f1, st_ft1, st_t1, MAT_BODY_DARK, ( 1, 0, 0), bias=-120)

        # --- 7. Dark Carbon Front & Rear Suspension Wishbone Arms! ---
        for sgn in (-1, 1):
            w_in0 = add_v(sgn * 165, 165,  880); w_in1 = add_v(sgn * 165, 165, 1080)
            w_ou0 = add_v(sgn * 665, 165,  900); w_ou1 = add_v(sgn * 665, 165, 1060)
            add_quad(w_in0, w_ou0, w_ou1, w_in1, MAT_DIFFUSER, (0, 1, 0))
            r_in0 = add_v(sgn * 380, 175, -1220); r_in1 = add_v(sgn * 380, 175, -1000)
            r_ou0 = add_v(sgn * 700, 175, -1200); r_ou1 = add_v(sgn * 700, 175, -1020)
            add_quad(r_in0, r_ou0, r_ou1, r_in1, MAT_DIFFUSER, (0, 1, 0))

        # --- 8. True Exposed Open-Wheel F1 Slick Tires (BIG visible gaps to nose & sidepods!) ---
        add_wheel(-1060, -695, 0, 355, -1420, -860, True,  open_top=True)
        add_wheel(  695, 1060, 0, 355, -1420, -860, False, open_top=True)
        add_wheel(-1015, -665, 0, 320,   760, 1270, True,  open_top=True)
        add_wheel(  665, 1015, 0, 320,   760, 1270, False, open_top=True)

        assert len(verts) <= 224, f"Too many verts for f1: {len(verts)}"
        assert len(tris) <= 224, f"Too many tris for f1: {len(tris)}"
        return verts, tris

    # =========================================================================
    # STYLES 'gtr', 'kitsune', 'rival': WATERTIGHT LOW-SLUNG SUPERCAR HULL!
    # =========================================================================
    if style == 'gtr':
        w_rear, w_mid, w_front = 980, 920, 810
        h_belt_r, h_belt_f = 505, 345
        h_roof, w_roof_r, w_roof_f = 795, 480, 430
        wing_h, wing_w, wing_z = 645, 810, -1380
    elif style == 'kitsune':
        w_rear, w_mid, w_front = 1010, 950, 840
        h_belt_r, h_belt_f = 515, 355
        h_roof, w_roof_r, w_roof_f = 785, 510, 460
        wing_h, wing_w, wing_z = 635, 835, -1390
    else:  # rival coupe
        w_rear, w_mid, w_front = 940, 880, 780
        h_belt_r, h_belt_f = 490, 340
        h_roof, w_roof_r, w_roof_f = 770, 465, 420
        wing_h, wing_w, wing_z = 630, 770, -1360

    # --- 1. Low-Slung Solid Main Chassis Hull (y_bot=60 -> ZERO gap / ZERO palm show-through!) ---
    y_bot = 60
    rlb = add_v(-w_rear, y_bot, -1450)
    rrb = add_v( w_rear, y_bot, -1450)
    rlt = add_v(-w_rear * 0.94, h_belt_r, -1390)
    rrt = add_v( w_rear * 0.94, h_belt_r, -1390)

    mlb = add_v(-w_mid, 60, 420)
    mrb = add_v( w_mid, 60, 420)
    mlt = add_v(-w_mid * 0.92, h_belt_r - 45, 460)
    mrt = add_v( w_mid * 0.92, h_belt_r - 45, 460)

    flb = add_v(-w_front, 65, 1480)
    frb = add_v( w_front, 65, 1480)
    flt = add_v(-w_front * 0.86, h_belt_f, 1410)
    frt = add_v( w_front * 0.86, h_belt_f, 1410)

    # Rear fascia (solid low-slung painted bumper all the way down to y=60!)
    add_quad(rlb, rrb, rrt, rlt, MAT_BODY_DARK, (0, 0, -1))

    # Rear lower carbon diffuser inset (cleanly between rear tires, strong negative bias -> zero diagonal chop!)
    dl0 = add_v(-590,  55, -1482)
    dr0 = add_v( 590,  55, -1482)
    dr1 = add_v( 555, 225, -1474)
    dl1 = add_v(-555, 225, -1474)
    add_quad(dl0, dr0, dr1, dl1, MAT_DIFFUSER, (0, 0, -1), bias=-1100)

    # Blazing Twin LED Taillight Pods directly inset on clean painted rear fascia!
    tl_l0 = add_v(-845, 325, -1500)
    tl_l1 = add_v(-325, 325, -1500)
    tl_l2 = add_v(-310, 418, -1486)
    tl_l3 = add_v(-830, 418, -1486)
    add_quad(tl_l0, tl_l1, tl_l2, tl_l3, MAT_TAILLIGHT, (0, 0, -1), bias=-1250)

    tl_r0 = add_v( 325, 325, -1500)
    tl_r1 = add_v( 845, 325, -1500)
    tl_r2 = add_v( 830, 418, -1486)
    tl_r3 = add_v( 310, 418, -1486)
    add_quad(tl_r0, tl_r1, tl_r2, tl_r3, MAT_TAILLIGHT, (0, 0, -1), bias=-1250)

    # Twin glowing exhaust tips inside diffuser
    ex_l0 = add_v(-400,  95, -1512)
    ex_l1 = add_v(-235,  95, -1512)
    ex_l2 = add_v(-235, 175, -1506)
    ex_l3 = add_v(-400, 175, -1506)
    add_quad(ex_l0, ex_l1, ex_l2, ex_l3, MAT_EXHAUST, (0, 0, -1), bias=-1320)

    ex_r0 = add_v( 235,  95, -1512)
    ex_r1 = add_v( 400,  95, -1512)
    ex_r2 = add_v( 400, 175, -1506)
    ex_r3 = add_v( 235, 175, -1506)
    add_quad(ex_r0, ex_r1, ex_r2, ex_r3, MAT_EXHAUST, (0, 0, -1), bias=-1320)

    # Left & Right sculpted side body panels
    add_quad(rlb, rlt, mlt, mlb, MAT_BODY, (-0.98, 0.18, 0))
    add_quad(mlb, mlt, flt, flb, MAT_BODY, (-0.98, 0.18, 0))
    add_quad(rrb, mrb, mrt, rrt, MAT_BODY, ( 0.98, 0.18, 0))
    add_quad(mrb, frb, frt, mrt, MAT_BODY, ( 0.98, 0.18, 0))

    # Front nose, dark air intake grille & glowing xenon headlights
    add_quad(flb, flt, frt, frb, MAT_BODY_DARK, (0, 0, 1))
    if style != 'rival':
        fg0 = add_v(-w_front * 0.62,  85, 1506)
        fg1 = add_v( w_front * 0.62,  85, 1506)
        fg2 = add_v( w_front * 0.56, 200, 1494)
        fg3 = add_v(-w_front * 0.56, 200, 1494)
        add_quad(fg0, fg3, fg2, fg1, MAT_DIFFUSER, (0, 0, 1), bias=-1100)
        hl0 = add_v(-w_front * 0.84, 215, 1498)
        hl1 = add_v(-w_front * 0.40, 215, 1498)
        hl2 = add_v(-w_front * 0.38, 290, 1478)
        hl3 = add_v(-w_front * 0.80, 290, 1478)
        add_quad(hl0, hl3, hl2, hl1, MAT_HEADLIGHT, (0, 0, 1), bias=-1250)
        hr0 = add_v( w_front * 0.40, 215, 1498)
        hr1 = add_v( w_front * 0.84, 215, 1498)
        hr2 = add_v( w_front * 0.80, 290, 1478)
        hr3 = add_v( w_front * 0.38, 290, 1478)
        add_quad(hr0, hr3, hr2, hr1, MAT_HEADLIGHT, (0, 0, 1), bias=-1250)

    # --- 2. Non-Overlapping Exterior Top Deck + Sleek Cockpit Canopy Greenhouse! ---
    # Canopy base vertices sit cleanly ON the beltline; ZERO hull triangles pass underneath!
    c_rl = add_v(-w_roof_r, h_roof, -520)
    c_rr = add_v( w_roof_r, h_roof, -520)
    c_fl = add_v(-w_roof_f, h_roof - 25, 210)
    c_fr = add_v( w_roof_f, h_roof - 25, 210)

    b_rl = add_v(-w_rear * 0.66, h_belt_r - 2, -1080)
    b_rr = add_v( w_rear * 0.66, h_belt_r - 2, -1080)
    b_fl = add_v(-w_mid * 0.72, h_belt_r - 45, 490)
    b_fr = add_v( w_mid * 0.72, h_belt_r - 45, 490)

    # Exterior deck strictly surrounding canopy (ZERO overlap -> ZERO diagonal interleaving!)
    add_quad(rlt, rrt, b_rr, b_rl, MAT_BODY, (0, 1.0, 0))         # Rear engine deck behind glass
    add_quad(rlt, b_rl, b_fl, mlt, MAT_BODY, (0, 1.0, 0))         # Left rear/mid shoulder
    add_quad(rrt, mrt, b_fr, b_rr, MAT_BODY, (0, 1.0, 0))         # Right rear/mid shoulder
    add_quad(mlt, b_fl, b_fr, mrt, MAT_BODY, (0, 0.98, 0.2))      # Cowl transition strip
    add_quad(flt, mlt, mrt, frt, MAT_BODY, (0, 0.96, 0.28))       # Sloped front hood

    # Crisp center racing stripe on hood
    sh0 = add_v(-140, h_belt_f + 14, 1360)
    sh1 = add_v( 140, h_belt_f + 14, 1360)
    sh2 = add_v( 160, h_belt_r - 36, 510)
    sh3 = add_v(-160, h_belt_r - 36, 510)
    add_quad(sh0, sh3, sh2, sh1, MAT_STRIPE, (0, 0.98, 0.2), bias=-550)

    # Painted roof panel + racing stripe on roof
    add_quad(c_rl, c_rr, c_fr, c_fl, MAT_BODY, (0, 1, 0), bias=-220)
    if style != 'rival':
        sr0 = add_v(-125, h_roof + 10, -500)
        sr1 = add_v( 125, h_roof + 10, -500)
        sr2 = add_v( 125, h_roof - 12, 190)
        sr3 = add_v(-125, h_roof - 12, 190)
        add_quad(sr0, sr1, sr2, sr3, MAT_STRIPE, (0, 1, 0), bias=-550)

    # Glossy dark rear fastback glass, front windshield & side windows
    add_quad(b_rl, b_rr, c_rr, c_rl, MAT_CANOPY, (0, 0.55, -0.84), bias=-220)
    add_quad(c_fl, c_fr, b_fr, b_fl, MAT_CANOPY, (0, 0.55, 0.84), bias=-220)
    add_quad(b_rl, c_rl, c_fl, b_fl, MAT_CANOPY, (-0.86, 0.45, 0), bias=-220)
    add_quad(b_rr, b_fr, c_fr, c_rr, MAT_CANOPY, (0.86, 0.45, 0), bias=-220)

    # --- 3. Properly Proportioned 3D GT Rear Wing (clean bias=-720 over bias=0 struts!) ---
    wl0 = add_v(-wing_w, wing_h, wing_z - 95)
    wr0 = add_v( wing_w, wing_h, wing_z - 95)
    wr1 = add_v( wing_w, wing_h - 18, wing_z + 150)
    wl1 = add_v(-wing_w, wing_h - 18, wing_z + 150)
    add_quad(wl0, wr0, wr1, wl1, MAT_WING, (0, 0.98, -0.18), bias=-720)

    wl_b = add_v(-wing_w, wing_h - 40, wing_z - 106)
    wr_b = add_v( wing_w, wing_h - 40, wing_z - 106)
    wl_f = add_v(-wing_w, wing_h - 48, wing_z + 150)
    wr_f = add_v( wing_w, wing_h - 48, wing_z + 150)
    add_quad(wl_b, wr_b, wr0, wl0, MAT_WING, (0, 0, -1), bias=-720)
    add_quad(wl_f, wl1, wr1, wr_f, MAT_WING, (0, 0.1, 1.0), bias=-720)

    # Sculpted Vertical Wing Endplates (left & right!)
    if style != 'rival':
        for sgn in (-1, 1):
            ex = sgn * (wing_w + 10)
            ep0 = add_v(ex, wing_h - 72, wing_z - 120)
            ep1 = add_v(ex, wing_h + 24, wing_z - 105)
            ep2 = add_v(ex, wing_h + 10, wing_z + 165)
            ep3 = add_v(ex, wing_h - 56, wing_z + 145)
            add_quad(ep0, ep1, ep2, ep3, MAT_WING, (sgn, 0, 0), bias=-740)
            add_quad(ep0, ep3, ep2, ep1, MAT_BODY_DARK, (-sgn, 0, 0), bias=-680)

    # Twin 3D carbon struts (bias=0 so struts NEVER draw over the wing blade!)
    for sx in (-380, 380):
        st_b0 = add_v(sx - 42, h_belt_r - 12, wing_z - 55)
        st_b1 = add_v(sx + 42, h_belt_r - 12, wing_z - 55)
        st_t1 = add_v(sx + 36, wing_h - 22,   wing_z - 75)
        st_t0 = add_v(sx - 36, wing_h - 22,   wing_z - 75)
        add_quad(st_b0, st_b1, st_t1, st_t0, MAT_DIFFUSER, (0, 0, -1), bias=0)
        if style != 'rival':
            st_f0 = add_v(sx, h_belt_r - 12, wing_z + 110)
            st_ft = add_v(sx, wing_h - 22,   wing_z + 90)
            add_quad(st_b0, st_t0, st_ft, st_f0, MAT_DIFFUSER, (-1, 0, 0), bias=0)
            add_quad(st_b1, st_f0, st_ft, st_t1, MAT_DIFFUSER, ( 1, 0, 0), bias=0)

    # --- 4. Chunky Chamfered 3D Supercar Tires with Hexagonal Silver Alloy Rims ---
    if style != 'rival':
        add_wheel(-w_rear - 46, -w_rear + 295, 0, 315, -1410, -830, True)
        add_wheel( w_rear - 295,  w_rear + 46, 0, 315, -1410, -830, False)
        add_wheel(-w_front - 35, -w_front + 240, 0, 290, 580, 1130, True)
        add_wheel( w_front - 240,  w_front + 35, 0, 290, 580, 1130, False)
    else:
        rlw0 = add_v(-w_rear - 45, 0, -1410)
        rlw1 = add_v(-w_rear + 300, 0, -1410)
        rlw2 = add_v(-w_rear + 300, 265, -1410)
        rlw3 = add_v(-w_rear - 45, 265, -1410)
        add_quad(rlw0, rlw1, rlw2, rlw3, MAT_WHEEL, (0, 0.25, -0.97))
        rrw0 = add_v(w_rear - 300, 0, -1410)
        rrw1 = add_v(w_rear + 45, 0, -1410)
        rrw2 = add_v(w_rear + 45, 265, -1410)
        rrw3 = add_v(w_rear - 300, 265, -1410)
        add_quad(rrw0, rrw1, rrw2, rrw3, MAT_WHEEL, (0, 0.25, -0.97))

    assert len(verts) <= 224, f"Too many verts for {style}: {len(verts)}"
    assert len(tris) <= 224, f"Too many tris for {style}: {len(tris)}"
    return verts, tris

# ---------------------------------------------------------------------------
# 3. Procedural Shaded Roadside Sprites (8-bit indexed, 0 = transparent)
# ---------------------------------------------------------------------------

def make_sprites():
    sprites = []  # list of (name, w, h, bytes)

    def blank(w, h):
        return np.zeros((h, w), dtype=np.uint8)

    def put_px(img, x, y, c):
        h, w = img.shape
        ix, iy = int(x), int(y)
        if 0 <= ix < w and 0 <= iy < h:
            img[iy, ix] = c

    def fill_disc(img, cx, cy, r, c):
        h, w = img.shape
        for y in range(max(0, int(cy - r - 1)), min(h, int(cy + r + 2))):
            for x in range(max(0, int(cx - r - 1)), min(w, int(cx + r + 2))):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    img[y, x] = c

    def fill_rect(img, x0, y0, x1, y1, c):
        h, w = img.shape
        x0, x1 = max(0, int(x0)), min(w, int(x1))
        y0, y1 = max(0, int(y0)), min(h, int(y1))
        if x1 > x0 and y1 > y0:
            img[y0:y1, x0:x1] = c

    # --- 0 & 1: PALM TREE (Right-leaning & Left-leaning) ---
    for flip in (False, True):
        img = blank(40, 56)
        # Curved trunk (ramp 13: 208..223)
        for y in range(18, 56):
            t = (y - 18) / 38.0
            cx = 22.0 - 6.0 * math.sin(t * math.pi * 0.7) + (t - 0.5) * 4.0
            rad = 2.0 + t * 2.2
            ring = 2 if (y % 4 == 0) else 0
            for dx in range(-5, 6):
                if abs(dx) <= rad:
                    shade = 212 + int(max(0, min(9, (dx + rad) / (2 * rad) * 8))) - ring
                    put_px(img, cx + dx, y, shade)
        # Crown coconuts
        fill_disc(img, 20, 19, 2.5, 210)
        fill_disc(img, 23, 20, 2.5, 212)
        # Lush arching fronds (ramp 10: 160..175)
        frond_angles = [-2.6, -2.0, -1.35, -0.7, -0.15, 0.35, 0.9]
        for ang in frond_angles:
            length = 17.0
            for s in range(1, 20):
                u = s / 19.0
                fx = 21.0 + math.cos(ang) * length * u
                fy = 17.0 + math.sin(ang) * length * 0.65 * u + u * u * 9.5
                thick = max(1, int((1.0 - u * 0.75) * 3.5))
                col = 164 + int((1.0 - u * 0.4) * 9)
                for dy in range(0, thick):
                    put_px(img, fx, fy + dy, col - (dy > 1) * 2)
                    put_px(img, fx + 1, fy + dy, col - 1)
        if flip:
            img = np.fliplr(img)
        sprites.append(('PALM_R' if not flip else 'PALM_L', 40, 56, img))

    # --- 2: SNOWY ALPINE PINE ---
    img = blank(36, 56)
    fill_rect(img, 15, 44, 21, 56, 212)
    fill_rect(img, 18, 44, 21, 56, 215)
    for tier in range(4):
        y_top = 4 + tier * 10
        y_bot = y_top + 16
        half_w = 5 + tier * 4
        for y in range(y_top, min(48, y_bot)):
            u = (y - y_top) / 16.0
            hw = max(1, int(u * half_w))
            for dx in range(-hw, hw + 1):
                c = 162 + int((dx + hw) / max(1, 2 * hw) * 8)
                # Snow cap on top edges!
                if u < 0.35 or (u > 0.80 and abs(dx) > hw - 3):
                    c = 186 + (dx > 0) * 3
                put_px(img, 18 + dx, y, c)
    sprites.append(('PINE', 36, 56, img))

    # --- 3: RED ROCK CANYON SPIRE ---
    img = blank(40, 56)
    for y in range(4, 56):
        u = (y - 4) / 52.0
        hw = int(6 + u * 12 + math.sin(y * 0.35) * 2.2)
        strata = 2 if ((y // 5) % 2 == 0) else 0
        for dx in range(-hw, hw + 1):
            lit = (dx + hw) / max(1, 2 * hw)
            c = 146 + int(lit * 10) - strata
            put_px(img, 20 + dx, y, max(145, min(158, c)))
    sprites.append(('CANYON_SPIRE', 40, 56, img))

    # --- 4: NEON CYBER PYLON ---
    img = blank(24, 56)
    fill_rect(img, 6, 4, 18, 56, 20)
    fill_rect(img, 8, 4, 16, 56, 23)
    # Glowing cyan vertical neon tube + magenta accents
    fill_rect(img, 10, 6, 14, 52, 60)
    fill_rect(img, 11, 6, 13, 52, 63)
    for y in (8, 20, 32, 44):
        fill_rect(img, 4, y, 20, y + 3, 91)
        fill_rect(img, 6, y + 1, 18, y + 2, 95)
    fill_rect(img, 3, 52, 21, 56, 26)
    sprites.append(('NEON_PYLON', 24, 56, img))

    # --- 5, 6, 7: ARCADE ROADSIDE BILLBOARDS ---
    bb_specs = [
        ('BILLBOARD_0', 38, 61, 140),  # Dioptase Emerald + Cyan + Gold
        ('BILLBOARD_1', 88, 62, 142),  # Neon Magenta + Cyan + Yellow
        ('BILLBOARD_2', 102, 138, 15), # Racing Crimson + Gold + White
    ]
    for name, bg_c, border_c, stripe_c in bb_specs:
        img = blank(48, 40)
        # Twin steel legs
        fill_rect(img, 8, 26, 12, 40, 24)
        fill_rect(img, 36, 26, 40, 40, 24)
        fill_rect(img, 9, 26, 11, 40, 29)
        fill_rect(img, 37, 26, 39, 40, 29)
        # Board frame
        fill_rect(img, 2, 2, 46, 27, 20)
        fill_rect(img, 3, 3, 45, 26, border_c)
        fill_rect(img, 5, 5, 43, 24, bg_c)
        # Diagonal racing chevron graphics inside billboard
        for y in range(6, 23):
            for x in range(6, 42):
                v = (x + y) % 14
                if v < 3:
                    img[y, x] = stripe_c
                elif v == 3:
                    img[y, x] = 15
        # Bold center emblem band
        fill_rect(img, 7, 11, 41, 18, 18)
        for x in range(10, 38, 4):
            fill_rect(img, x, 13, x + 3, 16, 15)
        sprites.append((name, 48, 40, img))

    # --- 8: HIGHWAY STREETLAMP ---
    img = blank(24, 56)
    fill_rect(img, 4, 6, 7, 56, 24)
    fill_rect(img, 5, 6, 6, 56, 29)
    fill_rect(img, 4, 4, 19, 7, 26)
    # Warm glowing lamp + soft halo
    fill_disc(img, 17, 9, 5.0, 134)
    fill_disc(img, 17, 8, 3.0, 141)
    fill_rect(img, 14, 6, 20, 9, 15)
    sprites.append(('STREETLAMP', 24, 56, img))

    # --- 9: COASTAL LIGHTHOUSE ---
    img = blank(32, 60)
    for y in range(14, 60):
        u = (y - 14) / 46.0
        hw = int(5 + u * 6)
        stripe = ((y - 14) // 9) % 2
        for dx in range(-hw, hw + 1):
            lit = (dx + hw) / max(1, 2 * hw)
            base = 100 if stripe == 0 else 8
            c = base + int(lit * 7)
            put_px(img, 16 + dx, y, c)
    # Lantern gallery & blazing beacon
    fill_rect(img, 9, 12, 23, 15, 22)
    fill_rect(img, 11, 6, 21, 12, 142)
    fill_rect(img, 13, 7, 19, 11, 15)
    # Conical red roof
    for y in range(1, 7):
        hw = y
        fill_rect(img, 16 - hw, y, 16 + hw + 1, y + 1, 104)
    sprites.append(('LIGHTHOUSE', 32, 60, img))

    # --- 10 & 11: HAIRPIN CHEVRON WARNING SIGNS (<<< and >>>) ---
    for d_idx, name in enumerate(('CHEVRON_L', 'CHEVRON_R')):
        img = blank(28, 32)
        fill_rect(img, 12, 20, 16, 32, 24)
        fill_rect(img, 2, 2, 26, 22, 18)
        fill_rect(img, 3, 3, 25, 21, 139)  # High-vis solar gold
        # Bold dark chevrons pointing left or right
        for cy in range(5, 19):
            dist = abs(cy - 12)
            for cx_base in (10, 18):
                x = cx_base + (dist if d_idx == 0 else -dist)
                fill_rect(img, x - 2, cy, x + 2, cy + 1, 17)
        sprites.append((name, 28, 32, img))

    # --- 12: BOULDER / MAGMA CRAG ---
    img = blank(36, 26)
    fill_disc(img, 18, 17, 13.0, 211)
    fill_disc(img, 14, 14, 9.0, 214)
    fill_disc(img, 23, 15, 8.0, 210)
    fill_disc(img, 13, 11, 4.0, 218)
    sprites.append(('BOULDER', 36, 26, img))

    # --- 13: SPECTATOR GRANDSTAND ---
    img = blank(56, 36)
    fill_rect(img, 2, 10, 54, 36, 21)
    # Canopy roof
    fill_rect(img, 0, 2, 56, 8, 105)
    fill_rect(img, 0, 7, 56, 10, 15)
    # Pillars
    for px in (4, 27, 50):
        fill_rect(img, px, 8, px + 3, 36, 28)
    # Colorful cheering crowd rows
    crowd_cols = [106, 60, 140, 42, 92, 15, 122]
    for row_i, y in enumerate(range(13, 33, 5)):
        fill_rect(img, 4, y + 2, 52, y + 4, 25)
        for x in range(6, 50, 3):
            c = crowd_cols[(x * 7 + row_i * 13) % len(crowd_cols)]
            fill_rect(img, x, y, x + 2, y + 2, c)
    sprites.append(('GRANDSTAND', 56, 36, img))

    # --- 14: STARLIGHT EMERALD CRYSTAL PYLON ---
    img = blank(28, 56)
    for y in range(2, 56):
        if y < 18:
            hw = max(1, int((y - 2) * 0.55))
        elif y < 44:
            hw = 9 - int(abs(y - 30) * 0.15)
        else:
            hw = max(2, int((56 - y) * 0.65))
        for dx in range(-hw, hw + 1):
            c = 38 + int((dx + hw) / max(1, 2 * hw) * 9)
            if abs(dx) <= 1 and y > 8 and y < 48:
                c = 47  # Bright crystalline core
            put_px(img, 14 + dx, y, c)
    sprites.append(('STAR_PYLON', 28, 56, img))

    # --- 15: COASTAL PALM SHRUB / BUSH ---
    img = blank(32, 22)
    fill_disc(img, 16, 15, 10.0, 163)
    fill_disc(img, 10, 14, 7.0, 166)
    fill_disc(img, 22, 14, 7.0, 165)
    fill_disc(img, 16, 10, 7.0, 170)
    fill_disc(img, 13, 8, 3.5, 173)
    sprites.append(('BUSH', 32, 22, img))

    return sprites

# ---------------------------------------------------------------------------
# 4. Crisp 8x8 Arcade Tile Font + HUD Tiles (256 tiles x 64 u16 pixels)
# ---------------------------------------------------------------------------

FONT_5X7 = {
    ' ': [0,0,0,0,0,0,0],
    '!': [4,4,4,4,4,0,4],
    '"': [10,10,0,0,0,0,0],
    '#': [10,31,10,10,31,10,0],
    '$': [4,15,20,14,5,30,4],
    '%': [24,25,2,4,8,19,3],
    '&': [12,18,20,8,21,18,13],
    "'": [4,4,8,0,0,0,0],
    '(': [2,4,8,8,8,4,2],
    ')': [8,4,2,2,2,4,8],
    '*': [0,4,21,14,21,4,0],
    '+': [0,4,4,31,4,4,0],
    ',': [0,0,0,0,0,4,8],
    '-': [0,0,0,31,0,0,0],
    '.': [0,0,0,0,0,6,6],
    '/': [1,2,2,4,8,8,16],
    '0': [14,17,19,21,25,17,14],
    '1': [4,12,4,4,4,4,14],
    '2': [14,17,1,6,8,16,31],
    '3': [30,1,1,14,1,1,30],
    '4': [2,6,10,18,31,2,2],
    '5': [31,16,30,1,1,17,14],
    '6': [14,16,30,17,17,17,14],
    '7': [31,1,2,4,8,8,8],
    '8': [14,17,17,14,17,17,14],
    '9': [14,17,17,15,1,2,12],
    ':': [0,6,6,0,6,6,0],
    ';': [0,6,6,0,6,6,8],
    '<': [2,4,8,16,8,4,2],
    '=': [0,0,31,0,31,0,0],
    '>': [8,4,2,1,2,4,8],
    '?': [14,17,1,6,4,0,4],
    '@': [14,17,23,21,23,16,14],
    'A': [14,17,17,31,17,17,17],
    'B': [30,17,17,30,17,17,30],
    'C': [14,17,16,16,16,17,14],
    'D': [28,18,17,17,17,18,28],
    'E': [31,16,16,30,16,16,31],
    'F': [31,16,16,30,16,16,16],
    'G': [14,17,16,23,17,17,15],
    'H': [17,17,17,31,17,17,17],
    'I': [14,4,4,4,4,4,14],
    'J': [7,2,2,2,18,18,12],
    'K': [17,18,20,24,20,18,17],
    'L': [16,16,16,16,16,16,31],
    'M': [17,27,21,21,17,17,17],
    'N': [17,25,21,19,17,17,17],
    'O': [14,17,17,17,17,17,14],
    'P': [30,17,17,30,16,16,16],
    'Q': [14,17,17,17,21,18,13],
    'R': [30,17,17,30,20,18,17],
    'S': [15,16,16,14,1,1,30],
    'T': [31,4,4,4,4,4,4],
    'U': [17,17,17,17,17,17,14],
    'V': [17,17,17,17,17,10,4],
    'W': [17,17,17,21,21,27,17],
    'X': [17,17,10,4,10,17,17],
    'Y': [17,17,10,4,4,4,4],
    'Z': [31,1,2,4,8,16,31],
    '[': [14,8,8,8,8,8,14],
    '\\':[16,8,8,4,2,2,1],
    ']': [14,2,2,2,2,2,14],
    '^': [4,10,17,0,0,0,0],
    '_': [0,0,0,0,0,0,31],
    '`': [8,4,0,0,0,0,0],
    '{': [6,4,4,8,4,4,6],
    '|': [4,4,4,4,4,4,4],
    '}': [12,4,4,2,4,4,12],
    '~': [0,0,10,21,0,0,0],
}

def build_tile_set():
    """
    Build 256 8x8 tiles (16-bit pixels: 0xF000 transparent, 0xC000 tintable fg,
    or explicit 12-bit 0x0BGR).
    Tile mapping:
      0:        fully transparent
      1:        solid dark slate-navy panel background (0x0210)
      2:        solid carbon bottom bar (row 59 mask)
      3:        highlighted menu selection row backing (0x0421)
      4..11:    8-level opaque horizontal bar fill tiles (tintable fg on dark slot)
      12..19:   Crisp neon tech box borders with opaque dark interior
      20:       Checkered flag tile
      21:       Music note icon (opaque panel-backed)
      22:       Trophy icon (gold, opaque panel-backed)
      23:       Solid tintable block (0xC000)
      24:       Lightning bolt icon (opaque panel-backed)
      25:       Bold beveled arcade sunset-chrome logo block (with crisp black outline!)
      26..27:   Rearview mirror chrome bezel bars
      28:       Empty dark recessed gauge bar slot (opaque panel-backed)
      32..126:  Transparent-backed drop-shadowed ASCII font (for floating HUD labels)
      128..222: OPAQUE panel-backed drop-shadowed ASCII font (ch + 96) so text
                inside ANY panel NEVER punches transparent holes through the box!
    """
    T_TRANS  = 0xF000
    T_TINT   = 0xC000
    T_SHAD   = 0x0000
    PANEL_BG = 0x0210   # Rich deep midnight-slate navy (0x0BGR: R=0, G=1, B=2)
    SEL_BG   = 0x0421   # Highlighted menu row backing (deep royal blue-teal)
    SLOT_BG  = 0x0100   # Dark recessed bar gauge track

    tiles = [[T_TRANS] * 64 for _ in range(256)]

    # Tile 1: Solid dark HUD panel backing
    tiles[1] = [PANEL_BG] * 64
    # Tile 2: Carbon bar (row 59 bottom strip) with top highlight rail
    for y in range(8):
        c = 0x0642 if y == 0 else (0x0100 if (y & 1) else 0x0210)
        for x in range(8):
            tiles[2][y * 8 + x] = c
    # Tile 3: Highlighted menu selection backing
    tiles[3] = [SEL_BG] * 64

    # Tiles 4..11: Opaque 8-step horizontal gauge fill (1..8 pixels wide, rows 1..6)
    for step in range(8):
        t = [PANEL_BG] * 64
        for y in range(1, 7):
            for x in range(8):
                t[y * 8 + x] = T_TINT if x <= step else SLOT_BG
        tiles[4 + step] = t

    # Tiles 12..19: Crisp neon box borders with 1px inner dark bevel + opaque interior
    for y in range(8):
        for x in range(8):
            # 12: TL
            if x == 0 and y == 0:
                tiles[12][y * 8 + x] = T_TRANS
            elif (y == 0 and x >= 1) or (x == 0 and y >= 1):
                tiles[12][y * 8 + x] = T_TINT
            else:
                tiles[12][y * 8 + x] = PANEL_BG
            # 13: T
            tiles[13][y * 8 + x] = T_TINT if y == 0 else (0x0000 if y == 1 else PANEL_BG)
            # 14: TR
            if x == 7 and y == 0:
                tiles[14][y * 8 + x] = T_TRANS
            elif (y == 0 and x <= 6) or (x == 7 and y >= 1):
                tiles[14][y * 8 + x] = T_TINT
            else:
                tiles[14][y * 8 + x] = PANEL_BG
            # 15: L
            tiles[15][y * 8 + x] = T_TINT if x == 0 else (0x0000 if x == 1 else PANEL_BG)
            # 16: R
            tiles[16][y * 8 + x] = T_TINT if x == 7 else (0x0000 if x == 6 else PANEL_BG)
            # 17: BL
            if x == 0 and y == 7:
                tiles[17][y * 8 + x] = T_TRANS
            elif (y == 7 and x >= 1) or (x == 0 and y <= 6):
                tiles[17][y * 8 + x] = T_TINT
            else:
                tiles[17][y * 8 + x] = PANEL_BG
            # 18: B
            tiles[18][y * 8 + x] = T_TINT if y == 7 else (0x0000 if y == 6 else PANEL_BG)
            # 19: BR
            if x == 7 and y == 7:
                tiles[19][y * 8 + x] = T_TRANS
            elif (y == 7 and x <= 6) or (x == 7 and y <= 6):
                tiles[19][y * 8 + x] = T_TINT
            else:
                tiles[19][y * 8 + x] = PANEL_BG

    # Tile 20: Checkered racing flag
    for y in range(8):
        for x in range(8):
            tiles[20][y * 8 + x] = 0x0FFF if (((x >> 1) + (y >> 1)) & 1) == 0 else 0x0111
    # Tile 21: Music note icon (opaque panel-backed!)
    note_bmp = [0x0E, 0x0A, 0x08, 0x08, 0x18, 0x38, 0x38, 0x00]
    tiles[21] = [PANEL_BG] * 64
    for y in range(8):
        for x in range(8):
            if (note_bmp[y] >> (7 - x)) & 1:
                if x + 1 < 8 and y + 1 < 8:
                    tiles[21][(y + 1) * 8 + x + 1] = T_SHAD
                tiles[21][y * 8 + x] = T_TINT
    # Tile 22: Trophy icon (gold, opaque panel-backed!)
    tr_bmp = [0x7E, 0xFF, 0xBD, 0x7E, 0x3C, 0x18, 0x3C, 0x7E]
    tiles[22] = [PANEL_BG] * 64
    for y in range(8):
        for x in range(8):
            if (tr_bmp[y] >> (7 - x)) & 1:
                tiles[22][y * 8 + x] = 0x03EF if y < 4 else 0x019E
    # Tile 23: Solid tintable block
    tiles[23] = [T_TINT] * 64
    # Tile 24: Lightning / Boost bolt (opaque panel-backed!)
    bolt_bmp = [0x0C, 0x18, 0x30, 0x7E, 0x18, 0x30, 0x60, 0x00]
    tiles[24] = [PANEL_BG] * 64
    for y in range(8):
        for x in range(8):
            if (bolt_bmp[y] >> (7 - x)) & 1:
                tiles[24][y * 8 + x] = T_TINT
    # Tile 25: OutRun arcade chrome-to-sunset-gold beveled block with 1px dark outline
    chrome_cols = [0x0112, 0x0FFF, 0x09FF, 0x04EF, 0x02BF, 0x027F, 0x033D, 0x0000]
    for y in range(8):
        for x in range(8):
            if x == 0 or y == 0 or x == 7 or y == 7:
                tiles[25][y * 8 + x] = 0x0000
            else:
                tiles[25][y * 8 + x] = chrome_cols[y]
    # Tile 26..27: Mirror bezel bars
    for y in range(8):
        for x in range(8):
            tiles[26][y * 8 + x] = 0x0DDD if y in (2, 3) else (0x0445 if y in (1, 4) else T_TRANS)
    for y in range(8):
        for x in range(8):
            tiles[27][y * 8 + x] = 0x0DDD if x in (3, 4) else (0x0445 if x in (2, 5) else T_TRANS)
    # Tile 28: Empty dark recessed gauge bar slot (crisp dark outline)
    tiles[28] = [PANEL_BG] * 64
    for y in range(1, 7):
        for x in range(8):
            tiles[28][y * 8 + x] = SLOT_BG
    # Tile 29: Transparent-backed outlined Music Note icon (floating race HUD!)
    tiles[29] = [T_TRANS] * 64
    for y in range(8):
        for x in range(8):
            if (note_bmp[y] >> (7 - x)) & 1:
                for oy in (-1, 0, 1):
                    for ox in (-1, 0, 1):
                        nx, ny = x + ox, y + oy
                        if 0 <= nx < 8 and 0 <= ny < 8:
                            tiles[29][ny * 8 + nx] = T_SHAD
    for y in range(8):
        for x in range(8):
            if (note_bmp[y] >> (7 - x)) & 1:
                tiles[29][y * 8 + x] = T_TINT
    # Tile 30: Transparent-backed outlined Lightning Bolt icon (floating nitro badge!)
    tiles[30] = [T_TRANS] * 64
    for y in range(8):
        for x in range(8):
            if (bolt_bmp[y] >> (7 - x)) & 1:
                for oy in (-1, 0, 1):
                    for ox in (-1, 0, 1):
                        nx, ny = x + ox, y + oy
                        if 0 <= nx < 8 and 0 <= ny < 8:
                            tiles[30][ny * 8 + nx] = T_SHAD
    for y in range(8):
        for x in range(8):
            if (bolt_bmp[y] >> (7 - x)) & 1:
                tiles[30][y * 8 + x] = T_TINT

    # ASCII 32..126:
    #   tiles[code]      = transparent-backed FULL 1px dark-outlined 5x7 font (razor-sharp floating HUD!)
    #   tiles[code + 96] = OPAQUE PANEL_BG-backed drop-shadowed 5x7 font (crisp inside menu boxes!)
    for code in range(32, 127):
        ch = chr(code)
        key = ch.upper() if ch.upper() in FONT_5X7 else ' '
        rows = FONT_5X7[key]
        t_tr = [T_TRANS] * 64
        t_bg = [PANEL_BG] * 64
        # Full 8-neighbor 1px dark outline on transparent font for maximum arcade contrast!
        for y in range(7):
            bits = rows[y]
            for x in range(5):
                if (bits >> (4 - x)) & 1:
                    gx, gy = x + 1, y
                    for oy in (-1, 0, 1):
                        for ox in (-1, 0, 1):
                            nx, ny = gx + ox, gy + oy
                            if 0 <= nx < 8 and 0 <= ny < 8:
                                t_tr[ny * 8 + nx] = T_SHAD
                    sx, sy = x + 2, y + 1
                    if sx < 8 and sy < 8:
                        t_bg[sy * 8 + sx] = T_SHAD
        for y in range(7):
            bits = rows[y]
            for x in range(5):
                if (bits >> (4 - x)) & 1:
                    t_tr[y * 8 + (x + 1)] = T_TINT
                    t_bg[y * 8 + (x + 1)] = T_TINT
        tiles[code] = t_tr
        tiles[code + 96] = t_bg

    return tiles

# ---------------------------------------------------------------------------
# 5. Hardware Sprites (8 x 32x32 12-bit 0x0BGR, 0xF000 = transparent)
# ---------------------------------------------------------------------------

def build_hw_sprites():
    T = 0xF000
    hw = [[T] * 1024 for _ in range(8)]

    def px(sp, x, y, c):
        if 0 <= x < 32 and 0 <= y < 32:
            hw[sp][y * 32 + x] = c

    # Sprite 0: Sleek cyan/white neon mouse cursor
    for y in range(18):
        w = y if y < 12 else max(0, 18 - y)
        for x in range(w + 1):
            c = 0x0111 if (x == 0 or x == w or y == 17) else (0x0FFF if x < 3 else 0x0FE2)
            px(0, x + 1, y + 1, c)

    # Sprite 1 & 2: Bold animated hairpin warning arrows (<<< and >>>)
    for sp, flip in ((1, False), (2, True)):
        for c_off in (4, 15):
            for y in range(6, 26):
                d = abs(y - 16)
                bx = c_off + d
                for k in range(6):
                    x = bx + k
                    if flip:
                        x = 31 - x
                    col = 0x0111 if (k == 0 or k == 5) else (0x03DF if y < 16 else 0x018F)
                    px(sp, x, y, col)

    # Sprites 3, 4, 5, 6: Giant glowing 3, 2, 1, GO! countdown emblems (scaled 4x5 from 5x7 font)
    glyphs = [
        (3, '3', 0x035F, 0x012C),  # Red-orange 3
        (4, '2', 0x02BF, 0x016C),  # Gold-amber 2
        (5, '1', 0x04FE, 0x029A),  # Bright yellow-cyan 1
        (6, 'G', 0x05F3, 0x02A1),  # Neon emerald GO! (draw 'G' + 'O')
    ]
    for sp, ch, c_top, c_bot in glyphs:
        if sp == 6:
            # Draw "GO" side by side at 2x3 scale!
            for idx, lch in enumerate(('G', 'O')):
                rows = FONT_5X7[lch]
                ox = 2 + idx * 14
                for ry in range(7):
                    for rx in range(5):
                        if (rows[ry] >> (4 - rx)) & 1:
                            for dy in range(3):
                                for dx in range(2):
                                    px(sp, ox + rx * 2 + dx + 2, 5 + ry * 3 + dy + 2, 0x0111)
                            for dy in range(3):
                                for dx in range(2):
                                    c = c_top if ry < 3 else c_bot
                                    px(sp, ox + rx * 2 + dx, 5 + ry * 3 + dy, c)
        else:
            rows = FONT_5X7[ch]
            for ry in range(7):
                for rx in range(5):
                    if (rows[ry] >> (4 - rx)) & 1:
                        for dy in range(4):
                            for dx in range(4):
                                px(sp, 6 + rx * 4 + dx + 2, 2 + ry * 4 + dy + 2, 0x0111)
                        for dy in range(4):
                            for dx in range(4):
                                c = 0x0FFF if (ry == 0 and dy < 2) else (c_top if ry < 4 else c_bot)
                                px(sp, 6 + rx * 4 + dx, 2 + ry * 4 + dy, c)

    # Sprite 7: Glowing OVERDRIVE lightning emblem
    bolt = FONT_5X7['!']
    for y in range(4, 28):
        cx = 16 + (4 if y < 16 else -4) - int((y % 12) * 0.6)
        w = 5 if y in range(13, 18) else 3
        for dx in range(-w, w + 1):
            px(7, cx + dx + 1, y + 1, 0x0111)
            px(7, cx + dx, y, 0x0F5F if y < 16 else 0x0FE4)

    return hw

# ---------------------------------------------------------------------------
# 6. Pre-Synthesized Instruments (mu-law 8-bit) + Music Compiler
# ---------------------------------------------------------------------------

def encode_mulaw(samples_f32):
    """Encode float [-1, 1] samples into 8-bit mu-law (mu=255)."""
    x = np.clip(samples_f32, -1.0, 1.0)
    mu = 255.0
    mag = np.log1p(mu * np.abs(x)) / np.log1p(mu)
    q = np.clip(np.round(mag * 127.0), 0, 127).astype(np.uint8)
    sign = (x < 0).astype(np.uint8) << 7
    return (sign | q).astype(np.uint8)

def decode_mulaw_table():
    """Return 256 signed floats in [-1, 1] matching encode_mulaw."""
    mu = 255.0
    out = np.zeros(256, dtype=np.float64)
    for i in range(256):
        sign = -1.0 if (i & 128) else 1.0
        mag = (i & 127) / 127.0
        out[i] = sign * ((1.0 + mu) ** mag - 1.0) / mu
    return out

def synth_instruments():
    """
    Synthesize 14 studio-grade arcade instruments at 25,000 Hz!
    Pitched instruments are synthesized at base MIDI note 60 (C4 = 261.6256 Hz)
    or note 48 (C3 = 130.8128 Hz) for basses, with clean zero-crossing loop points!
    Returns list of dicts: {name, data (uint8), loop_start, loop_end, base_note}
    """
    rng = np.random.default_rng(20261128)
    insts = []

    def make_pitched(name, base_note, dur_s, fn, loop_cycles=None):
        freq = 440.0 * (2.0 ** ((base_note - 69) / 12.0))
        period = SAMPLE_RATE / freq
        if loop_cycles is not None:
            # Make loop_end an exact integer number of cycles after loop_start
            n_attack = int(round(dur_s * SAMPLE_RATE))
            loop_len = int(round(loop_cycles * period))
            total = n_attack + loop_len
            t = np.arange(total) / SAMPLE_RATE
            sig = fn(t, freq)
            # Crossfade loop tail seamlessly into pre-loop region so le-1 meets ls-1!
            fade = min(64, loop_len // 8, n_attack)
            for k in range(fade):
                u = (k + 1) / (fade + 1)
                sig[n_attack + loop_len - fade + k] = (
                    sig[n_attack + loop_len - fade + k] * (1.0 - u) +
                    sig[n_attack - fade + k] * u
                )
            ls, le = n_attack, n_attack + loop_len
        else:
            total = int(round(dur_s * SAMPLE_RATE))
            t = np.arange(total) / SAMPLE_RATE
            sig = fn(t, freq)
            ls, le = 0, 0
        mx = np.max(np.abs(sig))
        if mx > 1e-6:
            sig = sig / mx * 0.92
        insts.append({
            'name': name, 'data': encode_mulaw(sig),
            'loop_start': ls, 'loop_end': le, 'base_note': base_note,
        })

    # 0: INST_BRASS - Bright Sega FM brass lead (warm punchy attack + resonant sustain)
    def fn_brass(t, f):
        env_mod = 1.6 + 2.8 * np.exp(-t * 14.0)
        mod = np.sin(2 * np.pi * f * t) + 0.35 * np.sin(4 * np.pi * f * t)
        car = np.sin(2 * np.pi * f * t + env_mod * mod)
        det = np.sin(2 * np.pi * f * 1.003 * t + 0.9 * np.sin(2 * np.pi * f * t))
        att = np.minimum(1.0, t / 0.014)
        return (0.68 * car + 0.32 * det) * att
    make_pitched('BRASS', 60, 0.22, fn_brass, loop_cycles=16)

    # 1: INST_SYNTH_LEAD - Punchy resonant saw/square lead
    def fn_lead(t, f):
        s = np.zeros_like(t)
        for h in range(1, 10):
            amp = (1.0 / h) * (0.65 + 0.55 * np.exp(-t * 8.0 * (h / 4.0)))
            s += amp * np.sin(2 * np.pi * f * h * t)
        s += 0.35 * np.sin(2 * np.pi * f * 2.004 * t)
        return s * np.minimum(1.0, t / 0.008)
    make_pitched('SYNTH_LEAD', 60, 0.20, fn_lead, loop_cycles=16)

    # 2: INST_GUITAR - Overdriven arcade rock guitar lead
    def fn_guitar(t, f):
        raw = (np.sin(2 * np.pi * f * t) + 0.7 * np.sin(4 * np.pi * f * t) +
               0.45 * np.sin(6 * np.pi * f * t) + 0.25 * np.sin(8 * np.pi * f * t))
        drive = 2.6 + 1.8 * np.exp(-t * 10.0)
        return np.tanh(raw * drive) * np.minimum(1.0, t / 0.006)
    make_pitched('GUITAR', 60, 0.24, fn_guitar, loop_cycles=16)

    # 3: INST_PLUCK - Crisp synthwave arpeggio pluck (one-shot fast decay)
    def fn_pluck(t, f):
        mod = 3.2 * np.exp(-t * 22.0) * np.sin(2 * np.pi * f * 2.0 * t)
        s = np.sin(2 * np.pi * f * t + mod) + 0.4 * np.sin(4 * np.pi * f * t) * np.exp(-t * 16.0)
        return s * np.exp(-t * 7.5) * np.minimum(1.0, t / 0.003)
    make_pitched('PLUCK', 60, 0.28, fn_pluck, loop_cycles=None)

    # 4: INST_PAD - Warm detuned supersaw pad
    def fn_pad(t, f):
        s = np.zeros_like(t)
        for det in (0.996, 1.0, 1.004):
            for h in range(1, 6):
                s += (1.0 / (h ** 1.15)) * np.sin(2 * np.pi * f * det * h * t)
        return s * np.minimum(1.0, t / 0.06)
    make_pitched('PAD', 60, 0.30, fn_pad, loop_cycles=24)

    # 5: INST_SLAP_BASS - Funky OutRun FM slap bass (at C3)
    def fn_slap(t, f):
        pop = 4.2 * np.exp(-t * 26.0) * np.sin(2 * np.pi * f * 3.0 * t)
        s = np.sin(2 * np.pi * f * t + pop) + 0.45 * np.sin(4 * np.pi * f * t) * np.exp(-t * 10.0)
        return s * np.exp(-t * 5.2) * np.minimum(1.0, t / 0.002)
    make_pitched('SLAP_BASS', 48, 0.34, fn_slap, loop_cycles=None)

    # 6: INST_SYNTH_BASS - Driving Moog-style octave synthwave bass (at C3)
    def fn_sbass(t, f):
        s = np.zeros_like(t)
        for h in range(1, 8):
            cutoff = np.exp(-t * (2.5 + h * 2.2))
            s += (1.0 / h) * (0.35 + 0.65 * cutoff) * np.sin(2 * np.pi * f * h * t)
        return np.tanh(s * 1.4) * np.exp(-t * 3.8) * np.minimum(1.0, t / 0.003)
    make_pitched('SYNTH_BASS', 48, 0.32, fn_sbass, loop_cycles=None)

    # 7: INST_BELL - Shimmering FM DX7 crystal bell
    def fn_bell(t, f):
        mod = 2.6 * np.exp(-t * 9.0) * np.sin(2 * np.pi * f * 3.5 * t)
        s = np.sin(2 * np.pi * f * t + mod) + 0.25 * np.sin(2 * np.pi * f * 2.0 * t)
        return s * np.exp(-t * 5.5) * np.minimum(1.0, t / 0.002)
    make_pitched('BELL', 60, 0.42, fn_bell, loop_cycles=None)

    # 8: INST_KICK - Punchy 80s analog kick drum
    def fn_kick(t, _f):
        # Pitch sweep 155 Hz -> 46 Hz
        phase = 2 * np.pi * (46.0 * t + (155.0 - 46.0) * (1.0 - np.exp(-t * 38.0)) / 38.0)
        click = rng.normal(0, 1, len(t)) * np.exp(-t * 220.0) * 0.35
        return (np.sin(phase) * np.exp(-t * 11.5) + click) * np.minimum(1.0, t / 0.001)
    make_pitched('KICK', 36, 0.26, fn_kick, loop_cycles=None)

    # 9: INST_SNARE - Gated 80s synthwave snare
    def fn_snare(t, _f):
        body = np.sin(2 * np.pi * (195.0 * t + 60.0 * (1.0 - np.exp(-t * 45.0)) / 45.0)) * np.exp(-t * 20.0)
        noise = rng.normal(0, 1, len(t))
        # Simple high-pass shimmer
        hp = np.diff(noise, prepend=0.0)
        gate = np.where(t < 0.14, 1.0, np.exp(-(t - 0.14) * 35.0))
        return (0.55 * body + 0.65 * hp * np.exp(-t * 9.0) * gate)
    make_pitched('SNARE', 48, 0.24, fn_snare, loop_cycles=None)

    # 10: INST_HIHAT - Crisp closed hi-hat
    def fn_hh(t, _f):
        noise = rng.normal(0, 1, len(t))
        hp = np.diff(np.diff(noise, prepend=0.0), prepend=0.0)
        metal = np.sin(2 * np.pi * 6200 * t) * np.sin(2 * np.pi * 4310 * t)
        return (0.75 * hp + 0.35 * metal) * np.exp(-t * 58.0)
    make_pitched('HIHAT', 60, 0.08, fn_hh, loop_cycles=None)

    # 11: INST_OHAT - Open hi-hat
    def fn_oh(t, _f):
        noise = rng.normal(0, 1, len(t))
        hp = np.diff(np.diff(noise, prepend=0.0), prepend=0.0)
        metal = np.sin(2 * np.pi * 6400 * t) * np.sin(2 * np.pi * 4120 * t)
        return (0.7 * hp + 0.35 * metal) * np.exp(-t * 14.0)
    make_pitched('OHAT', 60, 0.22, fn_oh, loop_cycles=None)

    # 12: INST_CRASH - Bright crash cymbal
    def fn_crash(t, _f):
        noise = rng.normal(0, 1, len(t))
        hp = np.diff(noise, prepend=0.0)
        metal = np.sin(2 * np.pi * 5120 * t) * np.sin(2 * np.pi * 3890 * t)
        return (0.75 * hp + 0.3 * metal) * np.exp(-t * 4.2)
    make_pitched('CRASH', 60, 0.55, fn_crash, loop_cycles=None)

    # 13: INST_TOM - Punchy 80s Simmons synth tom
    def fn_tom(t, f):
        phase = 2 * np.pi * (f * 0.45 * t + f * 0.55 * (1.0 - np.exp(-t * 18.0)) / 18.0)
        return np.sin(phase) * np.exp(-t * 12.0) * np.minimum(1.0, t / 0.001)
    make_pitched('TOM', 48, 0.22, fn_tom, loop_cycles=None)

    return insts

def build_engine_wave():
    """256-entry signed 16-bit rich sports-car V10/flat-6 engine waveform."""
    t = np.linspace(0, 2 * np.pi, 256, endpoint=False)
    # Rich harmonic combustion stack (fundamental + 2nd + 3rd + 5th + grit)
    w = (0.48 * np.sin(t) + 0.36 * np.sin(2 * t + 0.4) +
         0.24 * np.sin(3 * t + 0.9) + 0.16 * np.sin(4 * t) +
         0.12 * np.sin(5 * t + 1.2) + 0.08 * np.sin(7 * t))
    w = np.tanh(w * 1.35)
    w = w / np.max(np.abs(w)) * 12000.0
    return [int(round(v)) for v in w]

def compile_songs():
    """
    Pack all songs into flat byte arrays:
      pattern rows: 16 rows x 6 channels x 3 bytes (note, inst, vol) = 288 bytes/pat
      song headers: (bpm, pat_base, order_off, order_len, loop_idx)
    """
    song_list = songs.all_songs()
    all_pats = []
    all_orders = []
    song_meta = []

    for s in song_list:
        pat_base = len(all_pats)
        for p in s['pats']:
            row_bytes = []
            for row in p:
                for note, inst, vol in row:
                    row_bytes.extend([note & 0xFF, inst & 0xFF, vol & 0xFF])
            all_pats.append(row_bytes)
        order_off = len(all_orders)
        for o in s['order']:
            all_orders.append(pat_base + o)
        # Samples per 16th-note step at 25,000 Hz: 25000 * 60 / (bpm * 4)
        step_samples = int(round(SAMPLE_RATE * 15.0 / s['bpm']))
        song_meta.append((s['name'], step_samples, order_off, len(s['order']), s['loop']))

    return song_meta, all_pats, all_orders

# ---------------------------------------------------------------------------
# 7. Emitters (Dioptase assets.s, assets_data.h, assets_host.c, music.dat)
# ---------------------------------------------------------------------------

def emit_u16_asm(f, label, vals, align=4):
    f.write(f"  .align {align}\n  .global {label}\n{label}:\n")
    n = len(vals)
    i = 0
    while i + 1 < n:
        w = (int(vals[i]) & 0xFFFF) | ((int(vals[i + 1]) & 0xFFFF) << 16)
        f.write(f"  .fill {w}\n")
        i += 2
    if i < n:
        f.write(f"  .fild {int(vals[i]) & 0xFFFF}\n")

def emit_s16_asm(f, label, vals, align=4):
    emit_u16_asm(f, label, vals, align)

def emit_u8_asm(f, label, vals, align=4):
    f.write(f"  .align {align}\n  .global {label}\n{label}:\n")
    n = len(vals)
    i = 0
    while i + 3 < n:
        w = ((int(vals[i]) & 0xFF) |
             ((int(vals[i + 1]) & 0xFF) << 8) |
             ((int(vals[i + 2]) & 0xFF) << 16) |
             ((int(vals[i + 3]) & 0xFF) << 24))
        f.write(f"  .fill {w}\n")
        i += 4
    while i < n:
        f.write(f"  .filb {int(vals[i]) & 0xFF}\n")
        i += 1

def emit_s32_asm(f, label, vals, align=4):
    f.write(f"  .align {align}\n  .global {label}\n{label}:\n")
    for v in vals:
        f.write(f"  .fill {int(v) & 0xFFFFFFFF}\n")

def write_png(path, rgb_array):
    """Minimal pure-Python PNG writer (H x W x 3 uint8)."""
    h, w, _ = rgb_array.shape
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(rgb_array[y].tobytes())
    def chunk(tag, data):
        return (struct.pack('>I', len(data)) + tag + data +
                struct.pack('>I', zlib.crc32(tag + data) & 0xFFFFFFFF))
    ihdr = struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) + chunk(b'IDAT', zlib.compress(bytes(raw), 6)) + chunk(b'IEND', b'')
    with open(path, 'wb') as f:
        f.write(png)

def main():
    out_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    pal = build_palette()
    shade_tables = build_shade_tables(pal)
    car_models = [make_car_mesh(st) for st in ('gtr', 'f1', 'kitsune', 'rival')]
    sprites = make_sprites()
    tiles = build_tile_set()
    hw_sprites = build_hw_sprites()
    insts = synth_instruments()
    engine_wave = build_engine_wave()
    song_meta, all_pats, all_orders = compile_songs()

    # Trig LUT: 1024 entries in 16.16 fixed point
    sin_lut = [int(round(math.sin(2.0 * math.pi * i / 1024.0) * 65536.0)) for i in range(1024)]

    # Pitch step table for MIDI notes 0..127 (16.16 samples per tick relative to note 60)
    # Ratio = 2^((note - 60) / 12) * 65536
    note_step = [int(round((2.0 ** ((m - 60) / 12.0)) * 65536.0)) for m in range(128)]

    # Mu-law x 64 volume levels -> signed 16-bit sample table (64 * 256 = 16384 shorts = 32 KB)
    # Keep max per-channel level around 4200 so 6 channels + engine + SFX never clip!
    mulaw_f = decode_mulaw_table()
    mulaw_vol = []
    for lv in range(64):
        gain = (lv / 63.0) * 3500.0
        for b in range(256):
            mulaw_vol.append(int(round(mulaw_f[b] * gain)))

    # Write music.dat (raw concatenated mu-law instrument bytes)
    music_bytes = bytearray()
    inst_meta = []  # (offset, length, loop_start, loop_end, base_note)
    for ins in insts:
        off = len(music_bytes)
        data = ins['data'].tobytes()
        music_bytes.extend(data)
        inst_meta.append((off, len(data), ins['loop_start'], ins['loop_end'], ins['base_note']))
    music_dat_path = os.path.join(out_dir, 'music.dat')
    with open(music_dat_path, 'wb') as f:
        f.write(music_bytes)

    # Flatten shade tables: 6 * 16 * 256 u16
    shade_flat = []
    for btab in shade_tables:
        for row in btab:
            shade_flat.extend(row)

    # Flatten car meshes
    car_verts_flat = []   # (x, y, z) * total_verts as s16
    car_tris_flat = []    # (v0, v1, v2, nx, ny, nz, mat, pad) as s16 (8 shorts/tri)
    car_mesh_meta = []    # (v_off, v_cnt, t_off, t_cnt) as s32
    v_off = 0
    t_off = 0
    for verts, tris in car_models:
        car_mesh_meta.extend([v_off, len(verts), t_off, len(tris)])
        for (x, y, z) in verts:
            car_verts_flat.extend([x, y, z, 0])  # 4 shorts/vert for shift-indexed access!
        for (v0, v1, v2, nx, ny, nz, mat, bias) in tris:
            car_tris_flat.extend([v0, v1, v2, nx, ny, nz, mat, bias])
        v_off += len(verts)
        t_off += len(tris)

    # Flatten sprites
    spr_pixels_flat = bytearray()
    spr_meta = []  # (offset, w, h, pad)
    for name, w, h, img in sprites:
        spr_meta.extend([len(spr_pixels_flat), w, h, 0])
        spr_pixels_flat.extend(img.tobytes())

    # Flatten tiles & hw_sprites
    tiles_flat = []
    for t in tiles:
        tiles_flat.extend(t)
    hw_flat = []
    for sp in hw_sprites:
        hw_flat.extend(sp)

    # Flatten song patterns
    pat_flat = []
    for p in all_pats:
        pat_flat.extend(p)

    # Flatten song meta (step_samples, order_off, order_len, loop_idx)
    song_meta_flat = []
    for (sname, step_s, o_off, o_len, loop_i) in song_meta:
        song_meta_flat.extend([step_s, o_off, o_len, loop_i])

    # Flatten inst meta (off, len, loop_start, loop_end, base_note, pad)
    inst_meta_flat = []
    for (off, ln, ls, le, bn) in inst_meta:
        inst_meta_flat.extend([off, ln, ls, le, bn, 0])

    # ---- Emit assets_data.h ----
    hdr_path = os.path.join(out_dir, 'assets_data.h')
    with open(hdr_path, 'w') as f:
        f.write("/* Auto-generated by tools/gen_assets.py — do not edit by hand. */\n")
        f.write("#ifndef OVERDRIVE_ASSETS_DATA_H\n#define OVERDRIVE_ASSETS_DATA_H\n\n")
        f.write(f"#define NUM_BIOMES 6\n")
        f.write(f"#define NUM_SHADE_LEVELS 16\n")
        f.write(f"#define NUM_CAR_MODELS {len(car_models)}\n")
        f.write(f"#define NUM_SPRITES {len(sprites)}\n")
        f.write(f"#define NUM_HW_SPRITES {len(hw_sprites)}\n")
        f.write(f"#define NUM_SONGS {len(song_meta)}\n")
        f.write(f"#define NUM_INSTRUMENTS {len(insts)}\n")
        f.write(f"#define MUSIC_DAT_BYTES {len(music_bytes)}\n")
        f.write(f"#define PAT_BYTES 288\n\n")
        for i, (name, w, h, _) in enumerate(sprites):
            f.write(f"#define SPR_{name} {i}\n")
        f.write("\n")
        f.write(f"extern unsigned short g_pal_shade[{len(shade_flat)}];\n")
        f.write(f"extern short g_car_verts[{len(car_verts_flat)}];\n")
        f.write(f"extern short g_car_tris[{len(car_tris_flat)}];\n")
        f.write(f"extern int g_car_mesh_meta[{len(car_mesh_meta)}];\n")
        f.write(f"extern unsigned char g_spr_pixels[{len(spr_pixels_flat)}];\n")
        f.write(f"extern int g_spr_meta[{len(spr_meta)}];\n")
        f.write(f"extern unsigned short g_tile_gfx[{len(tiles_flat)}];\n")
        f.write(f"extern unsigned short g_hw_sprites[{len(hw_flat)}];\n")
        f.write(f"extern int g_sin_lut[{len(sin_lut)}];\n")
        f.write(f"extern int g_note_step[{len(note_step)}];\n")
        f.write(f"extern short g_mulaw_vol[{len(mulaw_vol)}];\n")
        f.write(f"extern short g_engine_wave[{len(engine_wave)}];\n")
        f.write(f"extern unsigned char g_song_pats[{len(pat_flat)}];\n")
        f.write(f"extern unsigned char g_song_orders[{len(all_orders)}];\n")
        f.write(f"extern int g_song_meta[{len(song_meta_flat)}];\n")
        f.write(f"extern int g_inst_meta[{len(inst_meta_flat)}];\n")
        f.write("\n#endif\n")

    # ---- Emit assets.s (Dioptase assembly read-only data) ----
    asm_path = os.path.join(out_dir, 'assets.s')
    with open(asm_path, 'w') as f:
        f.write("# Auto-generated by tools/gen_assets.py\n")
        f.write("  .data\n")
        # Page-align shade tables (4096 bytes) so each biome's 8 KB table uses exactly 2 TLB pages!
        emit_u16_asm(f, 'g_pal_shade', shade_flat, align=4096)
        emit_s16_asm(f, 'g_car_verts', car_verts_flat, align=4)
        emit_s16_asm(f, 'g_car_tris', car_tris_flat, align=4)
        emit_s32_asm(f, 'g_car_mesh_meta', car_mesh_meta, align=4)
        emit_u8_asm(f, 'g_spr_pixels', spr_pixels_flat, align=4)
        emit_s32_asm(f, 'g_spr_meta', spr_meta, align=4)
        emit_u16_asm(f, 'g_tile_gfx', tiles_flat, align=4)
        emit_u16_asm(f, 'g_hw_sprites', hw_flat, align=4)
        emit_s32_asm(f, 'g_sin_lut', sin_lut, align=4096)
        emit_s32_asm(f, 'g_note_step', note_step, align=4)
        emit_s16_asm(f, 'g_mulaw_vol', mulaw_vol, align=4096)
        emit_s16_asm(f, 'g_engine_wave', engine_wave, align=4)
        emit_u8_asm(f, 'g_song_pats', pat_flat, align=4)
        emit_u8_asm(f, 'g_song_orders', all_orders, align=4)
        emit_s32_asm(f, 'g_song_meta', song_meta_flat, align=4)
        emit_s32_asm(f, 'g_inst_meta', inst_meta_flat, align=4)

    # ---- Emit assets_host.c (for native gcc tests & fast preview renderer) ----
    host_c_path = os.path.join(out_dir, 'tests', 'assets_host.c')
    def emit_c_arr(f, ctype, name, vals):
        f.write(f"{ctype} {name}[] = {{\n")
        for i in range(0, len(vals), 16):
            f.write("  " + ",".join(str(int(v)) for v in vals[i:i + 16]) + ",\n")
        f.write("};\n")
    with open(host_c_path, 'w') as f:
        f.write("/* Auto-generated host C data mirror of assets.s */\n")
        emit_c_arr(f, "unsigned short", "g_pal_shade", shade_flat)
        emit_c_arr(f, "short", "g_car_verts", car_verts_flat)
        emit_c_arr(f, "short", "g_car_tris", car_tris_flat)
        emit_c_arr(f, "int", "g_car_mesh_meta", car_mesh_meta)
        emit_c_arr(f, "unsigned char", "g_spr_pixels", spr_pixels_flat)
        emit_c_arr(f, "int", "g_spr_meta", spr_meta)
        emit_c_arr(f, "unsigned short", "g_tile_gfx", tiles_flat)
        emit_c_arr(f, "unsigned short", "g_hw_sprites", hw_flat)
        emit_c_arr(f, "int", "g_sin_lut", sin_lut)
        emit_c_arr(f, "int", "g_note_step", note_step)
        emit_c_arr(f, "short", "g_mulaw_vol", mulaw_vol)
        emit_c_arr(f, "short", "g_engine_wave", engine_wave)
        emit_c_arr(f, "unsigned char", "g_song_pats", pat_flat)
        emit_c_arr(f, "unsigned char", "g_song_orders", all_orders)
        emit_c_arr(f, "int", "g_song_meta", song_meta_flat)
        emit_c_arr(f, "int", "g_inst_meta", inst_meta_flat)

    # Optional preview contact sheet if --preview <path> given
    if len(sys.argv) >= 3 and sys.argv[1] == '--preview':
        sheet = np.zeros((160, 520, 3), dtype=np.uint8)
        sheet[:, :] = (16, 20, 32)
        ox, oy = 6, 6
        for name, w, h, img in sprites:
            if ox + w + 8 > 520:
                ox = 6
                oy += 68
            for y in range(h):
                for x in range(w):
                    c = img[y, x]
                    if c != 0:
                        sheet[oy + y, ox + x] = pal[c]
            ox += w + 8
        write_png(sys.argv[2], sheet)

    print(f"Generated assets.s, assets_data.h, tests/assets_host.c, music.dat ({len(music_bytes)} bytes)")
    print(f"  Car models: {[(len(v), len(t)) for v, t in car_models]} (verts, tris)")
    print(f"  Sprites: {len(sprites)} ({len(spr_pixels_flat)} bytes), Songs: {len(song_meta)}, Patterns: {len(all_pats)}")

if __name__ == '__main__':
    main()
