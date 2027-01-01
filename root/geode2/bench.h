#ifndef BENCH_H
#define BENCH_H

/* Show the supplied loading times, then FPS and jiffies per picture at
 * six lit sampler stops. Load Underwood and compare its lamp marks in
 * darkness (left) and full daylight (right), leaving that world loaded. */
void bench(int* numbers, int count);

/* Load a piece of the sandbox's land instead of a world, by day: there the tiles lie in a ring,
 * and rays go round. 0, or -1. */
int bench_land(int seed);

/* Compare both renderers on a loaded world with the workers stopped. */
int bench_selftest(char* count);

#endif
