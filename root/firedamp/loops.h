#ifndef FIREDAMP_LOOPS_H
#define FIREDAMP_LOOPS_H

/* The loops that run most often, in assembly (loops.s, written by tools/loops.py).
 * tools/host/loops_host.c has the same in C for the development machine; the
 * guest test firedamp_guest compares the two. */

/* ---- Pictures ---- */

/* A picture in memory has room on both sides, so that whoever paints runs of
 * pixels does not have to stop exactly at the edge. */
#define PICTURE_W 384
#define PICTURE_X 32                 /* column of the screen's left edge */

/* Copy rows of a picture to the screen, 320 pixels each. src points at the first
 * pixel to be shown; both addresses are multiples of 4. */
void copy_picture(unsigned short* screen, unsigned short* src, int rows);

/* Set n words, a multiple of 8, to zero; and copy as many. */
void clear_words(void* dst, int n);
void copy_words(void* dst, void* src, int n);

/* Eight cells of a texture (look.h): each byte becomes the halfword it stands for. */
void land_paint(unsigned short* out, unsigned char* pixels, unsigned short* colours);

/* Turning a tone (look.h) into a screen colour: shade_table has a row of 256
 * words for each of 16 values of noise, indexed by the top 8 bits of a tone's
 * field. A word holds red in its lowest byte, green in the next, already in the
 * upper half of it, and blue in the upper halfword at bits 8-11. */

/* One row of the picture in runs of 4 pixels, each from the middle of one block
 * of cells to the middle of the next. Tones as in look.h, except that what is wet
 * has an odd tone instead of TONE_WET: a tint can be negative, and light added to
 * it would carry into that bit and on to TONE_OPAQUE. */
struct ShadeRow {
  unsigned short* cell;              /* the first run's first cell, at an address that is a word's, */
  unsigned short* wall;              /* and the wall behind it, too */
  unsigned short* wet;               /* the wall seen through water there */
  unsigned short* out;
  int* noise;                        /* one per pixel: shade_base + 1024 * noise */
  unsigned* top;                     /* light of the blocks above and below, at the run's left end */
  unsigned* low;
  unsigned char* slants;             /* direction of light, at the same block */
  unsigned* tones;                   /* palettes by direction, 1024 words each */
  int fy;                            /* quarters of the way from top to low */
  int runs;
  unsigned char* beyond;             /* the far view's row, 512 pixels that repeat */
  int far_at;                        /* its pixel at the first cell */
  unsigned* far_tones;
  unsigned* table;                   /* shade_table; SHADE_FAR words before it are the far view's */
  int base;                          /* shade_base */
};
#define SHADE_FAR 4096
void shade_run(struct ShadeRow* row);

/* ---- Light ---- */

/* What is known of a block of cells in the grid of light: two kinds of light,
 * each as red << 16 | blue and green, 1024 for full light. */
struct Glim {
  unsigned flood_rb;                 /* spread light */
  unsigned flood_g;
  unsigned lamp_rb;                  /* straight from the lamps */
  unsigned lamp_g;
};
#define GRID_W 112                   /* blocks across */
#define GLIM_ROW 1792                /* bytes per row of the grid */

/* A row of blocks lit by one lamp, going away from it to the left or to the
 * right. Shares of light that get through are out of 4096. */
struct Beam {
  int* before;                       /* shares in the row nearer to the lamp, at the first block */
  int* row;                          /* shares in this row, to be written */
  unsigned* block;                   /* world_blocks at the first block */
  struct Glim* glim;
  unsigned char* slope;              /* by distance sideways from the lamp */
  unsigned char* distance;
  unsigned char* fade;               /* strength by distance, 0..255 */
  int* passes;                       /* by solidity */
  int near;                          /* blocks that are no farther to the side than up or down */
  int far;                           /* blocks after those */
  int behind;                        /* share in the row nearer to the lamp one block closer */
  int share;                         /* share in this row one block closer */
  int rb;                            /* the lamp's colour, 1/32 of its strength */
  int g;
};
/* Returns 0 if no light got anywhere. */
int light_beam_right(struct Beam* b);
int light_beam_left(struct Beam* b);

/* Spread light over n blocks of a row, from left to right or the other way:
 * each becomes the mean of its four neighbours, less what it takes, plus what
 * it gives. */
void light_spread_right(struct Glim* glim, unsigned* block, int n);
void light_spread_left(struct Glim* glim, unsigned* block, int n);

/* Add up all light of n blocks of a row and take its logarithm: tones as in
 * look.h, and brightness for light_slants. open has 32 pairs (red << 16 | blue,
 * green) of light that is there anyway, by solidity; logs the logarithms of 0 ..
 * 131071 in 1/16 octaves. Light whose strongest colour is above LIGHT_GLARE is taken
 * down to a quarter of the excess, all colours by the same factor, so that a great
 * green fire makes everything around it green and not white. What is dimmer than LIGHT_DIM counts as dark:
 * nobody sees relief there, and every other direction of light in a row of pixels
 * costs a page of tones (see struct ShadeRow), more than the TLB has room for. */
