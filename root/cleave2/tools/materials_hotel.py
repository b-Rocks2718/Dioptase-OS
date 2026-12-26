"""The hotel's cream stone reflects a little gold into the room. The light of
the opal glass is warmer still. Hang each painting on a two metre square with
its lower corner on even metre coordinates to keep the gilt frame intact.
"""
from materials import material

MARBLE = (0.79, 0.72, 0.60)
material("hotel_fine", dens=1, cut=-1, refl=MARBLE)
material("hotel_plain", cut=0, refl=MARBLE)
material("hotel_coarse", cut=1, refl=MARBLE)
material("hotel_great", cut=2, refl=MARBLE)
material("hotel_green")
material("hotel_walnut")
material("hotel_parquet")
material("hotel_wallpaper", dens=1)
material("hotel_sage")
material("hotel_brass")
material("hotel_curtain")
material("hotel_ceiling")
material("hotel_lamp", dens=1, self=255, emit=(11.0, 8.4, 5.5))
material("hotel_porter", dens=1)
material("hotel_queue", dens=1)
material("hotel_carpet")
material("hotel_runner")
