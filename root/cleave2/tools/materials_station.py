"""Cold porcelain in the snow and warm light under the station roof. Keep
the bounce nearly neutral across all four sizes of glazed stone. Place the board and windows on
two-metre boundaries. Rails run north on a two-metre pitch. The sign is one
metre high and spans four metres, starting at a multiple of four.
"""
from materials import material

GLAZE = (0.74, 0.80, 0.83)
material("station_fine", dens=1, cut=-1, refl=GLAZE)
material("station_plain", cut=0, refl=GLAZE)
material("station_coarse", cut=1, refl=GLAZE)
material("station_great", cut=2, refl=GLAZE)
material("station_brick")
material("station_iron", dens=-1)
material("station_snow")
material("station_cobbles")
material("station_ice")
material("station_ice_wall")
material("station_planks", dens=-1)
material("station_window", self=211, emit=(1.58, 1.12, 0.71))
material("station_lamp", dens=1, self=255, emit=(11.0, 7.3, 3.89))
material("station_rails")
material("station_board", dens=1)
material("station_sign")
