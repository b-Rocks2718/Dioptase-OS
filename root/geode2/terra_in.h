#ifndef TERRA_IN_H
#define TERRA_IN_H
#include "terra.h"

/* What the files of the land (terra*.c) share.
 *
 * The Surface is made of *lands*: cells some 340 blocks across with a crooked border, each with
 * a middle, a biome and dice of its own, so that a volcano has a place to stand and a desert one
 * direction for its waves. What is slow to work out (which lands, how far from the coast and from
 * a river) is known at *points*, one for 8 x 8 blocks, and goes evenly from one to the next.
 * Heights and what lies on top are worked out for a *quad* of 8 x 8 columns at a time. All three
 * are kept in small tables, each entry a pure function of the seed and its place, so that it does
 * not matter what has been asked for before. A pointer into them is good until somebody asks
 * for a place far away, which takes the entry: whoever calls more than arithmetic in between
 * keeps a copy or asks again. */

#define LAND_SIZE 340                /* blocks from one land to the next */
#define HOLLOW_LAND 230              /* and in the Hollow */
struct Land {
  int gx;                            /* which cell */
  int gz;
  int biome;
  int X;                             /* its middle */
  int Z;
  unsigned dice;
  int cos;                           /* the direction that belongs to it, 256 long */
  int sin;
  int full;                          /* the entry is in use */
};

#define POINT_LANDS 3
struct Point {
  int gx;                            /* X = gx * 8 */
  int gz;
  int coast;                         /* 16ths of a block to the sea, below 0 in it: only about right */
  int river;                         /* 16ths of a block to the middle of a river, signed */
  int far;                           /* height for what is seen from afar, 0: not known yet */
  int rough;                         /* the height of the ground, known when `far` is */
  int roof;                          /* the Hollow: that of its roof, too */
  short land_x[POINT_LANDS];         /* the lands that have a share in the place, the greatest */
  short land_z[POINT_LANDS];         /* first, and their shares, together 256 */
  short share[POINT_LANDS];
  short full;
};

#define QUAD_LANDS 5
struct Quad {
  int gx;
  int gz;
  int full;
  int coast;                         /* the least of its four corners, 16ths */
  int river;                         /* the same, without sign */
  int cleft;                         /* the noise that opens clefts, in its middle */
  int count;                         /* the lands that have a share in it */
  int land_x[QUAD_LANDS];
  int land_z[QUAD_LANDS];
  unsigned char high[64];            /* the first air over the ground, [x + z * 8] */
  unsigned char biome[64];
  unsigned char what[64];            /* ON_*: what lies on top */
  unsigned char roof[64];            /* the Hollow: the first rock over the air; not over `high` where it is all rock */
};
#define ON_SOIL 0                    /* what the biome has */
#define ON_SHORE 1                   /* sand by the sea */
#define ON_BANK 2                    /* beside a river */
#define ON_BED 3                     /* under water */
#define ON_PADDY 4                   /* a step of the terraces: water may stand on it, one deep */
#define ON_LAVA 5                    /* lava instead of the topmost block */
#define ON_GLACIER 6
#define ON_BARE 7                    /* rock */
#define ON_SPECK 8                   /* a second kind of ground, in patches */
#define ON_WALL 9                    /* a wall of the bell canyon */

/* ---- terra.c: dice and noise ---- */

extern unsigned terra_seed;
extern int terra_realm;              /* SB_* */
extern int sea_top;                  /* the first air over the sea of this realm: water, or lava */
/* A number that belongs to a place, all bits mixed. */
unsigned place_dice(int X, int Z, int salt);
/* Smooth noise, about -256 .. 256 and mostly within 130 of 0. u and v are 16.16 and may run
 * over: the noise goes round after 256 waves, without a seam. */
int noise_uv(int u, int v);
/* Noise with waves of so many blocks, in a grid that lies aslant so that nothing in the land
 * goes along the axes; the second is turned the other way. */
#define WAVE(size) (13107 / (size))
#define NOISE_A(X, Z, wave, salt) noise_uv(((X) * 4 + (Z) * 3) * (wave) + (salt) * 7340033, ((Z) * 4 - (X) * 3) * (wave) - (salt) * 5767169)
#define NOISE_B(X, Z, wave, salt) noise_uv(((X) * 3 - (Z) * 4) * (wave) + (salt) * 6291457, ((Z) * 3 + (X) * 4) * (wave) + (salt) * 8650753)
/* The same in space, for caves. */
int noise_space(int u, int v, int w);
/* 0 .. 256 in, an S from 0 to 256 out; outside of that it stays at the ends. */
int soft(int t);
/* Rounded down, also below 0. */
int floor_div(int a, int b);

