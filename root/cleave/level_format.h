#ifndef CLEAVE_LEVEL_FORMAT_H
#define CLEAVE_LEVEL_FORMAT_H

/* The binary chamber file (data/<name>.lvl), written by tools/mklevel.c on the
 * development machine and used in place by the game. Everything except the
 * four byte arrays is a little-endian 32 bit int, so both compilers agree on
 * the layout without any packing rules.
 *
 * World axes: x east, y north, z up. A chamber is a grid of 1 metre cells;
 * every empty cell belongs to exactly one axis-aligned box, and boxes that
 * touch are joined by openings. A direction is 0..5 = +x -x +y -y +z -z, and
 * surf[d] of a box is the wall that lies on that side of it (its normal points
 * the other way, into the box). */

#define LEVEL_MAGIC 0x564C4C43   /* "CLLV" */
#define LEVEL_VERSION 8

#define TEXELS_PER_M 32          /* lit wall textures, finest level */
#define LUXELS_PER_M 4           /* baked light samples */
#define ATLAS_COLS 512           /* texels per atlas row; one row is 1 KiB */

/* Cell classes. Boxes never mix classes, so entering a box tells the renderer
 * and the physics what fills it. */
#define CELL_AIR 0
#define CELL_GLASS 1             /* solid, but light and sight pass */

/* What a wall tile is made of. MAT_CERAMIC is the only one a cleft opens on. */
#define MAT_NONE 0               /* an opening, or outside the chamber */
#define MAT_CERAMIC 1
#define MAT_BASALT 2
#define MAT_STEEL 3
#define MAT_LAMP 4
#define MAT_CRYSTAL 5
#define MAT_VOID 6
#define MAT_HAZARD 7
#define MAT_FLOOR 8              /* light floor tile; takes clefts */
#define MAT_AMBER 9              /* warm lamp */
#define MAT_GRATE 10
#define MAT_PIPES 11
#define MAT_COUNT 12

struct LevelHeader {
  int magic;
  int version;
  int bytes;                     /* size of the whole file */
  int nx;
  int ny;
  int nz;
  int nbox;
  int nopen;
  int nsurf;
  int nent;
  int ndecal;
  int off_cells;                 /* bytes: box index + 1 of each cell, 0 solid; [z][y][x] */
  int off_boxes;
  int off_opens;
  int off_surfs;
  int off_tiles;                 /* bytes: material of each wall tile */
  int off_light;                 /* bytes: r, g, b per luxel corner */
  int off_probes;                /* bytes: ambient cube, 6 x (r, g, b) per empty cell */
  int off_ents;
  int off_decals;
  int atlas_rows;                /* rows of the finest atlas level */
  int spare[3];
  int title[8];                  /* zero-padded ASCII */
};

struct LevelBox {
  int lo[3];                 /* cell coordinates, hi exclusive */
  int hi[3];
  int cls;                       /* CELL_* */
  int nopen;                 /* its openings, consecutive */
  int open0;
  int surf[6];                   /* surface on each side, -1 where all of it is open */
  int spare;
};

struct LevelOpening {
  int dir;                       /* side of the owning box it is in */
  int to;                        /* box on the other side */
  int lo[3];                 /* rectangle in cells; lo == hi along dir's axis */
  int hi[3];
};

struct LevelSurface {
  int box;
  int dir;
  int b;                 /* texture axes: u runs along b, v along c */
  int c;
  int b0;                 /* rectangle in cells */
  int c0;
  int w;
  int h;
  int col;                 /* texel of its low corner in the atlas */
  int row;
  int tcol;                 /* the same with u and v exchanged, or -1 */
  int trow;
  int tiles;                     /* index of its first tile, rows of w */
  int light;                     /* byte offset of its first luxel, rows of w*4+1 */
  int spare[2];
};

/* One game object. The meaning of size, p and line depends on type. */
struct LevelEntity {
  int type;                      /* ENT_* */
  int id;                        /* the signal this object drives, 0 for none */
  int in[4];                     /* signals it listens to; negative means inverted */
  int pos[3];                    /* Q16 metres */
  int size[3];                   /* Q16 metres */
  int dir;
  int event;                     /* story event raised when it triggers */
  int p[6];
};

/* A picture painted on a wall before it is lit. */
struct LevelDecal {
  int surf;
  int b;                 /* texel position of its low corner on the surface */
  int c;
  int pic;                       /* index into the decal sheet */
  int flip;                      /* mirrored walls need the picture turned round */
  int signal;                    /* its value is added to pic: 0 off, 1 on, or a count */
  int rot;                       /* quarter turns */
  int scale;                     /* texels per texel of the picture */
  int ink;                       /* replaces the picture's colours, 0 to keep them */
  int spare;
};
#define MAX_DECALS 1024

#define ENT_NONE 0
#define ENT_START 1
#define ENT_EXIT 2
#define ENT_DOOR 3
#define ENT_BUTTON 4
#define ENT_PEDESTAL 5
#define ENT_BOX 6
#define ENT_FLUSH 7
#define ENT_EMITTER 8
#define ENT_RECEIVER 9
#define ENT_BUS 10
#define ENT_LIFT 11
#define ENT_PAD 12
#define ENT_TRIGGER 14
#define ENT_CLEFT 15
#define ENT_TOOL 16
#define ENT_PROP 17
#define ENT_GATE 19

#endif
