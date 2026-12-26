"""The Drift: a floorless geode of floating layered stone, blossom, wind and kites,
centred on a basalt Mast and circled by a great whale of stone.
"""
import worldkit as k
from . import mast, near, garden, outer, whale, places, lips


def build():
    """Cut the floorless hollow, raise the Mast, then furnish each region in turn."""
    w = k.World("drift", seed=61)
    mast.hollow(w)
    mast.spire(w)
    near.build(w)
    garden.build(w)
    outer.build(w)
    whale.build(w)
    places.build(w)
    lips.build(w)
    k.seal(w, hue="black", bottom=False)
    return w
