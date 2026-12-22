#ifndef CLEAVE_SURF_H
#define CLEAVE_SURF_H

/* Lit wall textures. Every wall of the chamber gets its own piece of a shared
 * atlas holding material times baked light, dithered down to the display's 12
 * bit colours, at 32, 16, 8 and 4 texels per metre. */

#define ATLAS_ROWS_MAX 4800
#define ATLAS_PITCH 1024             /* bytes per row, all levels */
#define ATLAS_BYTES 7372800          /* 4800 rows of level 0, half as many for the rest */
#define MIP_COUNT 4

/* Address of row 0 of an atlas level, and the texel column it starts at: the
 * three smaller levels lie side by side below the first. */
extern char* surf_mip_base[4];
extern int surf_mip_col[4];

/* 64 x 64 bytes of blue noise, for dithering. */
extern unsigned char* surf_noise;

/* Reserve memory and read the pictures of the materials and decals. Returns
 * the number of jobs that surf_prepare has to do before the first chamber, or
 * -1. */
int surf_init(void);
void surf_prepare(int job);

/* After level_load: lay out the atlas and make the list of jobs. Returns their
 * number, or -1; the first *before of them have to be done before the others
 * begin. */
int surf_begin(int* before);

/* Find the atlas levels of the current chamber; for workers, after level_bind. */
void surf_bind(void);

/* Draw one job, a strip of one wall. Apart from *before, jobs may run in any
 * order, in any process, at the same time. */
void surf_job(int job);

/* Follow the signals (their values, 0 while off): repaint at most `most` of the
 * marks on the walls that show one that has changed. Returns whether there are
 * more. Main process only, and unless `most` is 0 no picture may be in progress. */
int surf_signals(int* on, int most);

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
