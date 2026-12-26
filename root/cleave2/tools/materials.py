"""The materials that places are built of.

Each has a picture (textures/), how large it is drawn, what it does to light, and
whether clefts open in it. carve.py copies what a region uses into its file.

dens   texels to the metre are 32 << dens, where the picture shows texel by texel
cut    class of the ends that open in it: -1 fine, 0 plain, 1 coarse, 2 great
kind   wall, void (the bottom of a pit), sky, mirror
self   1..255: shines like this whatever the light; for a mirror, sixteenths of
       the light it keeps
refl   the colour it reflects, for the light that bounces from it; if it is not
       given, that of its picture
emit   the light it gives off; emit2 the same while the second lamps are on

Here are those of IDLE's place; materials_hotel.py and so on, which begin with
`from materials import material`, have those of the other places.
"""

KINDS = {"wall": 0, "void": 1, "sky": 2, "mirror": 3}


class Material:
    """One row of the table below."""


MATERIALS = {}


def material(name, tex=None, **more):
    """Add a material; without tex it has the picture of its own name."""
    m = Material()
    m.tex = tex or name
    m.dens = more.pop("dens", 0)
    m.kind = KINDS[more.pop("kind", "wall")]
    cut = more.pop("cut", None)
    m.cut = 0 if cut is None else 8 + cut
    m.self = more.pop("self", 0)
    m.refl = more.pop("refl", None)
    m.emit = more.pop("emit", (0, 0, 0))
    m.emit2 = more.pop("emit2", None)
    if more:
        raise ValueError("%s: unknown property %s" % (name, ", ".join(more)))
    MATERIALS[name] = m


WHITE = (0.80, 0.81, 0.80)
material("fine", dens=1, cut=-1, refl=WHITE)
material("plain", cut=0, refl=WHITE)
material("coarse", cut=1, refl=WHITE)
material("great", cut=2, refl=WHITE)
material("floor", cut=0, refl=(0.62, 0.63, 0.62))
material("basalt", refl=(0.16, 0.17, 0.19))
material("steel", refl=(0.36, 0.38, 0.40))
material("lamp", self=255, refl=(0.9, 0.9, 0.9), emit=(9.0, 9.4, 9.8))
material("amber", self=255, refl=(0.9, 0.8, 0.6), emit=(10.0, 6.0, 2.4))
material("crystal", self=170, refl=(0.10, 0.55, 0.40), emit=(0.12, 1.3, 0.9))
material("void", kind="void", self=200, refl=(0.01, 0.02, 0.03))
material("hazard", refl=(0.45, 0.36, 0.10))
material("grate", refl=(0.22, 0.23, 0.25))
material("pipes", refl=(0.25, 0.24, 0.24))
material("ivy", refl=(0.15, 0.29, 0.15))
material("idle_mended", cut=0, refl=(.76, .74, .68))
material("idle_spent", tex="grate")  # The protective grille of a dead lamp.
# A distant shaft behind sealed glass. It must never behave like a void pit.
material("idle_dark", tex="void", self=38, refl=(.01, .02, .03))
# Distant walls at half density keep room in the atlas for the brighter gallery.
material("idle_far", tex="basalt", dens=-1, refl=(.10, .11, .13))
material("sky", tex="none", kind="sky", refl=(0, 0, 0))
# A piece of the great dark board in the hall, with a line of the log on it.
material("log_slate", tex="hub_stone", dens=1, self=26, refl=(.03, .035, .04))
material("mirror", tex="basalt", kind="mirror", self=12, refl=(0.3, 0.3, 0.3))


def realms():
    """The materials of the other places are in files of their own."""
    import importlib
    import os
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ("hotel", "wheel", "station", "kernel", "hub", "pictures"):
        if os.path.exists(os.path.join(here, "materials_%s.py" % name)):
            importlib.import_module("materials_" + name)


realms()
