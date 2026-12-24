#ifndef FIREDAMP_SKIN_H
#define FIREDAMP_SKIN_H
#include "shade.h"

/* Drawing living things. A creature is put together from balls; where balls of
 * one layer overlap the one that bulges out most at a pixel shows, so a row of
 * them close together makes a smooth limb. Every pixel keeps a colour and the
 * way its surface leans, and when the creature is finished it is laid over the
 * picture, lit by the light of the place.
 *
 * The functions below only write orders into the scene (scene.h); the painters
 * carry them out with skin_play. Places are in 1/256 cells of the world. */

/* Colours of creatures: tones as in look.h, with two flags of their own. */
#define SKIN_COLOURS 256
#define SKIN_GLOWS 0x40000000        /* shines by itself: takes no light */

/* Who has which: 0-23 the hero, 24-39 and 248-255 for everybody, 40-71 the
 * creatures of the present stratum where they are drawn from balls, 72-103
 * painted things that are in every stratum, 104-175 the stratum's painted
 * creatures, 176-247 fire (fire.h). */
#define SKIN_WOOD 24
#define SKIN_BRASS 25
#define SKIN_BONE 26
#define SKIN_IRON 27
#define SKIN_LEATHER 28
#define SKIN_STEAM 29
#define SKIN_SMOKE 30
#define SKIN_HEARTH 31               /* the fire in a hearth: 31 its edge, 32, 33 its heart; glow */
#define SKIN_BEASTS 40
#define SKIN_BEASTS_END 72
#define SKIN_GLOOM 248               /* the Damp: 248 darkest, 249, 250 its rim */
#define SKIN_ICE 251
#define SKIN_COAL 252
#define SKIN_STONE 253
#define SKIN_SPORE 254
#define SKIN_WHITE 255               /* glows */
extern unsigned* skin_tone;          /* shared memory */

/* Reserve memory and set the colours. Returns 0 or -1. */
int skin_init(void);

/* A tone for a colour given as 0..255 per channel, 255 reflecting everything;
 * glow makes it shine by itself as if fully lit. */
unsigned skin_mix(int red, int green, int blue, int glow);

/* Begin a creature. */
void skin_open(void);

/* Later layers cover earlier ones. 0..2000. */
extern int skin_layer;

/* A ball of radius r (1/256 cells). */
void skin_ball(int x, int y, int r, int colour);

/* A ball that belongs to a body running in direction (dx, dy), length 256: its
 * colour is taken from strip, 8 colours from one flank across the back to the
 * other. The strip must stay as it is for good: painters read it later. */
void skin_slice(int x, int y, int r, int dx, int dy, unsigned char* strip);

/* A row of balls from one place to another, the radius changing evenly. */
void skin_limb(int x0, int y0, int r0, int x1, int y1, int r1, int colour);

/* A single pixel, on top of everything so far. */
void skin_dot(int x, int y, int colour);

/* A flat disc behind all else that belongs to the creature. There are three levels
 * of them, the discs of each cover those below, and all discs of a level have the
 * same colour, one that no light falls on. A large body of something liquid is made
 * like this: discs of its edge's colour, those of its inside a little smaller, and
 * what glitters on it. However many lie over each other, a pixel is painted only
 * once, so that it costs a fraction of the same body made of balls. */
#define DISC_EDGE 0
#define DISC_INSIDE 1
#define DISC_GLITTER 2
void skin_disc(int level, int x, int y, int r, int colour);

/* No light brighter than this falls on the creature, in 1/16 octaves (96
 * is full light). skin_open sets it to SKIN_ANY; dark creatures lower it, and
 * stay dark next to a lamp. */
#define SKIN_ANY 255
extern int skin_most;

/* Added to every tone of the creature that is being drawn, as a TONE of what
 * each channel gains in the logarithm: 64 is an octave. Back to 0 after
 * skin_close. */
extern unsigned skin_tint;

/* ---- Painted parts ---- */

/* Parts of creatures can be painted instead: a head, a wing, a wheel. Those of a
 * stratum's creatures are in the file data/N.fig, those of the things that are
 * everywhere in data/all.fig, both made by tools/packfig.py. Each part has a
 * joint, the pixel that is put at the place asked for and that it turns around.
 * They lean like balls do, so the light falls on them in the same way, and can be
 * mixed with balls and limbs in one creature. */
struct Figure {
  char name[16];
  short w;
  short h;
  short x;                           /* the joint */
  short y;
  int pixels;                        /* offset in the file of w * h halfwords, lean << 8 | colour, or 0 for nothing */
};

/* The head of a .fig file: painted parts, their colours, and how they are put
 * together. */
struct Figures {
  int count;
  int list;                          /* offset of the struct Figure */
  int first;                         /* its colours are first .. first + colours - 1 */
  int colours;
  unsigned tone[96];
  int poses;                         /* how the parts are put together, and moves made of that: act.h */
  int pose_list;                     /* offset of the struct Pose */
  int moves;
  int move_list;                     /* offset of the struct Move */
};

/* A part in a pose. */
struct Pinned {
  short part;                        /* number, as skin_figure gives it */
  short x;                           /* its joint from the creature's place, 1/16 cells */
  short y;
  short angle;
  short mirror;
  short wide;                        /* 256: its own size */
  short tall;
  short spare;
};

/* A creature put together from parts. */
struct Pose {
  char name[16];
  int parts;                         /* from back to front */
  int list;                          /* offset of that many struct Pinned */
};

/* A pose of a move, and the way from it to the next. */
struct Step {
  short pose;                        /* number in the file */
  short ticks;                       /* until the next pose */
  short ease;                        /* EASE_ of act.h: how it gets there */
  short spare;
};
/* What act.h plays: a row of steps. */
struct Move {
  char name[16];
  int loops;
  int steps;
  int list;                          /* offset of that many struct Step */
  int ticks;                         /* of all of them */
};

/* Use a file of parts from now on, or none for NULL: which is 0 for those that
 * are everywhere, 1 for the stratum's. All processes must have the file: it is
 * mapped before the crew starts. */
void skin_figures(int which, struct Figures* f);
struct Figures* skin_figures_of(int which);

/* The number of a part, or -1. For finding numbers once, not in every picture. */
int skin_figure(char* name);

/* Draw part n with its joint at (x, y), in the present layer, on top of what is in
 * it. angle is clockwise, TURN for all the way round; mirror turns it left to
 * right before that; wide and tall stretch it, 256 for its own size. A part
 * that does not exist (-1) is drawn as a small ball, so that its lack shows. */
void skin_part(int n, int x, int y, int angle, int mirror, int wide, int tall);

/* The same for a limb that is painted pointing right: from its joint at (x0, y0)
 * towards (x1, y1). flip turns it over along its length, so that a knee bends
 * the other way. With stretch it is drawn out or pushed together so that its
 * other end, `long_` cells from its joint, is at (x1, y1); 0 leaves it as it is. */
void skin_bone(int n, int x0, int y0, int x1, int y1, int flip, int long_);

/* Where the elbow is of a limb of two bones, a and b cells long, from (x0, y0)
 * to (x1, y1): on the left of that line when looking along it for bend -1, on
 * the right for 1. If the way is too far it is on the line. */
void skin_elbow(int x0, int y0, int x1, int y1, int a, int b, int bend, int* ex, int* ey);

/* The creature is finished. flash 0..15 brightens it all. */
void skin_close(int flash);

/* Carry out orders for rows from..to of a picture, at most SKIN_BAND, whose light
 * is in use (light_use). */
#define SKIN_BAND 16
void skin_play(int* orders, int count, struct View* view, unsigned short* picture, int from, int to);

#endif
