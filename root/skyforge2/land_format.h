#ifndef LAND_FORMAT_H
#define LAND_FORMAT_H

/* data/land.dat: the land as it is before anybody has touched it, written by tools/world on the development
 * machine. Little endian; half words at even addresses, words at multiples of four; at_ fields are offsets from
 * the beginning of the file. The maps are packed block by block (32 x 32 cells, in the order of LAND_AT), so
 * that several processes can unpack them side by side (land_load.c); all the rest is used where it lies. */

#define LAND_MAGIC 0x32444E4C        /* "LND2" */
#define LAND_VERSION 2
#define LAND_BLOCKS 4096             /* 64 x 64 */

struct LandHeader {
  int magic;
  int version;
  int bytes;
  int sea;                           /* the sea's level in the morning, 1/32 m */
  int at_blocks;                     /* LAND_BLOCKS words: where each block's packed maps begin */
  int nimage;                        /* pictures of stamps */
  int at_images;
  int nstamp;
  int at_stamps;                     /* sorted by the block (128 m) in which their middle lies */
  int at_stamp_index;                /* LAND_BLOCKS + 1 words: the first stamp of each block */
  int at_colours;                    /* 256 words 0xSSRRGGBB: the colours of stamps; SS 255: shines like a lamp */
  int nthing;
  int at_things;
  int nname;
  int at_names;                      /* words: offsets of zero-ended strings */
  int nplace;
  int at_places;
  int sum;                           /* of all other words, for tests */
};

/* A small form of the land: cells of 1 m, row by row from its south-west corner. Three bytes a cell in three planes:
 * height over the ground in 1/4 m (255: nothing here), colour, and what its walls look like. */
struct StampImage {
  short wide;                        /* metres, at most 128 */
  short deep;
  int at_heights;
  int at_colours;
  int at_walls;                      /* WALL_* in the low, a shade in the high four bits */
};
#define WALL_PLAIN 0
#define WALL_COURSES 1               /* layers of stone or sand */
#define WALL_WINDOWS 2               /* a row of small windows for every 3 m; some lit in the evening */
#define WALL_SHOPS 3                 /* the same with doors and awnings at the bottom */
#define WALL_PLANKS 4
#define WALL_SHELL 5                 /* ribs */
#define WALL_DRIPS 6                 /* as if it had run down and set */
#define WALL_LETTERS 7               /* nothing: lies flat */

/* A stamp in its place. */
struct Stamp {
  short x;                           /* metres: its south-west corner once it has been turned */
  short y;
  short image;
  unsigned char turn;                /* quarters to the left */
  unsigned char flags;               /* STAMP_* */
};
#define STAMP_LEVEL 1                /* stands on the height of the land in its middle, not on each cell's own */

/* Whatever the game has to know of a place: flags, springs, villages, giants (thing.h: THING_*). */
struct LandThing {
  short kind;
  short name;                        /* of the names, or -1 */
  int x;                             /* 16.16 m */
  int y;
  int z;                             /* over the ground, or over the datum if flag THING_ABSOLUTE */
  short yaw;
  short flags;
  short p[6];
};

/* A region or place with a name that is shown when one comes there. */
struct LandPlace {
  short name;
  short region;                      /* REGION_* */
  short x;                           /* metres */
  short y;
  short reach;
  short size;                        /* 0: only on the map .. 2: a region */
};

#endif
