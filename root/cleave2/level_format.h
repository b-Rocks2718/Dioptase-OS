#ifndef CLEAVE_LEVEL_FORMAT_H
#define CLEAVE_LEVEL_FORMAT_H

/* The binary file of a region (data/<name>.lvl), written by tools/mklevel.c on
 * the development machine and used in place by the game. Everything except the
 * byte and half word arrays is a little-endian 32 bit int, so both compilers
 * agree on the layout without any packing rules.
 *
 * World axes: x east, y north, z up. A region is a grid of 1 metre cells; every
 * empty cell belongs to exactly one axis-aligned box, and boxes that touch are
 * joined by openings. A direction is 0..5 = +x -x +y -y +z -z, and surf[d] of a
 * box is the wall that lies on that side of it (its normal points the other
 * way, into the box).
 *
 * Members marked (*) are numbers or byte offsets in the file, and the game
 * turns them into addresses when it loads one; see level.c. */

#define LEVEL_MAGIC 0x324C4C43       /* "CLL2" */
#define LEVEL_VERSION 3

/* Walls have a density d of -1 to 2: 32 << d texels to the metre in the finest
 * level of the atlas. There is a sample of light every 8 texels. */
#define DENS_MIN -1
#define DENS_MAX 2
#define TEXELS_PER_M(d) ((32 << ((d) + 1)) >> 1)
#define LUXELS_PER_M(d) ((4 << ((d) + 1)) >> 1)
#define ATLAS_COLS 512               /* texels per atlas row; one row is 1 KiB */
#define ATLAS_ROWS_MAX 6400          /* what a slot has memory for (surf.h) */

/* Cell classes. Boxes never mix classes, so entering a box tells the renderer
 * and the physics what fills it. */
#define CELL_AIR 0
#define CELL_GLASS 1                 /* solid, but light, sight and shots pass */
#define CELL_BARS 2                  /* the same, and does not tint what is behind it */

/* What a wall tile is made of: the region brings a table of its own. */
#define MAX_MATS 40
#define MAT_NONE 0                   /* an opening, or outside the region */

/* kind */
#define MATK_WALL 0
#define MATK_VOID 1                  /* the bottom of a pit */
#define MATK_SKY 2                   /* a window to the painted sky */
#define MATK_MIRROR 3

/* What a kind of wall looks like and what can be done with it. */
struct LevelMat {
  int tex;                           /* picture in data/walls.dat */
  int dens;                          /* density of a wall that shows it texel by texel */
  int kind;                          /* MATK_* */
  int cut;                           /* 0, or 8 + the class of the ends that open in it */
  int self;                          /* 0, or 1..255: shines like this, whatever the light */
  int spare;
};

/* The beginning of a region's file: its size, how many there are of everything,
 * and where in the file. */
struct LevelHeader {
  int magic;
  int version;
  int bytes;                         /* size of the whole file */
  int nx;
  int ny;
  int nz;
  int nbox;
  int nopen;
  int nsurf;
  int nent;
  int ndecal;
  int nlink;
  int nprobe;
  int off_cells;                     /* half words: box number + 1 of each cell, 0 solid; [z][y][x] */
  int off_probe_at;                  /* half words: number of each cell's probe */
  int off_boxes;
  int off_opens;
  int off_surfs;
  int off_tiles;                     /* bytes: material of each wall tile */
  int off_light;                     /* bytes: r, g, b per luxel corner */
  int off_probes;                    /* bytes: ambient cube, 6 x (r, g, b) each */
  int off_probes2;                   /* the same with the second set of lamps, or 0 */
  int off_ents;
  int off_decals;
  int off_links;
  int atlas_rows;                    /* rows of the finest atlas level */
  int plumb;                         /* direction that is up for everybody, or -1: each has their own */
  int lit;                           /* signal that switches the second set of lamps on, or 0 */
  int sky;                           /* painted sky, 1 + number of the file, or 0 */
  int sky_axis;                      /* direction 0..5 about which it turns, */
  int sky_speed;                     /* by so many 1/256 of 1/65536 turns a tick */
  int style;                         /* what its machines look like: REALM_* of regions.h */
  int spare[4];
  int title[8];                      /* zero-padded ASCII */
  struct LevelMat mat[MAX_MATS];
};

/* A box of open space. Rooms are made of them; they do not overlap. */
struct LevelBox {
  int lo[3];                         /* cells, hi exclusive; x from the slot's edge once loaded */
  int hi[3];
  int cls;                           /* CELL_* */
  int nopen;                         /* its openings, consecutive */
  int open0;                         /* (*) */
  int surf[6];                       /* (*) wall on each side; -1, then 0, where all of it is open */
  int id;                            /* its number in the region */
  int slot;                          /* filled in by the game */
  int links;                         /* the same: sight links in its walls, a chain, see render.h */
};

/* Where two boxes touch: one looks and walks through it from one into the
 * other. */
struct LevelOpening {
  int dir;                           /* side of the owning box it is in */
  int to;                            /* (*) box on the other side */
  int lo[3];                         /* rectangle in cells; lo == hi along dir's axis */
  int hi[3];
};

/* The wall on one side of a box, or the part of it that is not open, with its
 * picture in the atlas. */
