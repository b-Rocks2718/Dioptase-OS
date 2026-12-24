#ifndef FIREDAMP_NUM_H
#define FIREDAMP_NUM_H

/* Arithmetic for a machine without floating point. Places and speeds are in
 * 1/256 of a cell, directions are vectors of length 256, angles count 1024 to a
 * turn, clockwise on the screen from "right". */

#define TURN 1024

/* The smaller, the larger, without its sign, and kept between two limits. */
int num_min(int a, int b);
int num_max(int a, int b);
int num_abs(int a);
int num_clamp(int v, int lo, int hi);

/* How many bits of it are set. */
int num_bits(int bits);

/* Sine and cosine, 4096 for 1. num_init first. */
void num_init(void);
int num_sin(int angle);
int num_cos(int angle);

/* Square root, rounded down. */
int num_root(unsigned n);

/* Length of a vector whose parts are below 32768. */
int num_length(int x, int y);

/* The angle of a vector, 0 .. TURN - 1. */
int num_angle(int x, int y);

/* The difference b - a between two angles the short way, -TURN/2 .. TURN/2. */
int num_turn(int a, int b);

/* Move a value towards a goal by at most step. */
int num_toward(int v, int goal, int step);

/* A number for a text, which changes when a letter of it does: the 32-bit
 * FNV-1a of its bytes. data/voice.dat keeps it beside each recording of Marl's
 * advice, so that only the recording of exactly this text is ever said
 * (tools/sound/voice.py and tools/check.py reckon it the same way). */
int num_sum(char* text);

/* Random numbers for everything that is not the simulation of matter:
 * 0 .. n - 1, and -n .. n. */
extern unsigned num_seed;
int num_random(int n);
int num_spread(int n);

#endif
