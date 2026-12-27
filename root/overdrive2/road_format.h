#ifndef ROAD_FORMAT_H
#define ROAD_FORMAT_H

/* The binary file of a region, data/NAME.road: written by tools/build_region.py on the
 * development machine, mapped by the game and used where it lies. Everything is little
 * endian, half words lie at even addresses and words at multiples of four, so that both
 * compilers agree about the layout without packing rules.
 *
 * Axes: x east, y north, z up. A length is a whole number of units, UNITS_PER_M to the metre;
 * places are words, so a region may be some kilometres across. Directions are 2.14.
 *
 * A region is a net of edges (pieces of road between two junctions) and the chunks that stand
 * along them. What moves on a road is kept in the road's own coordinates: metres along it,
 * metres to the right of its middle, height over its surface; so a loop or a wall is a road
 * like any other. */

#define ROAD_MAGIC 0x3244564F        /* "OVD2" */
#define ROAD_VERSION 1
#define UNITS_PER_M 256
#define NONE -1
#define ROAD_MAP_LIMIT 512           /* maximum rows or columns in the paper map */
#define ROAD_MAP_MAX_STEP 256        /* metres per cell */

struct RoadHeader {
  int magic;
  int version;
  int bytes;                         /* of the whole file */
  int nedge;
  int nsample;
  int nchunk;
  int ncorner;
  int nface;
  int ngroup;
  int nsee;                          /* half words in the lists of the groups */
  int nlamp;
  int nblock;
  int nthing;
  int nname;                         /* bytes of names */
  int ntex;                          /* pictures it uses */
  int at_edges;                      /* offsets in bytes from the start of the file */
  int at_samples;
  int at_chunks;
  int at_corners;
  int at_faces;
  int at_groups;
  int at_see;                        /* half words */
  int at_lamps;
  int at_blocks;
  int at_things;
  int at_names;                      /* zero-ended strings, one after the other */
  int at_tex;                        /* words: for each picture the offset of its name */
  int lo[3];                         /* bounds of all roads */
  int hi[3];
  int horizon;                       /* which ring of far things stands round it */
  /* Optional paper map. Old files have zero in all six words. Rows go
   * south to north and bytes west to east. 0 blank, 1 water, 2 shore,
   * 3..6 land in ascending height bands, 7 built up. */
  int at_map;                        /* byte offset, zero when absent */
  int map_w;
  int map_h;
  int map_step;                      /* whole metres per square cell */
  int map_x;                         /* southwest corner in road units */
  int map_y;
  int spare[1];
};

/* ---- Roads ---- */

#define SAMPLE_M 4                   /* metres of road from one sample to the next */
#define GROUP_SAMPLES 16             /* samples that share a list of what can be seen */

/* The way over a junction: whoever leaves an edge at this end between `from` and `to` (units to
 * the right of its middle, looking the way the edge runs) goes on at the end `into` of `edge`,
 * `shift` units farther to the right. `turned`: the other edge runs the other way, so right
 * and left change places. */
struct EdgeLink {
  short edge;                        /* NONE: no link */
  short into;                        /* 0 its beginning, 1 its end */
  short from;
  short to;
  short shift;
  short turned;
};
#define LINKS 3

struct Edge {
  int first;                         /* its first sample */
  int count;                         /* it is (count - 1) * SAMPLE_M metres long */
  int name;                          /* offset, NONE */
  short flags;                       /* EDGE_* */
  short group;                       /* the first of its groups */
  struct EdgeLink link[2][LINKS];    /* over its beginning, over its end */
  int spare[2];
};
#define EDGE_CLOSED 1                /* begins and ends at the same place: a ring */
#define EDGE_SECRET 2                /* not drawn on the map before it has been driven */
#define EDGE_OLD 4                   /* there only in the light of the old lamps */

#define EDGE_WIDE 8                  /* only sample half-widths use eighths of a metre */
#define EDGE_PIPE 16                 /* crossing a side wraps to the opposite seam */
#define WIDE_PER_M 8                 /* links, blocks and things still use UNITS_PER_M */

/* One place on a road. Across measures arc length from the point (x, y, z) in the
 * middle, `ahead` along the road, `up` out of it; right is ahead x up. */
struct Sample {
  int x;
  int y;
  int z;
  short ahead[3];
  short up[3];
  short left;                        /* positive, UNITS_PER_M or WIDE_PER_M on EDGE_WIDE */
  short right;
  unsigned char ground;              /* GROUND_* */
  unsigned char side_left;           /* SIDE_*: what bounds it */
  unsigned char side_right;
  unsigned char lanes;               /* how many, for traffic; 0: none is painted */
  unsigned char light;               /* how light it is there without us, 0..255 */
  unsigned char room;                /* ROOM_*: how it sounds */
  short bend;                        /* 1/16384 per metre: how fast `ahead` turns to the right, */
  short lift;                        /* and upwards, seen from the road */
  short curl;                        /* signed 1/16384 per m across, positive lifts both sides */
};

