#ifndef FIREDAMP_SCENE_H
#define FIREDAMP_SCENE_H
#include "edit.h"
#include "light.h"
#include "shade.h"
#include "ui.h"

/* Everything the other processes need to know to bring the world one picture
 * further: the game fills one in, hands it over (crew.h) and fills the next
 * while that one is carried out. */

#define SCENE_EDITS 400
#define SCENE_MOTES 1200
#define SCENE_BODIES 24000           /* words of drawing orders for creatures, see skin.h */

/* A speck of light or matter in front of everything: 1 to 3 pixels. */
struct Speck {
  short x;                           /* cells */
  short y;
  int size;                          /* 1 pixel, 2 a cross of 5, 3 a disc of 9; +256 adds its light instead of covering */
  unsigned tone;                     /* with SKIN_GLOWS if it shines by itself */
};

/* A plate (ui.h) laid over the picture: w x h of its pixels, from (from_x,
 * from_y) on, come to (x, y) on the screen. Plates must lie in memory that all
 * processes have: files that were mapped before the crew started, or shared. */
struct Show {
  struct Plate* plate;
  short x;
  short y;
  short w;
  short h;
  short from_x;
  short from_y;
  int dim;                           /* 1/16 octaves darker */
};
#define SCENE_SHOWS 12

/* A part of the picture that is darkened, for text to stand on. */
struct Shade {
  short x;
  short y;
  short w;
  short h;
};
#define SCENE_SHADES 6

/* What the crew paints, written by the main process for each picture. */
struct Scene {
  int steps;                         /* of the simulation, before the picture */
  struct View view;
  int lamps;
  struct Lamp lamp[LAMPS];
  int edits;
  struct Edit edit[SCENE_EDITS];
  int specks;
  struct Speck speck[SCENE_MOTES];
  int bodies;                        /* words used */
  int body[SCENE_BODIES];
  int shows;
  struct Show show[SCENE_SHOWS];
  int shades;
  struct Shade shade[SCENE_SHADES];
  int blank;                         /* the world does not show: plates cover it all */
  int forget;                        /* the view has jumped: forget the light of the last picture */
  int ambient[3];                    /* light in the open, 1024 = full */
  int mirror;                        /* a row of the world: from there on the picture shows what is above it once more,
                                        upside down and darker, as a wet floor does. 0: nothing like that */
  int mirror_from;                   /* cells: it only reaches from here */
  int mirror_to;                     /* to here; 0 for as far as one can see */
  int mirror_not;                    /* cells: somebody stands there who does not show in it, */
  int mirror_wide;                   /* and how far he reaches to either side; 0 for nobody */
  int mirror_day;                    /* it lies in daylight and shows most of it; whoever would be missing is
                                        there, but with a fire of another colour */
};

extern struct Scene* scene;          /* the one being filled */

/* So many pictures can be on their way at the same time, each with a scene, light
 * and memory of its own: they are used in turn, that of picture n is number
 * n % SCENES, and the first picture is 1. */
#define SCENES 3

/* Reserve all. Returns 0 or -1. */
int scene_init(void);

/* Start filling the next one, empty. */
void scene_turn(void);
struct Scene* scene_numbered(int which);
struct Scene* scene_last(void);      /* that of the last picture */

/* Add to the scene; what does not fit is left out. */
void scene_lamp(int x, int y, int reach, int red, int green, int blue);
void scene_edit(int kind, int x, int y, int r, int a, int b);
void scene_speck(int x, int y, int size, unsigned tone);

/* Show all of a plate, or a window of it; a plate that is NULL is no harm. */
void scene_show(struct Plate* p, int x, int y, int dim);
void scene_window(struct Plate* p, int x, int y, int w, int h, int from_x, int from_y, int dim);

/* Darken a part of the picture, plates and all; x and w are rounded to even numbers. */
void scene_shade(int x, int y, int w, int h);

/* What the other processes do with a scene, each with the scene's light in use
 * (light_use) where it draws. First its edits and steps; */
void scene_move(struct Scene* s);

/* then, after its light, the world, the creatures and the plates of rows
 * from..to, at most SKIN_BAND of them; */
void scene_paint(struct Scene* s, unsigned short* picture, int from, int to);

/* and at last the specks, on all of the picture at once. */
void scene_draw_specks(struct Scene* s, unsigned short* picture);

#endif
