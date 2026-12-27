"""Sculpt and animate `gooddog`: the four-legged stone dog with a broken tail stump.

Reuses the hound build from dog.py with a clean fractured stump where the fifth leg
broke off, a chipped left ear, a warmer chest crystal, and five friendly movements
(point, wag, dig, howl, roll_over).
"""

from dog import build_dog_figure


def build():
  """Entry point called by tools/figures.py."""
  return build_dog_figure(name="gooddog", is_good=True)