struct LevelSurface {
  int box;                           /* (*) */
  int dir;
  int b;                             /* texture axes: u runs along b, v along c */
  int c;
  int b0;                            /* rectangle in cells */
  int c0;
  int w;
  int h;
  int dens;
  int col;                           /* texel of its low corner in the atlas */
  int row;
  int tcol;                          /* the same with u and v exchanged, or -1 */
  int trow;
  int tiles;                         /* (*) its first tile, rows of w */
  int light;                         /* (*) its first luxel, rows of w * LUXELS_PER_M + 1 */
  int light2;                        /* (*) with the second set of lamps, or 0 if that is the same */
};

/* One thing of the game. The meaning of size, p and so on depends on type. */
#define ENT_PARAMS 8
struct LevelEntity {
  int type;                          /* ENT_* */
  int id;                            /* the signal this object drives, 0 for none */
  int in[4];                         /* signals it listens to; negative means inverted */
  int pos[3];                        /* Q16 metres */
  int size[3];                       /* Q16 metres */
  int dir;
  int up;                            /* direction that is up for it, 4 as a rule */
  int scale;                         /* exponent of its size: -2 a quarter .. 2 four times */
  int event;                         /* story event raised when it triggers */
  int p[ENT_PARAMS];
};

/* A picture painted on a wall before it is lit. */
struct LevelDecal {
  int surf;                          /* (*) */
  int b;                             /* texel position of its middle on the surface */
  int c;
  int pic;                           /* index into the decal sheet */
  int flip;                          /* mirrored walls need the picture turned round */
  int signal;                        /* its value is added to pic: 0 off, 1 on, or a count */
  int rot;                           /* quarter turns */
  int scale;                         /* texels per texel of the picture */
  int ink;                           /* replaces the picture's colours, 0 to keep them */
  int when;                          /* 1: it is there only while its signal is on */
};
#define MAX_DECALS 2000

/* A window to the sky or a mirror: a rectangle on side dir of a box. */
struct LevelLink {
  int kind;                          /* MATK_SKY or MATK_MIRROR */
  int box;
  int dir;
  int lo[3];                         /* cells, as in struct LevelOpening */
  int hi[3];
  int to;                            /* box of the painted sky */
  int veil;                          /* sixteenths of the light a mirror keeps */
};

#define ENT_NONE 0
#define ENT_START 1                  /* p0 yaw in degrees */
#define ENT_DONE 2                   /* reaching it solves the region; p0: by its signals; p1: nothing shows */
#define ENT_DOOR 3
#define ENT_PLATE 4                  /* pressed by whatever is at least its size; up: the way it faces */
#define ENT_PEDESTAL 5               /* p0 ticks it stays on */
#define ENT_BOX 6                    /* p0: 1 bends beams; p1 yaw; p2: waits for its signal; p3: 1 + the word on it */
#define ENT_FLUSH 7                  /* p0: nobody passes while there are two of them; p1: people keep their ends */
#define ENT_EMITTER 8
#define ENT_RECEIVER 9
#define ENT_BUS 10
#define ENT_LIFT 11                  /* p0..2 the other stop, p3 speed, p4 rest: runs back and forth */
#define ENT_PAD 12                   /* p0..2 where it throws, p3 ticks of flight */
#define ENT_TRIGGER 14               /* p0: 1 stays on; p1: 1 is for a call, not for people */
#define ENT_CLEFT 15                 /* gives an end of the player's: p0 which, p1 top, p2 may be moved */
#define ENT_TOOL 16
#define ENT_PROP 17                  /* p0 model; p6: 1 there only while it is driven, or 1 + the signal while which
                                        it is there; p7: solid */
#define ENT_LOGIC 19                 /* p0 kind, p1..3 its times, p4 a bit it keeps: see world.c */
#define ENT_PAIR 20                  /* one end of a passage that belongs to the building: p0 its number, the same for both; p1: 1 has no frame */
#define ENT_GATE 21                  /* a passage to another region: p0 number, p1 the region, p2 the number there */
#define ENT_PLUMB 22                 /* while on, `up` is up in its space */
#define ENT_STILL 23                 /* source of still light */
#define ENT_FORK 24
#define ENT_JOIN 25                  /* p0: 0 where one waits, 1 where the other leaves, who may not be larger
                                        than its scale; p1: 1 where somebody leaves who is alone */
#define ENT_BENCH 26                 /* for those of its size; its signal is on once somebody has sat through all
                                        its events, or with p5 as long as somebody sits there; p6: 1 nothing to
                                        see, there is a chair already; p2: whoever sits there looks so many degrees
                                        further to the left than it faces */
#define ENT_MOTES 27                 /* p0 how many, p1 kind: specks in the air of a space */
#define ENT_SOUL 28                  /* the light of a thread; p6 as with props */
#define ENT_CALL 29                  /* a light that flies straight on, p3 its speed */
#define ENT_KEEP 30                  /* a prop somebody can take along, once and for all */
#define ENT_PANEL 31                 /* raises its event every time somebody uses it; nothing to see */
#define ENT_HUSH 32                  /* while it is on nothing in the region has any weight. With p3 a
                                        draught of so many metres a second blows to p0..2, and
                                        whoever does nothing is carried there, turned with `up` up
                                        and towards the place where the hush is */

#endif
