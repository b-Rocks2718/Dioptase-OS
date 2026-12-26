#ifndef CLEAVE_HUD_H
#define CLEAVE_HUD_H

/* Everything drawn on top of the picture: text, marks and the iris between two
 * chambers on the tile layer, 80 x 60 cells of 8 x 8 pixels, and the cross and
 * the title on sprites. A letter is one cell wide and two high. */

#define HUD_COLS 80
#define HUD_ROWS 59                  /* the 60th hides the end of the framebuffer */

/* Colours of text and marks: red, green and blue in 3, 3 and 2 bits. */
#define INK_BLACK 0
#define INK_DIM 73
#define INK_GREY 146
#define INK_WHITE 255
#define INK_TEAL 62
#define INK_AMBER 244
#define INK_RED 228
#define INK_ROSE 242
#define INK_GREEN 93
#define INK_ICE 155

/* Single cells. */
#define TILE_CLEAR 32
#define TILE_SOLID 0
#define TILE_DITHER 1                /* and the next 7: one to eight eighths covered */
#define TILE_CUT 9                   /* and the next 3: the corner at the lower left, lower
                                        right, upper left, upper right is covered */
#define TILE_GEM 21                  /* a small cut stone, hollow and filled */
#define TILE_STONE 224               /* and the next 29: hud_stone */

/* Bitmaps of characters 32..126 (font.c). */
extern unsigned char font_rows[1520];

/* Take over the tile layer and the sprites; give them back. */
void hud_open(void);
void hud_close(void);

/* Remove everything from rows of cells row0..row1. */
void hud_wipe(int row0, int row1);

void hud_text(int col, int row, int ink, char* s);

/* The same in the middle of the screen; hud_spaced sets it wide. */
void hud_center(int row, int ink, char* s);
void hud_spaced(int row, int ink, char* s);

/* Text over a darkened part of the picture (view_shade) has to change along
 * with that, but the picture shows only some time after it was sent off. What
 * is written and wiped between hud_late(1) and hud_late(0) belongs to the next
 * picture and waits until that is seen. hud_follow is called when a picture has
 * been sent off, and so the one before it is on the screen. */
void hud_late(int on);
void hud_follow(void);

/* A rectangle of one tile. */
void hud_fill(int col, int row, int w, int h, int tile, int ink);

/* A cut stone in its own colours, STONE_COLS x STONE_ROWS cells. */
#define STONE_COLS 5
#define STONE_ROWS 6
void hud_stone(int col, int row);

/* Append a number (with at least `digits` digits) or a string to a string. */
char* hud_put(char* to, char* s);
char* hud_put_int(char* to, int n, int digits);

/* The iris: 0 is shut and IRIS_OPEN out of sight. It is black with a rim of
 * the given colour, and covers all text. */
#define IRIS_OPEN 38
void hud_iris(int size, int ink);

/* The cross in the middle. For each half: 0 hidden, 1 a cleft cannot open
 * there, 2 it can, 3 no line, only the dot; add 4 while that end is open. size is
 * the class of end that would, -1 to 2. */
void hud_cross(int teal, int amber, int size);

/* A red glow at the left and right edge, 0 for none .. 8. */
void hud_heat(int level);

/* A two-digit number in large figures at a place on the screen, 128 x 64
 * pixels; it takes two sprites from `first` on. Read the pictures first. */
void hud_number(int first, int x, int y, int n);

/* The game's own pointer, for lists. Where the system's is can only be guessed
 * (input.c), and this one shows what the list goes by. It stays away as long as
 * the name of the game needs all sprites. */
void hud_pointer(int on, int x, int y);

/* Take sprites away. */
void hud_hide(int first, int count);

/* Read the pictures of the title and the digits. */
void hud_logo_load(void);

/* The name of the game on all 16 sprites: hud_logo_draw makes them, hud_logo
 * moves them, 0 out of sight .. 65536 in place. */
void hud_logo_draw(void);
void hud_logo(int phase, int y);

#endif
