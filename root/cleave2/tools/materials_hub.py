"""Keep the four inlays readable and their light local. The glass adds its
own dust to a reflection that keeps twelve sixteenths of the light.
For the four places together, paint one strip sixteen metres along x by one
along y. Start at a multiple of sixteen in x to put teal at the low end.
"""
from materials import material

material("hub_glass", kind="mirror", self=12, refl=(0.17, 0.19, 0.23))
material("hub_stone", dens=-1, refl=(0.052, 0.058, 0.079))
material("hub_teal", dens=-1, self=213, emit=(0.032, 0.273, 0.218))
material("hub_rose", dens=-1, self=213, emit=(0.342, 0.113, 0.068))
material("hub_green", dens=-1, self=213, emit=(0.107, 0.288, 0.049))
material("hub_ice", dens=-1, self=213, emit=(0.093, 0.184, 0.316))
material("hub_line", dens=-1, self=229, emit=(0.083, 0.052, 0.028))
material("hub_lamp", tex="station_lamp", dens=1, self=178, emit=(2.37, 1.95, 1.26))

# The hall uses a lower density on its full-height walls. The glows at the
# feet and crowns of the shafts light the stone on either side of each gate.
material("hub_ashlar", dens=-1)
material("hub_pier", tex="pipes", dens=-1)
# Small white tiles for the niche under the balcony, at the density of plain ones.
material("hub_fine", tex="fine", cut=-1, refl=(.78, .78, .74))
for colour in ("ice", "rose", "teal", "green"):
    material("hub_shaft_"+colour, tex="hub_"+colour, dens=-1, self=252)
material("hub_backlight", tex="amber", dens=-1, self=255, emit=(1.65, .98, .35))
