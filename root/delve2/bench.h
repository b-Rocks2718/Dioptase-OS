#ifndef BENCH_H
#define BENCH_H

/* How fast the renderer is: `delve2 bench REGION X Y Z [REGION X Y Z ...]` (metres, whole
 * numbers) turns round once at each place, with three moving lights and some figures, and
 * leaves pictures a second in /delve2/bench.txt and on the screen. */
int bench_run(int argc, char** argv);

/* Compare the guest renderer against its C definition, one band at a time.
 * delve2 selftest REGION N leaves the result in /delve2/bench.txt. */
int bench_selftest(int argc, char** argv);

#endif
