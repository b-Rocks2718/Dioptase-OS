#!/usr/bin/env python3
"""Pack pictures that belong to no stratum into the files data/ui and data/cards
(see ui.h): plates that are laid over the game's picture, icons for sprites, and
the font."""
import struct
import numpy as np
from pack import WHITE, LIGHT_FULL, STEP, cluster, nearest

CLEAR, INK = 0xF000, 0xC000


class PackUi:
    """Collects pictures; write() saves them in the order they came."""

    def __init__(self):
        self.plates, self.icons, self.letters = [], [], None

    def plate(self, name, light, mask=None, add=False, seed=1):
        """A picture as it should appear: light is H x W x 3, linear, 0..1 (what is
        above 1 only gets whiter). One pixel is one cell of the game, two of the
        screen. mask says where there is a picture at all. add: the light is
        added to what is behind (for glows and letters of fire); then black is
        nothing, and no mask is needed."""
        light = np.asarray(light, float)
        h, w = light.shape[:2]
        assert len(name) < 16 and w <= 512 and h <= 384, name
        there = np.ones((h, w), bool) if mask is None else np.asarray(mask, bool)
        if add:
            there = there & (light.max(-1) > 1 / 200)
        logs = (np.log2(np.clip(light, 1 / 256, 2)) * 16).reshape(-1, 3).astype(np.float32)
        weights = there.reshape(-1).astype(float)
        index = np.zeros(h * w, np.uint8)
        tones = [0] * 256
        if weights.any():
            centres = cluster(logs, weights, 255, 14, seed)
            centres = centres[np.argsort(centres.sum(1))]
            index = np.where(weights > 0, nearest(logs, centres) + 1, 0).astype(np.uint8)
            full = (WHITE + LIGHT_FULL) // STEP
            for i, c in enumerate(centres):
                r, g, b = (int(np.clip(np.rint(full + v), 0, 250)) * STEP for v in c)
                tones[i + 1] = r << 20 | g << 10 | b
        self.plates.append((name, w, h, int(add), tones, index))

    def icon(self, name, rgb, mask):
        """32 x 32 pixels of the screen; rgb 0..1 as painted on a screen (not
        linear). There are 16 steps per channel and no half-transparent pixels."""
        rgb, mask = np.asarray(rgb, float), np.asarray(mask, bool)
        assert rgb.shape == (32, 32, 3) and mask.shape == (32, 32) and len(name) < 16, name
        v = np.clip(np.rint(rgb * 15), 0, 15).astype(int)
        colour = v[..., 0] | v[..., 1] << 4 | v[..., 2] << 8
        self.icons.append((name, np.where(mask, colour, CLEAR)))

    def font(self, glyphs, edge=(0, 0, 0)):
        """glyphs: for each character from ' ' to '~' an array 16 high and 8 wide:
        0 clear, 1 the dark edge that keeps letters readable on any picture, 2 the
        letter itself, which is shown in the colour the game asks for."""
        r, g, b = (int(round(v * 15)) for v in edge)
        level = np.array([CLEAR, r | g << 4 | b << 8, INK])
        out = []
        for c in range(32, 127):
            a = np.asarray(glyphs[chr(c)])
            assert a.shape == (16, 8), chr(c)
            out.append(level[a])
        self.letters = np.stack(out)

    def write(self, path):
        body = b''
        head = 20

        def place(data):
            nonlocal body
            here = head + len(body)
            body += data + b'\0' * (-len(data) % 4)
            return here

        # The lists come first, so that all offsets from a record to its picture
        # are positive.
        plate_list = place(b'\0' * (32 * len(self.plates)))
        icon_list = place(b'\0' * (20 * len(self.icons)))
        plates = icons = b''
        for i, (name, w, h, add, tones, index) in enumerate(self.plates):
            own = plate_list + 32 * i
            tones_at = place(struct.pack('<256I', *tones)) - own
            plates += struct.pack('<16s2h3i', name.encode(), w, h, add, tones_at, place(index.tobytes()) - own)
        for i, (name, pixels) in enumerate(self.icons):
            icons += struct.pack('<16si', name.encode(), place(pixels.astype('<u2').tobytes()) - (icon_list + 20 * i))
        font = place(self.letters.astype('<u2').tobytes()) if self.letters is not None else 0
        with open(path, 'wb') as f:
            lists = plates + icons
            f.write(struct.pack('<5i', len(self.plates), plate_list, len(self.icons), icon_list, font) + lists + body[len(lists):])
        return head + len(body)