/* ---- terra_map.c: heights, climate, lands ---- */

void map_begin(void);
struct Land* land_at(int gx, int gz);
struct Point* point_at(int gx, int gz);
struct Quad* quad_at(int gx, int gz);
/* The land with the greatest share in a place. */
struct Land* land_of(int X, int Z);
int map_height(int X, int Z);
int map_far(int X, int Z);
/* The height at the nearest point: cheaper than map_height where nothing near is known yet. */
int map_rough(int X, int Z);
void map_start(int* X, int* y, int* Z, int* yaw);

/* ---- terra_rock.c: what the ground is made of ---- */

void rock_begin(void);
#define TERRA_PART_WIDE 15
void rock_part(int tx, int tz, int part);

/* ---- terra_cave.c: what is hollow ---- */

void cave_begin(void);
/* Get ready for half of five rows of a tile, from X0, Z0 on, and carve one of their columns: h is its height, `lowest`
 * the least of its four neighbours'. */
void cave_rows(int X0, int Z0);
void cave_carve(unsigned char* col, int X, int Z, int h, int lowest, struct Quad* q);
/* Does a cave open to the day here, or so near that nothing should stand there? */
int cave_mouth(int X, int Z);
/* What lives in halls and grows on the floors of caves. After all rows of the tile. */
void cave_grow(int tx, int tz);
/* The hall of a cell of HALL_SIZE blocks. */
#define HALL_SIZE 132
struct Hall {
  int cx;
  int cz;
  int full;
  int there;
  int X;                             /* its middle, on the floor */
  int y;
  int Z;
  int wide;                          /* half of it, and how high the roof is over the floor */
  int high;
  int kind;                          /* HALL_* */
  int way;                           /* it has a way up to the day: how long that is, or 0 */
  int cos;                           /* and where it goes, 256ths */
  int sin;
  int mouth_X;                       /* where it comes out */
  int mouth_Z;
  unsigned dice;
};
#define HALL_DRIP 0
#define HALL_GLOW 1
#define HALL_ICE 2
#define HALL_EMBER 3
#define HALL_ROOTS 4
struct Hall* hall_at(int cx, int cz);

/* ---- terra_ore.c: ores, seams and geodes ---- */

void geode_begin(void);
void ore_grow(int tx, int tz);
/* The geode of a colour (HEART_*) in its cell of the world; its heart is at X, y, Z. */
#define GEODE_SIZE 700
struct Geode {
  int colour;
  int cx;
  int cz;
  int full;
  int X;
  int y;
  int Z;
  int r;
  unsigned dice;
};
struct Geode* geode_at(int colour, int cx, int cz);
int geode_nearest(int colour, int X, int Z, int most, int* out);
/* The colour of the geode a place is in, or -1. */
int geode_around(int X, int y, int Z);

/* ---- terra_draw.c: with what everything that stands on the ground is drawn ----
 *
 * It goes to a *canvas*: the tile that is being made, or a small box of its own. What lies
 * outside of it is left out, so that every tile draws its share of whatever reaches over its
 * border; everything must therefore be drawn in the same order by all of them. */

/* Draw into a tile from now on. */
void draw_on_tile(int tx, int tz);
/* Draw into a box around (0, 0) with level ground at y = 0, and tell what is in it. */
void draw_on_box(void);
int draw_list(int* out, int most);
/* Is any of the square within `reach` of a place on the canvas? */
int draws_near(int X, int Z, int reach);
/* The first air over the ground there, without what has been drawn; everywhere y after
 * draw_level(y), for what stands on something else, until draw_level(-1). */
int ground_at(int X, int Z);
void draw_level(int y);
/* Does water or lava stand there, or may it? */
int wet_at(int X, int Z);
/* A column of the canvas from y = 0 up, or NULL. */
unsigned char* draw_column(int X, int Z);
/* Leaves and such go only where there is air; wood goes through them, but not into rock. */
void draw_leaf(int X, int y, int Z, int type);
void draw_wood(int X, int y, int Z, int type);
void draw_run(int X, int Z, int y0, int y1, int type);
/* Only into rock, soil too: ores and seams. */
void draw_ore(int X, int y, int Z, int type);
/* Whatever is there. */
void draw_set(int X, int y, int Z, int type);
/* A lump `r` blocks wide to each side and `up` high, flatter below, with a rough rim. */
void draw_clump(int X, int y, int Z, int r, int up, int down, int type);
/* A straight line of blocks. */
void draw_limb(int X, int y, int Z, int to_X, int to_y, int to_Z, int type);
/* A level disc; what is a little over r is in it too. */
void draw_disc(int X, int y, int Z, int r, int type);
/* A stem over the ground, `wide` blocks to a side (1 .. 3), down to the ground in each column. */
void draw_trunk(int X, int y, int Z, int high, int wide, int type);
/* The dice of what is being drawn: set them, and throw 0 .. n - 1. */
void roll_from(unsigned dice);
int roll(int n);

