#ifndef ROAD_H
#define ROAD_H
#include "fx.h"
#include "road_format.h"

/* The region that is open, and the arithmetic between the road's coordinates and the world. */

struct Region {
  struct RoadHeader* head;           /* NULL: none */
  struct Edge* edges;
  struct Sample* samples;
  struct Chunk* chunks;
  struct Corner* corners;
  struct Face* faces;
  struct Group* groups;
  short* see;
  struct Lamp* lamps;
  struct Block* blocks;
  struct Thing* things;
  char* names;
};
extern struct Region g_region;

/* Take over a file that is mapped (plat_map_file). 0, or -1: not a region of this version. */
int region_take_over(void* file, int bytes);
/* A name by its offset; "" for NONE. */
char* region_name(int at);
/* The number of the edge or thing of a name, or NONE. */
int region_edge(char* name);
int region_thing(char* name);

/* A place on a road: 16.16 metres along the edge, to the right of its middle, over its surface.
 * `yaw` is where something looks: 0 along the edge, a quarter (16384) to its right. */
struct Spot {
  int edge;
  int along;
  int across;
  int over;
  int yaw;
};

/* What the road is like at a place. */
struct Lie {
  int x;                             /* the place in the world, 16.16 m */
  int y;
  int z;
  int ahead[3];                      /* the road's axes, 2.14 */
  int right[3];
  int up[3];
  int left_side;                     /* how far one can drive to either side, 16.16 m, positive */
  int right_side;
  int bend;                          /* how fast it turns to the right, and rises out of itself, */
  int lift;                          /* 1/16384 per metre */
  struct Sample* sample;             /* the nearer one, for what cannot be mixed */
};

/* How long an edge is, 16.16 m. */
int edge_length(int edge);
/* The road at a place; only edge, along, across and over are looked at. */
void road_lie(struct Lie* lie, struct Spot* at);
/* The axes of something that stands there and looks along at->yaw. */
void lie_axes(struct Lie* lie, int yaw, int* ahead, int* right);
/* If the place is beyond an end of its edge, go over the junction: its edge, along, across and
 * yaw become those of the next one. 0: still on the edge; 1: went over; -1: the road ends there
 * (the place is put back to its end). */
int road_cross(struct Spot* at);
/* Whether whoever crosses a junction now may turn off onto a road that is there only in the light of the old
 * lamps; without it he stays on the other one, if there is another. 1 unless somebody says otherwise. */
extern int g_old_ways;
/* The way from one place to another along the roads, 16.16 m, positive ahead of `from` as it
 * looks; only over at most two junctions, else ROAD_FAR. *across: how much farther right. */
#define ROAD_FAR 0x7FFFFFFF
int road_gap(struct Spot* from, struct Spot* to, int* across);
#endif
