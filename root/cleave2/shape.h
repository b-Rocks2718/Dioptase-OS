#ifndef CLEAVE_SHAPE_H
#define CLEAVE_SHAPE_H
#include "models.h"

/* Shapes made of blocks, put together one at a time and drawn wherever they can
 * be seen: also on both sides of a passage they stick into. */

#define CM(x) ((x) * 65536 / 100)

/* One block, in the axes and the measure of its group. Skins are for the sides
 * +x -x +y -y +z -z, see models.h. */
struct Part {
  int lo[3];
  int hi[3];
  int skin[6];
};

/* A shape of many parts can have a second set of a few for views that are
 * further away than 10 of its metres, where it is less than 28 pixels high, and
 * a third for those further than 24, where it is less than 12; and details for
 * those nearer than 4. */
#define DETAIL_ALL 0
#define DETAIL_NEAR 1
#define DETAIL_FAR 2
#define DETAIL_TINY 3
#define DETAIL_CLOSE 4

/* Begin a new shape, a new group of blocks that move as one, and add a block to
 * that. shape_detail says for which views the groups after it are. */
void shape_new(void);
void shape_detail(int detail);
void shape_group(struct Place* at);
struct Part* shape_part(int x0, int y0, int z0, int x1, int y1, int z1, int skin);

/* Write a number in the plane x = 0 of the current group, to be read from +x with
 * z up and y to the right, its middle at the origin: each of its pixels is a
 * block of `unit` and `deep` thick. -1, or up to three digits. */
void shape_number(int number, int unit, int deep, int skin);

/* Draw it in every view that may see some of lo..hi of the world. It reaches at
 * most `more` beyond that. light is what falls on it from the six directions.
 * size is that of the whole, for judging what is far. Distances are measured to
 * the point `mid`, or to the nearest side if that is 0; views from within 0.35
 * of its metres of `eyes`, unless that is 0, are left out: nobody sees the
 * inside of their own head. */
void shape_draw(int* lo, int* hi, int more, int light[][3], int size, int* mid, int* eyes);

/* From now on shape_draw and shape_shadow leave out all views but these (bits;
 * -1 for all). The player's own is view 0. */
void shape_only(int views);

/* Draw it only on this side of passages, for what ends where they are; and only
 * in the player's own view. */
void shape_draw_plain(int* lo, int* hi, int more, int light[][3]);
void shape_draw_first(int* lo, int* hi, int more, int light[][3]);

/* The soft shadow of something with its lowest point at foot, on whatever floor
 * is below. half is how far it reaches to every side at size 0. */
void shape_shadow(int* foot, int up, int size, int half);

/* A ball of light around a point: soft, in a colour (0x0BGR) of which it keeps
 * less and less towards its edge at `radius`. */
void shape_halo(int* pos, int radius, int color);

/* How far a view is from a place, along the axis where that is most. */
int view_distance(int view, int* at);

#endif