/* ---- terra_tree.c: the shapes of trees and other tall things ---- */

/* One of a kind with its foot at a place. The dice come from roll(). */
void tree_broad(int X, int y, int Z, int size, int leaf);          /* size 0 .. 2 */
void tree_pine(int X, int y, int Z, int size);
void tree_pale(int X, int y, int Z, int size);
void tree_amber(int X, int y, int Z, int size);
void tree_cap(int X, int y, int Z, int size);
void tree_willow(int X, int y, int Z);
void tree_dead(int X, int y, int Z, int high, int type);
void tree_palm(int X, int y, int Z);
void tree_fallen(int X, int y, int Z, int type);
void rock_boulder(int X, int y, int Z, int r, int type);
void rock_spike(int X, int y, int Z, int high, int r, int lean, int type, int foot);

/* ---- terra_grow.c: where what grows ---- */

void grow_begin(void);
/* Does the foot of a tree or a rock stand within `room` blocks? */
int tree_near(int X, int Z, int room);
void tree_grow(int tx, int tz, int piece);

/* ---- terra_site.c: what people have left ---- */

void site_begin(void);
void site_grow(int X0, int Z0);
/* Is there a building within `room` blocks, so that no tree should stand there? */
int site_stands(int X, int Z, int room);
/* PLACE_* of the site around a place, or -1. */
int site_place(int X, int y, int Z);
int site_nearest(int kind, int X, int Z, int most, int* out);

/* ---- terra_drift.c: rocks in the air ---- */

void drift_grow(int X0, int Z0);

/* ---- terra_hollow.c: the Hollow. It fills in the same points and quads, so that everything that
 * stands on the ground finds it by the same functions ---- */

/* A pillar from floor to roof. */
struct Pillar {
  int cx;
  int cz;
  int full;
  int there;
  int X;
  int Z;
  int r;                             /* at its waist */
  int y;                             /* the floor around it, without it */
  int turn;                          /* which way its ledge winds up, 1 or -1; 0: it has none */
  int phase;
  int colour;                        /* HEART_* of the geode in it, or -1 */
  unsigned dice;
};
#define PILLAR_NET 88                /* one at most in a square so wide */
#define LEDGE_RISE 16                /* blocks for each turn */
struct Pillar* pillar_at(int cx, int cz);
/* Those that reach, with `reach` blocks around their waist, into a rectangle: copies. */
int pillars_near(int X0, int Z0, int X1, int Z1, int reach, struct Pillar* out, int most);
/* The height that the k-th turn of its ledge has in the direction of a place. */
int pillar_ledge(struct Pillar* p, int X, int Z, int k);
void hollow_begin(void);
int hollow_biome(int gx, int gz);
/* The height of the floor at a point, without pillars. */
int hollow_rough(struct Point* p);
/* About what is there: the floor, the roof << 8, the land (0: BIOME_GLOW_FOREST ..) << 16. */
int hollow_far(int X, int Z);
void hollow_quad(struct Quad* q);
void hollow_part(int tx, int tz, int part);
/* Does a pillar stand within `room` blocks? */
int hollow_pillar(int X, int Z, int room);

/* ---- terra_deep.c: what grows, hangs and stands in the Hollow ---- */

void deep_begin(void);
void deep_grow(int tx, int tz, int piece);
int giant_at(int cx, int cz, int* X, int* Z);

/* Two of its things that stand elsewhere, too: a tree of the glow forest, size 0 .. 2, and a bell
 * that hangs down from y and is `r` wide to each side. */
void tree_glow(int X, int y, int Z, int size, int leaf);
void bell_body(int X, int y, int Z, int r);

/* ---- terra_edge.c: the Edge ---- */

void edge_begin(void);
void edge_quad(struct Quad* q);
void edge_part(int tx, int tz, int part);
void edge_grow(int tx, int tz, int piece);
int edge_kind(int i);

/* ---- terra_city.c: the old city ---- */

void city_begin(void);
void city_grow(int X0, int Z0);
/* Does one stand in a house of it? */
int city_place(int X, int Z);

#endif
