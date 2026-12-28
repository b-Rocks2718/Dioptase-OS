#ifndef CAST_H
#define CAST_H
/* Each mask hangs perpendicular to the sunlight. The parent owns the
 * bank until post, before the land jobs. A ray shades only its own column
 * after reflections. All readers release the bank before crew_wait returns. */
#include "frame.h"
#include "figure_format.h"
#define MASK_SIDE 64
#define MASK_BYTES 4096
#define CAST_SIDE 128
#define CAST_BYTES 16384
#define BEAMS 104                    /* DRAWN_FIGURES + CASTS_MAX */

/* From the mask centre to the eye in sixteenths of a metre, transverse,
 * vertical in the solar plane and horizontal towards the sun. */
struct Beam {
  int u; int v; int along;
  int radius; int height;
  int half; int bottom; int top;    /* occupied texels, in sixteenths of a metre */
  int dark; int soft;
  int cosine; int sine; int squeeze;
  int picture;
  unsigned char* mask;
};

/* Shared masks and direction tables are allocated before fork. */
struct Shadows {
  int count;
  int east; int north; int up; int flat;
  int slope[RING_ROWS];
  int wide;
  int eye_x; int eye_y; int eye_z;   /* whole metres for the high view */
  struct Beam large[CASTS_MAX];
  unsigned short* wash;
  struct Beam beam[BEAMS];
  unsigned char masks[DRAWN_FIGURES][MASK_BYTES];
};
extern struct Shadows* shadows;
int shadow_init(void);
void shadow_begin(struct Frame* f);
void shadow_figure(struct Frame* f, int i, struct FigHeader* h);
/* Project a high-view surface sample in whole metres, z over datum.
 * Only the broad sheets survive at that altitude. Colour is BGR565. */
unsigned cast_remote(int x, int y, int z, unsigned colour);
void cast_end(void);
void cast_copy(unsigned* out);
void cast_column(unsigned* out, int first, int end, int cx, int cy, int forward, int climb, unsigned short* rows);
#endif
