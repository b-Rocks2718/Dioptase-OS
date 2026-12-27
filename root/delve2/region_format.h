#ifndef REGION_FORMAT_H
#define REGION_FORMAT_H

/* The binary file of a region, data/NAME.rgn: written by tools/mkregion on the
 * development machine, mapped by the game and used where it lies. Everything is
 * little endian, half words lie at even addresses and words at multiples of four,
 * so both compilers agree about the layout without packing rules.
 *
 * Axes: x east, y north, z up. A length is a whole number of units, UNITS_PER_M to
 * the metre; a region lies within REGION_REACH units of its origin on every axis, so
 * a coordinate fits a half word. Normals and other directions are 2.14. A plane is
 * the points p with n * p = d, where d has the units of that product (2^-14 units), so
 * nothing is rounded twice.
 *
 * A region is cut into zones: rooms, halls, caves, joined by portals. Portals are the
 * openings of doors and other narrow places, given by whoever builds the region; a
 * zone is what is connected without crossing one. A zone has a tree of planes of its
 * own (nodes), and its walls hang in it, so that they can be drawn from front to back
 * without looking at any pixel twice.
 *
 * What does not belong to the great shape (mouldings, rubble, furniture, columns with
 * many sides) and what moves (doors, lifts, pillars) are pieces: loose groups of the
 * same kind of faces, drawn after the zone with a comparison of depth. */

#define REGION_MAGIC 0x32564C44      /* "DLV2" */
#define REGION_VERSION 1
#define UNITS_PER_M 256
#define REGION_REACH 32000

#define NONE -1

/* Header at byte zero of a region file: lump counts, byte offsets, open-space bounds, and grid origin. */
struct RegionHeader {
  int magic;
  int version;
  int bytes;                         /* of the whole file */
  int nplane;
  int nvert;
  int nindex;
  int nmap;
  int nface;
  int nnode;
  int nzone;
  int nportal;
  int npiece;
  int nluxel;
  int nsolid;
  int nside;
  int ngrid;                         /* half words in the lists of the grid */
  int nlight;
  int nthing;
  int nnav;
  int nlink;
  int nname;                         /* bytes of names */
  int ntex;                          /* textures it uses */
  int at_planes;                     /* offsets in bytes from the start of the file */
  int at_verts;
  int at_index;                      /* unsigned half words: corners of faces */
  int at_maps;
  int at_faces;
  int at_nodes;
  int at_zones;
  int at_portals;
  int at_pieces;
  int at_luxels;                     /* words */
  int at_solids;
  int at_sides;
  int at_cells;                      /* grid_nx * grid_ny + 1 words */
  int at_grid;
  int at_lights;
  int at_things;
  int at_nav;
  int at_links;
  int at_names;                      /* zero-ended strings, one after the other */
  int at_tex;                        /* words: for each texture the offset of its name */
  int lo[3];                         /* bounds of all open space */
  int hi[3];
  int grid_x;                        /* corner of the grid of solids */
  int grid_y;
  int grid_nx;                       /* its cells, GRID_UNITS wide */
  int grid_ny;
  int spare[8];
};

/* Half-space plane n * p = d, with unit normal in 2.14 and d scaled by 2^14 units. */
struct Plane {
  short nx;                          /* 2.14, of length one */
  short ny;
  short nz;
  short axis;                        /* 0, 1, 2 if it is that axis and positive, else 3 */
  int d;
};

/* Region vertex position in integer world units (UNITS_PER_M per metre). */
struct Vert {
  short x;
  short y;
  short z;
  short spare;
};

/* How a picture lies on a face: texel = (u * p >> 14) / 4 + u0 / 256, and v the same
 * way, for p in units. The axes are of length one (2.14) for the ordinary 64 texels a
 * metre and shorter or longer for other scales. u goes right and v goes down as one
 * looks at the face. */
struct TexMap {
  short ux;
  short uy;
  short uz;
  short vx;
  short vy;
  short vz;
  int u0;                            /* 1/256 texel */
  int v0;
};

/* A flat convex polygon with its light. Its corners go clockwise as one looks at it.
 *
 * Light is known at the corners of a net laid over the picture, one point every
 * 1 << lux_shift texels: point (i, j) stands at texel ((s0 + i) << lux_shift,
 * (t0 + j) << lux_shift), and the net covers the polygon. There is one layer of w * h
 * words for every style in style[], one after the other from luxel `lux` on.
 *
 * A word of light holds three numbers of nine bits, 256 being "as painted": red in
 * bits 1..9, green in 11..19, blue in 21..29; the other bits are 0. */
struct Face {
  short plane;
  unsigned char back;                /* 1: it looks against the normal of its plane */
  unsigned char count;               /* corners, 3..FACE_CORNERS */
  int first;                         /* of its corners in the list of indices */
  short map;
  short tex;                         /* number in the region's list of textures */
  int lux;                           /* first luxel, or NONE */
  short s0;
  short t0;
  unsigned char w;
  unsigned char h;
  unsigned char lux_shift;           /* 3..6 */
  unsigned char flags;               /* FACE_* */
  unsigned char style[4];            /* STYLE_NONE where there is no layer */
  short cx;                          /* the middle and the reach of the polygon */
  short cy;
  short cz;
  short reach;
};

