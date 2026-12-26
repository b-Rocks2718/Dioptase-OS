"""The originals in tools/art include their frames, pins and paper margins.
Keep each print together as a single two by two sheet in the wall atlas.
"""
import numpy as np


def paper(v):
    """The unprinted stock beneath a missing illustration."""
    return np.full((128, 128, 3), (.81, .76, .66))


TEXTURES = {
    "station_cove": (2, 1, paper),
    "station_summit": (2, 1, paper),
    "wheel_care": (2, 1, paper),
    "wheel_drawing": (2, 1, paper),
    "hotel_umbrella": (2, 1, paper),
    "kernel_snapshot": (2, 1, paper),
}