#define LIGHT_DIM 48
#define LIGHT_GLARE 98
void light_develop(struct Glim* glim, unsigned* block, unsigned* open, unsigned* tone, unsigned short* bright, int n, unsigned char* logs);

/* The direction light comes from for n blocks: the change of brightness from left
 * to right (-256 .. 255) looked up in the first half of the table lean, of 1024
 * bytes, plus that from top to bottom looked up in the second half. */
void light_slants(unsigned short* bright, unsigned char* lean, unsigned char* slant, int n);

/* Set the lamps' light of n blocks, a multiple of 8, to zero. */
void light_clear(struct Glim* glim, int n);

/* Move n blocks of spread light to where they belong after the grid has moved;
 * light_move_up goes through them from the first to the last, for moves to
 * lower addresses, light_move_down from the last to the first. */
void light_move_up(struct Glim* dst, struct Glim* src, int n);
void light_move_down(struct Glim* dst, struct Glim* src, int n);

/* The light on every pixel of a row, in runs of 4 from the middle of one block to
 * the middle of the next, fy quarters of the way between two rows of blocks. */
void light_row(unsigned* out, unsigned* top, unsigned* low, int fy, int runs);

/* ---- Creatures ---- */

/* One row of a ball on the sheet (skin.c): where it bulges out more than what is
 * there, it takes the place. Lengths are in 1/16 cells. */
struct BallRow {
  unsigned* depth;                   /* first pixel */
  unsigned short* paint;             /* lean << 8 | colour */
  int n;
  int over;                          /* layer << 20 */
  int rest;                          /* radius squared less the row's distance squared */
  int ox;                            /* first pixel's distance to the side */
  int inverse;                       /* 7 << 16 / radius */
  int lean;                          /* (the row's lean + 8) << 4 | 8 */
  int across;                        /* place across the body at the first pixel, (0 .. 16) << 16 */
  int across_step;                   /* its change per pixel */
  unsigned char* strip;              /* 8 colours from one flank to the other, or NULL: */
  int colour;                        /* the ball has only this one */
};
void skin_ball_row(struct BallRow* b);

/* One row of a painted part on the sheet: the pixels of a line through its picture.
 * Those beside the picture are left out. */
struct PartRow {
  unsigned* depth;                   /* first pixel */
  unsigned short* paint;             /* lean << 8 | colour */
  int n;                             /* at least 1 */
  unsigned over;                     /* how near it is: takes the place of what is not nearer */
  unsigned short* from;              /* the picture, 0 where nothing is painted */
  int w;
  int h;
  int u;                             /* the first pixel's place in it, 1/65536, across */
  int v;                             /* and down */
  int au;                            /* and how it changes from pixel to pixel */
  int av;
  unsigned char* lean;               /* what becomes of a lean */
};
void skin_part_row(struct PartRow* p);

/* Rows of a disc as bits, DISC_WORDS words a row, the lowest bit of a word leftmost:
 * they are added to what is there. Lengths are in 1/16 cells. */
#define DISC_WORDS 10
struct DiscRows {
  unsigned* bits;                    /* first row */
  int n;                             /* at least 1 */
  int cx;                            /* its middle, from the left edge of the first bit */
  int r;
  int at;                            /* the first row's distance from the middle, 1 << 24 for the radius */
  int step;                          /* its change per row */
  unsigned char* half;               /* half the width of a disc of radius 256, by that distance >> 16 */
};
void skin_disc_rows(struct DiscRows* d);

/* One row of three levels of discs: every pixel gets the colour of the highest level
 * that is there, and the bits are cleared. */
struct PoolRow {
  unsigned* bits;                    /* of the lowest level; the others' are 16 and 32 rows further on */
  int n;                             /* words */
  unsigned short* out;               /* pixel of the first bit, at an even address in words */
  int* noise;
  int base;                          /* as in struct ShadeRow */
  unsigned short* colours;           /* of the three levels, 16 each: one for every level of noise, 1024 apart */
  unsigned pair;                     /* two pixels of the middle level's colour */
  int even;                          /* if noise makes no difference to it */
};
void skin_pool_row(struct PoolRow* p);

/* Where there is something in a row of the sheet: from the word it returns to before
 * the one stored in end, both multiples of 4 as n is; both 0 if there is nothing. */
int skin_row_span(unsigned* depth, int n, int* end);

/* Lay one row of the sheet over the picture and clear it. */
struct LayRow {
  unsigned* depth;
  unsigned short* paint;
  unsigned short* out;
  int* noise;
  unsigned* light;                   /* by pixels */
  int** relief;                      /* what a lean does to a tone, by blocks: 256 words each */
  unsigned* tones;                   /* skin_tone */
  int n;
  int part;                          /* first pixel's place in its block, 0..3 */
  unsigned bright;                   /* added to every tone */
  unsigned* table;                   /* as in struct ShadeRow */
  int base;
};
void skin_lay_row(struct LayRow* l);

#endif
