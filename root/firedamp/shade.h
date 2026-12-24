#ifndef FIREDAMP_SHADE_H
#define FIREDAMP_SHADE_H
#include "look.h"

/* Turns cells, wall, far view and light into a picture. */

#define SCREEN_W 320
#define SCREEN_H 236                 /* the last four rows of the screen belong to the kernel */

/* Where the picture looks, and when. */
struct View {
  int x;                             /* cell at the top left corner */
  int y;
  int far_x;                         /* the far view's pixel at the same place */
  int far_y;
  int frame;                         /* counts pictures, for all that wavers */
};

/* Reserve memory; noise is the contents of data/noise. Returns 0 or -1. */
int shade_init(unsigned char* noise);

/* Work out the palettes of a stratum's look. All processes paint with it: it has
 * to be at the same place, in memory they share, every time. */
void shade_look(struct Look* look);

/* Work out the palettes again for a range of colours, after shade_tone has
 * been changed for the shimmer of water, lava and fire. */
extern unsigned* shade_tone;         /* COLOURS, as in struct Look */
void shade_retone(int from, int to);

/* Let firedamp glimmer, and notice if the far view's palette has been changed; once
 * a picture, in the main process. */
void shade_shimmer(int time);

/* From now on everything is painted dim sixteenths of an octave darker: 0 is as
 * it should be, 128 black. For fading; not to be called every picture for
 * nothing, since it works out shade_table anew. Pictures that are being painted
 * at the moment can get a little of it already. */
void shade_fade(int dim);

/* How much brighter everything is than it was painted, in the same steps, for screens and
 * rooms that are not like ours. It counts from the next shade_fade on, and goes away with
 * the light when a picture fades. */
extern int shade_lift;

/* A tone made darker by that much, or lighter if it is less than 0; its flags
 * stay. */
unsigned shade_dimmed(unsigned tone, int dim);

/* Draw rows from..to of a picture. Pictures are PICTURE_W wide (loops.h), the
 * screen's left edge is at PICTURE_X. */
void shade_rows(struct View* view, unsigned short* picture, int from, int to);

/* From tones to screen colours: the table of loops.h, and what is to be taken
 * off an entry of the noise to get an offset into it (0 on the development
 * machine; on the guest the entries are addresses). */
extern unsigned* shade_table;
extern int shade_base;

/* A tone under light (both added) as a screen colour, for drawing things on top.
 * noise is an entry of the row of noise the pixel is in: shade_base and one of
 * NOISE_LEVELS steps more. */
#define NOISE_LEVELS 16
#define NOISE_STEP 1024
int shade_colour(unsigned tone, int noise);

/* Rounding noise, as rows of the table: 64 rows of NOISE_W, each 64 values
 * repeated. Every picture starts at another place in it, so that the eye
 * averages the rounding away. The row can be used from pixel -8 on. */
#define NOISE_W 448
int* shade_noise_row(int frame, int y);

#endif
