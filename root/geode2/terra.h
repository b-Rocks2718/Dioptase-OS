#ifndef TERRA_H
#define TERRA_H

/* The land of the sandbox. Everything is a pure function of the seed and the place: a tile
 * comes out the same at any time, whoever makes it and whatever stands around it. World
 * coordinates throughout. */

#define TERRA_SEA 48                 /* the first air over the sea */
#define TERRA_ROWS 5                 /* of a tile, made at a time */

/* In every process, before anything else: which land it is. */
void terra_begin(int realm, unsigned seed);
/* Rows [row, row + TERRA_ROWS) of a tile: ground, rock, ores, water, caves. */
void terra_rows(int tx, int tz, int row);
/* The same in pieces half as long, 0 .. TERRA_PARTS - 1. */
#define TERRA_PARTS 12
void terra_part(int tx, int tz, int part);
/* What grows and stands there, clipped to the tile. After all its rows. */
void terra_grow(int tx, int tz);
/* The same in pieces, 0 .. TERRA_GROWS - 1, one after the other; it does not matter which
 * process does which. */
#define TERRA_GROWS 9
void terra_grow_piece(int tx, int tz, int piece);
/* The first air over the ground, without caves and trees. */
int terra_height(int X, int Z);
/* The Edge: the stone in the middle of its disc, on the first air over it; the lamp on the i-th of
 * the eight pillars round it; and the middle of the i-th torn piece, with the first air there. */
#define EDGE_X 0
#define EDGE_Y 64
#define EDGE_Z 84
void edge_light(int i, int* X, int* y, int* Z);
void edge_piece(int i, int* X, int* y, int* Z);
int terra_biome(int X, int Z);       /* BIOME_* */
/* About how high the land is there with all that grows on it, cheaply, for what is seen from
 * afar. */
int terra_far(int X, int Z);
/* Where a new game begins, and which way one looks (ANGLE_*). */
void terra_start(int* X, int* y, int* Z, int* yaw);
/* Where in the Hollow somebody comes out who is bound for (X, Z): on the nearest open floor, and y
 * stays 0; or, `high`, on the ledge of a pillar near there with a wide view to the south, and y is
 * the height of its ground. */
void terra_arrive(int* X, int* y, int* Z, int high);
/* The nearest place of a kind within so many blocks: 1, and it is in out[0..2]. */
int terra_nearest(int kind, int X, int Z, int most, int* out);
/* The geode of this realm that a place is in or right beside: its heart's colour (HEART_*), or -1;
 * out[0..2] is the place of the heart, out[3] the radius of the hollow ball, out[4] how high the
 * heart stands over the first air above the floor. */
int terra_geode(int X, int y, int Z, int* out);
/* The blocks of the ball whose heart stands at (X, Z), as the land has them, in the column
 * (x, z) from its middle: they go to col[y]; what does not belong to it stays as it is. The
 * heart and its pillar are left out. */
void terra_geode_column(int colour, int X, int Z, int x, int z, unsigned char* col);
/* What kind of place something stands in that people have left: PLACE_*, or -1. */
int terra_place_of(int X, int y, int Z);
#define PLACE_GEODE 0                /* + HEART_* */
#define PLACE_GATE 8
#define PLACE_TOWER 9
#define PLACE_TEMPLE 10
#define PLACE_HALL 11
#define PLACE_WORKSHOP 12
#define PLACE_WRECK 13
#define PLACE_CAMP 14
#define PLACE_SMALL 15               /* a wall, a well, a stone circle */

/* A tree for a sapling, of the same shapes as those of the land (`dice` chooses which): its blocks go to out[], a word
 * each, relative to the foot of the trunk: (dx + 32) | (dz + 32) << 6 | dy << 12 | type << 20.
 * Returns how many: at most `most`, and never more than 700. */
int terra_tree(int kind, unsigned dice, int* out, int most);
#define TREE_BROAD 0
#define TREE_PINE 1
#define TREE_PALE 2
#define TREE_AMBER 3
#define TREE_CAP 4

#define BIOME_MEADOW 0
#define BIOME_BROADWOOD 1
#define BIOME_PINEFELL 2
#define BIOME_WHITE_CROWN 3
#define BIOME_DUNES 4
#define BIOME_REDSTEPS 5
#define BIOME_CAPWOOD 6
#define BIOME_MIRE 7
#define BIOME_SHARDLANDS 8
#define BIOME_ASHLANDS 9
#define BIOME_BLOSSOM 10
#define BIOME_SHALLOWS 11
#define BIOME_DEEP 12
#define BIOME_BEACH 13
#define BIOME_GLOW_FOREST 16         /* the Hollow */
#define BIOME_EMBER_COAST 17
#define BIOME_BELL_CANYON 18
#define BIOME_BONE_PLAIN 19
#define BIOME_FROST_GROTTO 20
#define BIOME_OLD_CITY 21
#define BIOME_EDGE 24
#define BIOMES 25

#endif
