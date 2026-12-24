#!/usr/bin/env python3
"""Make data/noise: 64 x 64 values 0..15 in which every threshold is spread as
evenly as possible (void and cluster), for rounding colours without a pattern
that the eye can find."""
import sys
import numpy as np

N, SIGMA = 64, 1.6


def main(out):
    rng = np.random.default_rng(5)
    y, x = np.mgrid[0:N, 0:N]
    dx, dy = np.minimum(x, N - x), np.minimum(y, N - y)
    bump = np.exp(-(dx * dx + dy * dy) / (2 * SIGMA * SIGMA))

    def shifted(p):
        return np.roll(np.roll(bump, p // N, 0), p % N, 1)

    first = N * N // 10
    on = np.zeros(N * N, bool)
    on[rng.choice(N * N, first, replace=False)] = True
    energy = sum(shifted(p) for p in np.flatnonzero(on)).ravel()
    while True:
        tight = np.argmax(np.where(on, energy, -1))
        on[tight] = False
        energy -= shifted(tight).ravel()
        void = np.argmin(np.where(on, 1e9, energy))
        on[void] = True
        energy += shifted(void).ravel()
        if void == tight:
            break
    rank = np.zeros(N * N, int)
    a, e = on.copy(), energy.copy()
    for r in range(first - 1, -1, -1):
        p = np.argmax(np.where(a, e, -1))
        a[p] = False
        e -= shifted(p).ravel()
        rank[p] = r
    a, e = on.copy(), energy.copy()
    for r in range(first, N * N):
        p = np.argmin(np.where(a, 1e9, e))
        a[p] = True
        e += shifted(p).ravel()
        rank[p] = r
    (rank * 16 // (N * N)).astype(np.uint8).tofile(out)


main(sys.argv[1])
