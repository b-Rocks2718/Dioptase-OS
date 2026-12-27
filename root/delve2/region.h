#ifndef REGION_H
#define REGION_H
#include "region_format.h"

/* The region one is in, and the pictures of the world: files that are used where they
 * are mapped. */
struct Region {
  struct RegionHeader* head;
  struct Plane* planes;
  struct Vert* verts;
  unsigned short* index;
  struct TexMap* maps;
  struct Face* faces;
  struct Node* nodes;
  struct Zone* zones;
  struct Portal* portals;
  struct Piece* pieces;
  unsigned* luxels;
  struct Solid* solids;
  unsigned short* sides;
  int* cells;
  unsigned short* grid;
  struct Light* lights;
  struct Thing* things;
  struct Nav* nav;
  struct NavLink* links;
  char* names;
  int* tex;
};
extern struct Region g_region;

/* A picture: where its parts are, see data/pictures.tex. */
struct Picture {
  unsigned* palette;
  unsigned char* level[4];           /* from the largest copy to the smallest */
  int log2;                          /* of the size of the largest: 7 or 6 */
  int flags;
  int mean;                          /* 0x00BBGGRR */
};
#define PICTURE_HOLES 1
#define TEXTURES_MAX 192
/* By the number that faces of the region use. */
extern struct Picture g_textures[TEXTURES_MAX];

/* Load all pictures. 0, or -1. */
int pictures_load(char* path);
/* The picture of a name, or -1. */
int picture_find(char* name);
/* Where the picture of a name is. 0, or -1 if there is none. */
int picture_named(char* name, struct Picture* p);
/* Fill in where the parts of a picture lie that stands at `at` in the layout of
 * pictures.tex. */
void picture_at(struct Picture* p, unsigned char* at, int log2, int flags);
/* Make this region the one that is there. 0, or -1 if the file is missing or not one. */
int region_load(char* path);
/* A name in the region's list; "" for NONE. */
char* region_name(int offset);
/* The number of the piece, light or thing of this name, or -1. */
int region_piece(char* name);
int region_light(char* name);
int region_thing(char* name);
/* The zone a point (in 16.16 m) is in, looking first at `hint` and its neighbours; or -1
 * in rock. *water is set if it is under water. */
int region_zone(int x, int y, int z, int hint, int* water);

#endif
