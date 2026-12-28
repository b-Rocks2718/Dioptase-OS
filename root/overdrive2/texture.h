#ifndef TEXTURE_H
#define TEXTURE_H

/* The pictures on walls, roads and cars: data/pictures.tex, written by tools/pictures.py. */

/* A picture with its smaller copies. Colour 0 is a hole where a face says so. */
struct Picture {
  unsigned* palette;
  unsigned char* level[4];           /* from the largest copy to the smallest */
  int log2;                          /* of the size of the largest: 7 or 6 */
  int flags;
  int mean;                          /* 0x00BBGGRR */
};
#define PICTURE_HOLES 1
#define TEXTURES_MAX 256
/* By the number that faces of the open region use. */
extern struct Picture g_textures[TEXTURES_MAX];

#ifndef HOST_BUILD
/* Shared picture and figure files fault in these units (docs/vmem.md). */
#define PICTURE_PAGE 4096
/* Read one more page. With local set, stop at the end of the current road. */
int picture_warm(int local);
#endif
/* Load all pictures. 0, or -1. */
int pictures_load(char* path);
/* The picture of a name, or -1. */
int picture_find(char* name);
/* Where the picture of a name is. 0, or -1 if there is none. */
int picture_named(char* name, struct Picture* p);
/* Fill in where the parts of a picture lie that stands at `at` in the layout of
 * pictures.tex. */
void picture_at(struct Picture* p, unsigned char* at, int log2, int flags);
/* Look up the pictures of a region by their names; one that is missing is shown as the first
 * of all, and said in the log. */
void textures_for(char* names, int* offsets, int count);
/* Show the pictures of the open region whose names end in _0 in another state: the one with this digit instead, where
 * there is one. Every process that draws does so by itself, from Scene.turn. */
void textures_turn(int state);
#endif
