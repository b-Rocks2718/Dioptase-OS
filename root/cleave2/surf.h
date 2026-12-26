#ifndef CLEAVE_SURF_H
#define CLEAVE_SURF_H
#include "level.h"

/* Lit wall textures. Every wall of a region gets its own piece of its slot's
 * atlas, holding material times baked light, dithered down to the display's 12
 * bit colours, at 32 << density texels per metre and three smaller levels. */

#define ATLAS_PITCH 1024             /* bytes per row, all levels */
#define ATLAS_BYTES 9830400          /* ATLAS_ROWS_MAX rows of level 0, half as many for the rest */
#define MIP_COUNT 4

/* The texel column an atlas level starts at: the three smaller ones lie side by
 * side below the first. Where row 0 of each is, struct Slot tells. */
extern int surf_mip_col[4];

/* 64 x 64 bytes of blue noise, for dithering. */
extern unsigned char* surf_noise;

/* What has to be done before the walls of a slot can be seen, or seen in
 * another light. The jobs of a phase may run in any order, in any process, at
 * the same time; a phase begins when the one before it is finished. */
#define SURF_PHASES 3
#define SURF_JOBS 3000
struct SurfJob {
  int kind;
  struct LevelSurface* surf;
  int r0;                            /* rows, texels of the first level; or the number of a picture */
  int r1;
};
/* The work that painting the walls of a region takes, in pieces for the
 * workers. */
struct SurfList {
  int end[SURF_PHASES];              /* job after the last of each phase */
  int njobs;
  struct SurfJob job[SURF_JOBS];
};
extern struct SurfList* surf_lists;  /* one per slot, in shared memory */

/* Reserve memory and read the pictures of the materials and decals. Returns 0
 * or -1. */
int surf_init(void);

/* Lay out the atlas of a region that has just been read into a slot, and list
 * the jobs that paint it. Returns 0, or -1 with a message logged. */
int surf_begin(int slot);

/* Switch the lamps of a slot: from now on its walls are painted with the first
 * (0) or second (1) set. After surf_relight the list holds the jobs for those
 * that look different; no job of the slot may be waiting then. */
void surf_lamps(int slot, int lamps);
void surf_relight(int slot, int lamps);

/* Do one job of a slot's list. */
void surf_job(int slot, int job);

/* Follow the signals (their values, 0 while off): repaint at most `most` of the
 * marks on the walls that show one that has changed. Returns whether there are
 * more. Main process only, and unless `most` is 0 no picture and no job of the
 * slot may be in progress. */
int surf_signals(int slot, int* on, int most);

/* The painted sky of a slot: 6 faces of SKY_SIDE squared texels in display
 * colours, for sides +x -x +y -y +z -z, rows along the higher of the other two
 * axes. To be filled before the slot is painted. */
#define SKY_SIDE 224                 /* 7 cells of 32 */
#define SKY_BYTES 602112
extern unsigned short* surf_sky[SLOTS];

/* The inner loops, in span.s, and in C in tools/host/span_ref.c.
 *
 * out[i] = (a[i]*wa + b[i]*wb) << 4 for n words that hold two numbers each. */
void span_mix(unsigned* out, unsigned* a, unsigned* b, int wa, int wb, int n);

/* 8 * runs lit texels. src has two words a texel: blue << 16 | red and
 * noise << 20 | green, colours of 0..240. light has two words for each luxel
 * corner, one before and one after every run: red << 24 | blue << 8, and
 * green << 24. */
void span_lit(unsigned short* dst, unsigned* src, unsigned* light, int runs);

/* n texels, each the average of 2 x 2 from two rows. odd is the lowest bit of
 * the row that is written, for the dither. n is even. */
void span_half(unsigned short* dst, unsigned short* row0, unsigned short* row1, int n, int odd);

/* n texels from a column of the atlas. n is a multiple of 4. */
void span_column(unsigned short* dst, unsigned short* src, int n);

#endif
