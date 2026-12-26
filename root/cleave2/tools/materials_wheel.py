"""The green seals account for the slight tint in the light off the white shell.
The garden's strip lamps supply nearly neutral daylight for all four floors.
"""
from materials import material

SHELL = (0.695, 0.818, 0.745)
material("wheel_fine", dens=1, cut=-1, refl=SHELL)
material("wheel_plain", cut=0, refl=SHELL)
material("wheel_coarse", cut=1, refl=SHELL)
material("wheel_great", cut=2, refl=SHELL)
material("wheel_hull")
material("wheel_padding")
material("wheel_planks")
material("wheel_kitchen", dens=1)
material("wheel_lamp", dens=1, self=255, emit=(9.4, 10.3, 10.0))
# Opposite banks illuminate each other's glass. Fixed self-light would
# leave white spots all round the axle after the wheel stops.
material("wheel_dynamo", tex="wheel_lamp", dens=1, emit=(16, 18, 18), emit2=(0, 0, 0))
material("wheel_grate")
material("wheel_hazard", dens=1)
material("wheel_grass")
material("wheel_soil")
material("wheel_vegetables")
material("wheel_beans")
