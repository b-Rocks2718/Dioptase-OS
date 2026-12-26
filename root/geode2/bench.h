#ifndef BENCH_H
#define BENCH_H

/* Show the supplied loading times, then FPS and jiffies per picture at
 * six lit sampler stops. Load Underwood and compare its lamp marks in
 * darkness (left) and full daylight (right), leaving that world loaded. */
void bench(int* numbers, int count);

/* Compare both renderers on a loaded world with the workers stopped. */
int bench_selftest(char* count);

#endif
