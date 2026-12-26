"""Small island home props appended at the end of models.dat: 16 vpm.

Defines four quiet models for the house and island:
- book: cloth-bound picture book in the colour of the coat on the hook, with
  yellowed pages and a silk ribbon bookmark (closed, open, and 3-frame stir).
- wind_chime: wooden bar with hanging shells/bells for the house doorway
  (still and 3-frame swing).
- spyglass: small brass telescope on a wooden tripod for the headland (idle).
- island_bird: small perched songbird that flushes and returns (perch, fly).
"""
import math
import vox

COAT_DARK = (0.18, 0.22, 0.28)
COAT_MAIN = (0.28, 0.34, 0.42)
COAT_TRIM = (0.48, 0.56, 0.64)
PAPER_LIGHT = (0.93, 0.87, 0.72)
PAPER_EDGE = (0.80, 0.72, 0.54)
INK_DARK = (0.24, 0.17, 0.12)
RIBBON_RED = (0.68, 0.22, 0.19)
GOLD_TRIM = (0.86, 0.70, 0.30)
WOOD_DARK = (0.30, 0.20, 0.12)
WOOD_MID = (0.48, 0.33, 0.20)
BRASS_DARK = (0.52, 0.38, 0.16)
BRASS_MID = (0.76, 0.58, 0.24)
BRASS_BRIGHT = (0.94, 0.82, 0.42)
SHELL_PALE = (0.90, 0.86, 0.76)
SHELL_WARM = (0.78, 0.68, 0.56)


def _book_closed():
    """Closed cloth-bound book lying flat on the table, with ribbon bookmark."""
    c = vox.Canvas(20, 16, 12)
    # Bottom and top cloth boards.
    c.round_box((0.0, 0.5, 0.0), (4.2, 0.5, 5.0), 0.15, COAT_DARK)
    c.round_box((0.0, 2.7, 0.0), (4.2, 0.5, 5.0), 0.15, COAT_MAIN)
    # Rounded cloth spine along left edge (-x).
    c.capsule((-4.2, 1.6, -4.8), (-4.2, 1.6, 4.8), 1.35, 1.35, COAT_DARK)
    # Pale trim & small embossed gold star on top cover.
    c.round_box((0.0, 3.0, -3.5), (3.0, 0.25, 0.35), 0.05, COAT_TRIM)
    c.round_box((0.0, 3.0, 3.5), (3.0, 0.25, 0.35), 0.05, COAT_TRIM)
    c.put(0.0, 3.3, 0.0, GOLD_TRIM)
    c.put(-1.0, 3.3, 0.0, GOLD_TRIM)
    c.put(1.0, 3.3, 0.0, GOLD_TRIM)
    c.put(0.0, 3.3, -1.0, GOLD_TRIM)
    c.put(0.0, 3.3, 1.0, GOLD_TRIM)
    # Yellowed page block tucked inside.
    c.round_box((0.1, 1.6, 0.0), (3.7, 0.85, 4.4), 0.1, PAPER_EDGE)
    # Silk ribbon bookmark trailing out the front edge (+z).
    c.capsule((0.4, 1.2, 4.2), (1.0, 0.4, 6.8), 0.45, 0.40, RIBBON_RED)
    c.ground()
    return c


def _book_open(leaf_angle_deg=0.0):
    """Open cloth-bound book lying on the table, optionally with a stirring leaf."""
    c = vox.Canvas(20, 16, 12)
    # Open cloth cover boards flat on table.
    c.round_box((0.0, 0.4, 0.0), (7.5, 0.45, 4.8), 0.12, COAT_MAIN)
    c.round_box((0.0, 0.5, 0.0), (1.0, 0.5, 4.8), 0.1, COAT_DARK)
    # Left and right yellowed page stacks with slight gentle arch from spine.
    for sx in (-1, 1):
        for ix in range(1, 7):
            x = sx * ix
            arch = 0.65 * math.sin(ix / 6.5 * math.pi)
            h = 0.6 + arch * 0.5
            c.round_box((x, 0.8 + h, 0.0), (0.6, h, 4.2), 0.08, PAPER_LIGHT if ix < 6 else PAPER_EDGE)
    # Subtle tiny ink sketch marks on both pages.
    c.round_box((-3.6, 2.5, -0.2), (1.4, 0.25, 2.0), 0.05, INK_DARK)
    c.round_box((-3.6, 2.6, -0.2), (0.9, 0.25, 1.4), 0.05, PAPER_EDGE)
    c.round_box((3.6, 2.5, -0.2), (1.4, 0.25, 2.0), 0.05, INK_DARK)
    c.round_box((3.6, 2.6, -0.2), (0.9, 0.25, 1.4), 0.05, PAPER_EDGE)
    # Silk ribbon resting down the center spine crease and trailing out front.
    c.capsule((0.0, 1.6, -4.0), (0.0, 1.6, 4.4), 0.38, 0.38, RIBBON_RED)
    c.capsule((0.0, 1.4, 4.4), (0.8, 0.4, 6.8), 0.38, 0.35, RIBBON_RED)
    # Optional turning page leaf rising from the center spine.
    if leaf_angle_deg > 1.0:
        rad = math.radians(leaf_angle_deg)
        for step in range(1, 7):
            r = float(step)
            lx = r * math.cos(rad)
            ly = 2.0 + r * math.sin(rad)
            c.round_box((lx, ly, 0.0), (0.5, 0.45, 4.0), 0.05, PAPER_LIGHT)
    c.ground()
    return c


