#ifndef SPARK_H
#define SPARK_H
#include "frame.h"

/* Dust in the air, spray, sparks: what is seen and gone (spark.c). Nothing here ever changes the
 * course of the game, so it has a chance of its own. */

#define SPARK_PUFF 0                 /* a cloud: grows, thins, drifts with the wind */
#define SPARK_GRAIN 1                /* falls, is lit */
#define SPARK_LIGHT 2                /* shines, falls slowly, goes out */
#define SPARK_SPRAY 3                /* water: falls, white */
#define SPARK_FLOAT 4                /* shines and rises */
#define SPARK_BLOWN 5                /* a grain that the wind carries along the ground */
/* A new one: place and speed (a beat) in 16.16 m, how many beats, its size in units of 1/256 m, 0x0BGR. */
void spark_new(int x, int y, int z, int vx, int vy, int vz, int life, int size, int colour, int kind);
/* Many at once, thrown in all directions with speeds up to `fast` and rather upwards. */
void spark_burst(int x, int y, int z, int fast, int many, int life, int size, int colour, int kind);
void sparks_beat(void);
void sparks_draw(struct Frame* f);
void sparks_clear(void);
/* One below n, and one from -n to n, from the chance that only this uses. */
int spark_random(int n);
int spark_about(int n);

/* Helpers that everybody uses to fill a frame; they do nothing when a list is full. */
struct FigureDraw* figure_add(struct Frame* f, int fig, int pose, int x, int y, int z);
void glow_add(struct Frame* f, int x, int y, int z, int size, int colour, int kind);
struct Stroke* stroke_add(struct Frame* f, int* a, int* b, int size0, int size1, int colour, int kind);
/* Whether a place may be in the picture at all; how far it is from the eye goes to `far` (16.16 m) unless that is
 * NULL. `reach`: how large the thing is, 16.16 m. */
int in_sight(struct Frame* f, int x, int y, int z, int reach, int* far);
/* Turn a figure: axes from yaw, pitch and roll (positive: to the right). */
void figure_turn(struct FigureDraw* d, int yaw, int pitch, int roll);

#endif
