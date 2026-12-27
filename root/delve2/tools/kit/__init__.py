"""Public region-building API. Lengths are metres, angles are degrees."""

from .core import ADD, BOTH, CLEAR, FLOW, GLOW, SKY, WATER, STYLES, Scene, ring


from .architecture import Architecture
from .details import Details, scatter


class Region(Architecture, Details, Scene):
    """A named region ready to receive world-building commands."""