def _book():
    """Picture book model with closed, open, and 3-frame stirring leaf poses."""
    return vox.ModelDef("book", 16, [
        ("closed", [_book_closed()]),
        ("open", [_book_open(0.0)]),
        ("stir", [_book_open(26.0), _book_open(62.0), _book_open(108.0)]),
    ])


def _chime_pose(swing_deg):
    """Hanging doorway wind chime tilted by swing_deg along z."""
    c = vox.Canvas(14, 12, 16)
    # Top wooden crossbar suspended near top of canvas.
    c.capsule((-4.5, 13.5, 0.0), (4.5, 13.5, 0.0), 0.65, 0.65, WOOD_MID)
    rad = math.radians(swing_deg)
    # Four dangling strings with pale shells / small brass bells.
    drops = [(-3.4, 7.5, SHELL_PALE), (-1.2, 9.5, SHELL_WARM), (1.2, 8.8, SHELL_PALE), (3.4, 6.8, BRASS_MID)]
    for x, length, col in drops:
        bx = x + math.sin(rad) * 1.4
        by = 13.2 - length * math.cos(rad)
        bz = math.sin(rad) * length * 0.65
        c.capsule((x, 13.0, 0.0), (bx, by + 1.1, bz), 0.25, 0.25, WOOD_DARK)
        c.ellipsoid((bx, by, bz), (0.85, 1.25, 0.85), col)
    c.ground()
    return c


def _wind_chime():
    """Doorway wind-chime model (still and swinging)."""
    return vox.ModelDef("wind_chime", 16, [
        ("still", [_chime_pose(0.0)]),
        ("swing", [_chime_pose(22.0), _chime_pose(-18.0), _chime_pose(12.0)]),
    ])


def _spyglass():
    """Weathered brass spyglass on a wooden tripod for the headland."""
    c = vox.Canvas(18, 22, 22)
    # Three angled wooden tripod legs meeting at y=13.5.
    apex = (0.0, 13.5, 0.0)
    for ang in (30.0, 150.0, 270.0):
        r = math.radians(ang)
        foot = (math.cos(r) * 5.2, 0.6, math.sin(r) * 5.2)
        c.capsule(foot, apex, 0.65, 0.55, WOOD_DARK)
    # Brass cradle & yoke at the top.
    c.ellipsoid((0.0, 14.3, 0.0), (1.4, 1.1, 1.4), BRASS_DARK)
    # Telescoping brass tube angled gently upward (+z, +y).
    c.capsule((0.0, 13.2, -5.8), (0.0, 15.0, -1.2), 0.95, 1.25, BRASS_MID)
    c.capsule((0.0, 15.0, -1.2), (0.0, 17.6, 5.8), 1.35, 1.65, BRASS_BRIGHT)
    # Objective lens rim & pale blue glass glint at front.
    c.ellipsoid((0.0, 17.8, 6.2), (1.3, 1.3, 0.6), (0.58, 0.78, 0.92))
    # Eyepiece ring at back.
    c.ellipsoid((0.0, 13.1, -6.1), (0.9, 0.9, 0.5), BRASS_DARK)
    c.ground()
    return vox.ModelDef("spyglass", 16, [("idle", [c])])


def _bird_pose(flying=False, wing_up=True, head_turn=0.0):
    """Small slate-and-cream island songbird perched or fluttering."""
    c = vox.Canvas(14, 12, 12)
    body_y = 5.0 if flying else 3.2
    # Plump dark-slate back and warm cream breast.
    c.ellipsoid((0.0, body_y, 0.0), (2.0, 1.7, 3.0), COAT_MAIN)
    c.ellipsoid((0.0, body_y - 0.5, 0.8), (1.5, 1.2, 2.0), PAPER_LIGHT)
    # Small head & pointed beak looking forward (+z).
    hx = head_turn
    c.ellipsoid((hx, body_y + 1.8, 2.3), (1.35, 1.35, 1.45), COAT_DARK)
    c.cone((hx, body_y + 1.6, 3.3), (hx, body_y + 1.5, 4.9), 0.55, 0.15, GOLD_TRIM)
    # Tail feathers angled up at back (-z).
    c.capsule((0.0, body_y + 0.3, -2.5), (0.0, body_y + 1.5, -5.2), 0.8, 0.45, COAT_DARK)
    if flying:
        wy = body_y + (2.6 if wing_up else -1.4)
        c.capsule((-1.5, body_y + 0.4, 0.2), (-5.8, wy, -0.4), 1.1, 0.65, COAT_DARK)
        c.capsule((1.5, body_y + 0.4, 0.2), (5.8, wy, -0.4), 1.1, 0.65, COAT_DARK)
    else:
        # Folded wings and tiny legs.
        c.ellipsoid((-1.8, body_y, -0.2), (0.65, 1.1, 2.2), COAT_DARK)
        c.ellipsoid((1.8, body_y, -0.2), (0.65, 1.1, 2.2), COAT_DARK)
        c.capsule((-0.8, 1.6, 0.0), (-0.8, 0.2, 0.4), 0.3, 0.3, WOOD_DARK)
        c.capsule((0.8, 1.6, 0.0), (0.8, 0.2, 0.4), 0.3, 0.3, WOOD_DARK)
    c.ground()
    return c


def _island_bird():
    """Small perched/fluttering island songbird."""
    return vox.ModelDef("island_bird", 16, [
        ("perch", [_bird_pose(False, True, 0.0), _bird_pose(False, True, 0.6)]),
        ("fly", [_bird_pose(True, True, 0.0), _bird_pose(True, False, 0.0)]),
    ])


def build():
    """Return all 4 home and island prop ModelDefs."""
    return [_book(), _wind_chime(), _spyglass(), _island_bird()]
