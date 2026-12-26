"""Passages between regions, in coordinates of their own: a runs along the way out
of a room from the inner side of its wall, b to the right of whoever leaves, h up
from the floor. So a room is built the same way whichever wall its doors are in.
"""


class Way:
    """A passage that leads out of a room on side n, s, e or w; x, y is the middle of
    the threshold and z its floor."""

    TURN = {"n": (0, 1), "s": (0, -1), "e": (1, 0), "w": (-1, 0)}
    LOOK = {"n": "+y", "s": "-y", "e": "+x", "w": "-x"}
    YAW = {"n": 90, "s": 270, "e": 0, "w": 180}
    BACK = {"n": "s", "s": "n", "e": "w", "w": "e"}

    def __init__(self, c, x, y, z, side):
        """Only notes where it is; nothing is carved yet."""
        self.c, self.x, self.y, self.z, self.side = c, x, y, z, side
        self.dx, self.dy = self.TURN[side]

    def at(self, a, b=0.0, h=0.0):
        """The place in the region of a point of the passage."""
        return self.x + a * self.dx + b * self.dy, self.y + a * self.dy - b * self.dx, self.z + h

    def point(self, a, b=0.0, h=0.0):
        """The same, as the text format writes it."""
        return "%g,%g,%g" % self.at(a, b, h)

    def cells(self, a0, a1, b0, b1, h0, h1):
        """The corners of a block of the passage."""
        p, q = self.at(a0, b0, h0), self.at(a1, b1, h1)
        lo = [int(round(min(u, v))) for u, v in zip(p, q)]
        hi = [int(round(max(u, v))) for u, v in zip(p, q)]
        return (*lo, *hi)

    def size(self, along, across, high):
        """The extent of something in it."""
        return "%g,%g,%g" % ((along, across, high) if self.dx else (across, along, high))

    def walls(self):
        """Its sides as seen when leaving: left, right, end, and where it begins."""
        return {"n": "wens", "s": "ewsn", "e": "nsew", "w": "snwe"}[self.side]