#define FACE_CORNERS 24
#define FACE_SKY 1                   /* a hole to the painted sky */
#define FACE_GLOW 2                  /* shines by itself: full light whatever falls on it */
#define FACE_WATER 4                 /* one sees through it; its picture moves */
#define FACE_FLOW 8                  /* its picture runs down (v), like a waterfall */
#define FACE_BOTH 16                 /* seen from both sides */
#define FACE_CLEAR 32                /* texels of colour 0 are holes */
#define FACE_ADD 64                  /* its light is added to what is behind it: a ray of light */
#define FACE_PORTAL 128              /* no wall but an opening, or a part of one: tex is the number of
                                        the portal, seen from this zone; map, lux are NONE. It hangs in
                                        the tree like a wall, for what lies behind it is drawn when its
                                        turn comes */

/* A node of a zone's tree. Children: a number of a node, or -1 - content for a leaf.
 * child[0] lies on the side the plane's normal points to. */
struct Node {
  short plane;
  short pad;
  short child[2];
  int face;                          /* the faces that lie in the plane, either way round */
  int nface;
  short lo[3];                       /* bounds of everything below */
  short hi[3];
};

#define LEAF_OPEN 0
#define LEAF_SOLID 1
#define LEAF_WATER 2

/* Connected region hollow between portals, owning a BSP tree and contiguous portal and piece slices. */
struct Zone {
  int root;                          /* its first node, or a leaf as in child[] */
  int portal;                        /* its openings, consecutive */
  int nportal;
  int piece;                         /* its pieces, consecutive */
  int npiece;
  int name;                          /* offset, or NONE */
  short lo[3];
  short hi[3];
  int spare[2];
};

/* An opening as seen from one of the zones it joins; the other one has a twin. */
struct Portal {
  int zone;                          /* the zone on the other side */
  int twin;                          /* the same opening from there */
  int first;                         /* corners, clockwise as seen from the owner */
  short count;
  short plane;
  short back;                        /* 1: the owner is on the side the normal points away from */
  short door;                        /* number given by the builder, or NONE */
  int name;
  short lo[3];
  short hi[3];
};

/* A group of faces outside the trees, belonging to the zone its middle is in. */
struct Piece {
  int face;
  int nface;
  int solid;                         /* what one runs into, consecutive */
  int nsolid;
  int name;                          /* what the game calls it, or NONE */
  short zone;
  short flags;                       /* PIECE_* */
  short org[3];                      /* the point it turns and moves about */
  short lo[3];
  short hi[3];
  short pad;
  int spare[2];
};

#define PIECE_MOVES 1                /* moved by the game: is in no light's way */
#define PIECE_HIDDEN 2               /* not there until the game says so */

/* What one runs into: convex bodies, each the points with n * p <= d for all of its
 * sides (n points out of the solid). side[] are numbers of planes, + SIDE_BACK where the
 * plane is meant the other way round. Those that belong to a piece come in no list of
 * the grid. */
struct Solid {
  int side;
  short nside;
  short flags;                       /* SOLID_*, or a class of ground */
  short lo[3];
  short hi[3];
};
#define SIDE_BACK 0x8000
#define SOLID_GLASS 1                /* sight and light go through */
#define SOLID_SHOTS 2                /* so do shots: bars */
#define SOLID_BODIES 4               /* only for bodies: a rail nobody sees */

/* The grid: for cell c = cy * grid_nx + cx the solids that touch it are the half words
 * cells[c] .. cells[c + 1] - 1 of the lists. */
#define GRID_UNITS 1024

/* A light the game can do something with (those that never change are only in the
 * luxels). */
struct Light {
  short x;
  short y;
  short z;
  short radius;
  unsigned char r;                   /* 0..255, 128 being "as painted" */
  unsigned char g;
  unsigned char b;
  unsigned char style;
  int name;
};

#define STYLE_NONE 255
#define STYLE_STEADY 0
#define STYLE_FIRE_A 1               /* three kinds of flicker */
#define STYLE_FIRE_B 2
#define STYLE_FIRE_C 3
#define STYLE_FIRST 4                /* from here on: switched one by one by the game */
#define STYLE_MAX 128

/* Something that stands in the region, for the game to know what to do with. */
struct Thing {
  short kind;                        /* THING_* of things.h */
  short yaw;                         /* 4096 to the turn, 0 is east, 1024 north */
  short x;
  short y;
  short z;
  short zone;
  short p[6];
  int name;                          /* offset, or NONE */
  int target;                        /* name of what it acts on, or NONE */
};

/* Places a creature can stand on, NAV_UNITS apart, and the ways between them. */
struct Nav {
  short x;
  short y;
  short z;
  short zone;
  int link;                          /* its ways, consecutive */
  short nlink;
  short flags;                       /* NAV_* */
};
#define NAV_UNITS 192
#define NAV_LOW 1                    /* only for what is lower than 1.2 m */
#define NAV_EDGE 2                   /* next to a drop */
#define NAV_WATER 4
#define NAV_DOOR 8                   /* in the opening of a portal with a door */

struct NavLink {
  short to;
  short how;                         /* LINK_* */
};
#define LINK_WALK 0
#define LINK_DROP 1                  /* only down */
#define LINK_LEAP 2                  /* over a gap or up an edge */

#endif
