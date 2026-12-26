"""Underwood is arranged around the silhouette of one great tree. The three
districts have different kinds of height, from narrow stone beds to an open
canopy and the exposed roofs of a buried settlement.
"""
import worldkit as k
from . import land, garden, caps, burrows, tree, places


def build():
    """Cut the major routes before laying the buildings and planting the wood."""
    w = k.World("underwood", seed=47)
    land.build(w)
    w.mark("start", 49.5, 58, 189.5, yaw=0)
    garden.build(w)
    caps.build(w)
    burrows.build(w)
    tree.build(w)
    places.build(w)
    k.seal(w)
    return w