#define GROUND_NOTHING 0             /* a gap: one falls */
#define GROUND_ASPHALT 1
#define GROUND_WET 2                 /* asphalt that mirrors */
#define GROUND_CONCRETE 3
#define GROUND_COBBLES 4
#define GROUND_GRAVEL 5
#define GROUND_SAND 6
#define GROUND_SALT 7
#define GROUND_SNOW 8
#define GROUND_ICE 9
#define GROUND_STEEL 10              /* holds magnet wheels, at any angle */
#define GROUND_WATER 11              /* carries the skirt while one is fast */
#define GROUND_WOOD 12
#define GROUND_GRASS 13

#define SIDE_WALL 0                  /* one scrapes along it */
#define SIDE_RAIL 1                  /* the same, and sparks */
#define SIDE_DROP 2                  /* one goes over the edge */
#define SIDE_SOFT 3                  /* a verge: slower and slower, then a wall */
#define SIDE_WATER 4                 /* a drop with a splash */

#define ROOM_OPEN 0
#define ROOM_STREET 1                /* walls on both sides, no roof */
#define ROOM_TUNNEL 2
#define ROOM_HALL 3
#define ROOM_SEA 4

/* ---- What one sees ---- */

/* A piece of the world, 32 to 64 m of a road or what stands behind it. Places of its corners
 * are relative to its own; `poor` is what is drawn instead when it is far away (and may be the
 * same faces or none). */
struct Chunk {
  int x;                             /* units */
  int y;
  int z;
  int reach;                         /* no corner is farther from there */
  int first_corner;
  int first_face;
  int first_poor;                    /* faces */
  int first_lamp;
  short corners;                     /* those the poor faces use come first */
  short poor_corners;
  short faces;
  short poor_faces;
  short lamps;
  short style;                       /* its own lamp light is multiplied by g_style[style] / 16 */
  short scale;                       /* Corner offsets alone count in 1 << scale units, scale 0..3 */
  short spare;
};
#define CORNER_SCALE_MAX 3

/* A corner and the light on it. */
struct Corner {
  short x;                           /* scaled offsets from the chunk's place */
  short y;
  short z;
  unsigned char lamp_r;              /* baked light of lamps, 128: as painted */
  unsigned char lamp_g;
  unsigned char lamp_b;
  unsigned char sky;                 /* how much of the sky it sees, 255 all */
  unsigned char dusk;                /* how much of the evening sun falls on it, 255 straight on */
  unsigned char dawn;                /* the same in the morning */
};

/* Three or four corners in a plane (or nearly), clockwise as one looks at it. */
struct Face {
  unsigned char corner[4];           /* of the chunk; the fourth the same as the third: a triangle */
  short tex;                         /* number in the region's list of pictures */
  short flags;                       /* FACE_* */
  short u[4];                        /* texels, 11.5 */
  short v[4];
};
#define FACE_CLEAR 1                 /* colour 0 of the picture is a hole */
#define FACE_BOTH 2                  /* seen from both sides */
#define FACE_GLOW 4                  /* as light as it can be, whatever falls on it */
#define FACE_WET 8                   /* takes streaks of light */
#define FACE_ROAD 16                 /* takes the light of headlamps */
#define FACE_FILM 32                 /* shows the film of this region */
#define FACE_OLD 64                  /* there only in the light of the old lamps */
#define FACE_WINDOWS 128             /* its glowing colours are lit where somebody is at home */

/* A lamp as one sees it: a glow, and a streak on wet ground. */
struct Lamp {
  short x;                           /* unscaled units from the chunk's place */
  short y;
  short z;
  short colour;                      /* 0x0BGR */
  short size;                        /* units */
  short flags;                       /* LAMP_* */
};
#define LAMP_BLINKS 1
#define LAMP_ANSWERS 2               /* off until somebody flashes at it */
#define LAMP_ROW 4                   /* one of a row that passes in time */

/* What can be seen from a group of samples: `count` numbers of chunks from `first` on in the
 * lists, near ones first; the last `poor` of them are always drawn poor. */
struct Group {
  int first;
  short count;
  short poor;
};

/* ---- What stands in the way, and what happens where ---- */

/* Something solid on or beside a road, as a box in the road's coordinates. In the order of
 * edges, then of `along`. */
struct Block {
  short edge;
  short kind;                        /* BLOCK_* */
  int along;                         /* its middle, units from the beginning of the edge */
  short half;                        /* half its length */
  short across;                      /* its middle, units to the right */
  short wide;                        /* half its width */
  short low;                         /* from this height over the surface */
  short high;                        /* to this one */
  short thing;                       /* what it belongs to, NONE */
};
#define BLOCK_HARD 0                 /* a pillar, a wall: costs a lamp */
#define BLOCK_BREAKS 1               /* wood: flies apart in overdrive, otherwise as hard */
#define BLOCK_MESH 2                 /* rusted: gives way to a shunt */
#define BLOCK_LIGHT 3                /* cones, boxes: fly apart always */

/* A thing the game knows by its kind (things.h) and its name. */
struct Thing {
  short kind;
  short edge;                        /* NONE: only a place in the world */
  int along;                         /* units */
  short across;
  short over;                        /* height over the surface */
  int x;                             /* the same place in the world, units */
  int y;
  int z;
  short yaw;                         /* 4096 to the turn */
  short chunk;                       /* the chunk whose faces belong to it, NONE */
  int name;                          /* offsets into the names, NONE */
  int target;
  short p[8];
};
#endif
