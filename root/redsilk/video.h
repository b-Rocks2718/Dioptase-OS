#ifndef SILK_VIDEO_H
#define SILK_VIDEO_H
#include "duel.h"

/* Full rows available through get_pixel_fb, in natural RGB notation for the
   artist and reversed into the device's packed 0BGR nibbles at compile time. */
#define WIDTH 320
#define HEIGHT 236
#define WATER 184
#define RGB(c) ((((c)&15)<<8)|((c)&240)|(((c)>>8)&15))
#define BLACK RGB(0x101)
#define INDIGO RGB(0x213)
#define RED RGB(0xe23)
#define FLAME RGB(0xf63)
#define WINE RGB(0x813)
#define WHITE RGB(0xfff)
#define IVORY RGB(0xfec)
#define GOLD RGB(0xfb5)
#define BRASS RGB(0xa64)
#define PALE RGB(0xea9)
#define TEAL RGB(0x4dd)
#define ICE RGB(0xaff)
#define GREY RGB(0xbab)
#define DUSK RGB(0x434)

extern unsigned short *pixels;
extern unsigned char *atlas;
void frame_init(void);
int video_init(void);
void present(void);
void cover(int time);
void landscape(struct Duel *d, int time);
void spot(int x, int y, int color);
void rect(int x, int y, int w, int h, int color);
void line(int x, int y, int xx, int yy, int color);
void brush(int x, int y, int w, int h, int color);
void diamond(int x, int y, int size, int c);
int width(char *s);
void text(int x, int y, char *s, int c);
void center(int x, int y, char *s, int c);
void large(int x, int y, char *s, int c);
void number(int x, int y, int value, int digits, int shade);
void window(int x, int y, int w, int h);
void label(int x, int y, char *s, int c);
int wave(int tick);
#endif
