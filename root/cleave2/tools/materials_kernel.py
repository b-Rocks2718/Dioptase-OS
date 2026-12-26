"""The kernel has warm whitewashed walls, a good surface for the weak green
of the machines to bounce off. Only this stone takes cuts. The cork
board and window each fill a two-metre square on even coordinates. On the
floor, the one-metre cable channel follows the y axis.
"""
from materials import material

LIME = (0.80, 0.78, 0.72)
material("kernel_fine", dens=1, cut=-1, refl=LIME)
material("kernel_plain", cut=0, refl=LIME)
material("kernel_coarse", cut=1, refl=LIME)
material("kernel_great", cut=2, refl=LIME)
material("kernel_concrete")
material("kernel_lino")
material("kernel_raised", dens=1)
material("kernel_cables", dens=1)
material("kernel_channel", dens=1)
material("kernel_wood", dens=1)
material("kernel_cork", dens=1)
material("kernel_listing", dens=1)
material("kernel_books", dens=1)
material("kernel_rack", dens=1, self=159, emit=(0.062, 0.081, 0.053))
material("kernel_monitor", dens=1, self=225, emit=(0.122, 0.473, 0.197))
material("kernel_lamp", dens=1, self=255, emit=(9.7, 7.82, 4.41))
material("kernel_window", self=177, emit=(0.06, 0.09, 0.21))
