#ifndef FIREDAMP_SPARK_H
#define FIREDAMP_SPARK_H

/* Small things that fly: sparks, embers, dust, drops and splinters. Drops and
 * splinters carry a cell of the world with them and leave it where they land.
 * Places and speeds are in 1/256 cells (per tick). */

#define SPARKS 700
#define SPARK_EMBER 0                /* glows, is carried up by its own warmth, flickers */
#define SPARK_SPARK 1                /* glows, flies in an arc and bounces */
#define SPARK_DUST 2                 /* takes the light of the place, drifts, settles */
#define SPARK_GLINT 3                /* glows and hardly moves */
#define SPARK_CARRY 4                /* a cell on its way */
#define SPARK_FLAKE 5                /* like dust, but glows a little: spores, snow in the light */

/* Room for them; -1 if there is none. */
int spark_init(void);

/* Take all of them away, and forget what blasts have torn loose. */
void spark_clear(void);

/* One of them. A tone with SKIN_GLOWS shines (fire_tone); size is 1 to 3, with
 * SPARK_ADD its light is added instead of covering. */
#define SPARK_ADD 256
void spark_add(int kind, int x, int y, int vx, int vy, int life, unsigned tone, int size);

/* A cell thrown through the air. */
void spark_carry(int x, int y, int vx, int vy, int cell);

/* Several, in all directions, with speeds up to `speed` and an additional
 * velocity. */
void spark_burst(int kind, int x, int y, int count, int speed, int vx, int vy, int life, unsigned tone, int size);

/* Fire of a hue: count sparks of several temperatures. */
void spark_fire(int kind, int x, int y, int count, int speed, int vx, int vy, int hue);

/* Clouds of steam, smoke and dust that have a body and take light from one side, for what is
 * larger than a few flecks: each swells to `size` (1/256 cells across, about), drifts, and
 * falls apart in the last half of its life. colour is one of skin.h. If there are too many the
 * oldest one goes. spark_blast is what one sees of a blast of r cells: a ball of fire, and
 * then smoke; spark_smoke only that. */
#define SPARK_CLOUDS 96
void spark_cloud(int x, int y, int vx, int vy, int size, int life, int colour);
void spark_smoke(int x, int y, int r);
void spark_blast(int x, int y, int r, int hue);

/* What blasts have torn loose since the last call starts to fly. */
void spark_debris(void);

/* They fly, once a tick, and what they carry lands. Then they are put into the scene: the
 * clouds before all that is alive, so that nobody is lost in one, the rest at the end. */
void spark_tick(void);
void spark_draw_clouds(void);
void spark_draw(void);

#endif
