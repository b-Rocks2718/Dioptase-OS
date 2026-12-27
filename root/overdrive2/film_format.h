#ifndef FILM_FORMAT_H
#define FILM_FORMAT_H

/* Binary format of a wall-projected 8mm film, data/film1.flm .. data/film7.flm.
 * Written by tools/films.py on the development machine, mapped by the game and read
 * where it lies. Little endian, half words at even addresses, words at multiples of four.
 *
 * Each picture is stored at three resolutions in sequence:
 *   level 0: width x height           (128 x 72 -> 4608 bytes)
 *   level 1: (width/2) x (height/2)   ( 64 x 36 -> 1152 bytes)
 *   level 2: (width/4) x (height/4)   ( 32 x 18 ->  288 bytes)
 * Two 4-bit palette indices share each byte: even x in the low nibble (b & 15),
 * odd x in the high nibble (b >> 4), row 0 at the top. Smaller copies are averaged
 * before tone selection so distant projections do not shimmer. */

#define FILM_MAGIC 0x4D4C4946        /* "FILM" */
#define FILM_VERSION 1
#define FILM_W 128
#define FILM_H 72
#define FILM_LEVEL0_BYTES 4608       /* 128 * 72 / 2 */
#define FILM_LEVEL1_BYTES 1152       /*  64 * 36 / 2 */
#define FILM_LEVEL2_BYTES 288        /*  32 * 18 / 2 */
#define FILM_FRAME_BYTES 6048        /* level 0 + level 1 + level 2 */

/* Header at byte zero of a film file (80 bytes, 16-byte aligned before picture 0). */
struct FilmHeader {
  int magic;                         /* FILM_MAGIC */
  int version;                       /* FILM_VERSION */
  int bytes;                         /* total file size in bytes */
  int width;                         /* 128 */
  int height;                        /* 72 */
  int frames;                        /* picture count (70..130) */
  int ticks;                         /* 60ths of a second per picture (5 = 12 fps) */
  int at_frames;                     /* byte offset of picture 0 (80) */
  int frame_bytes;                   /* bytes per picture (6048) */
  unsigned short palette[16];        /* 16 colours as 0x0BGR, dark to light */
  int spare[3];                      /* reserved, 0 */
};

#endif
