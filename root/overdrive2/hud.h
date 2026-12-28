#ifndef HUD_H
#define HUD_H
#include "game.h"

/* What lies over the picture while one drives (hud.c). */

void hud_beat(struct Input* in);
void hud_draw(struct Frame* f);
/* Only the dial with overdrive and speed. */
void hud_dial(struct Frame* f);

/* Show a key until it has been pressed: at most three times in a night, and never two at once. */
#define KEY_GAS 0
#define KEY_DRIFT 1
#define KEY_RUSH 2
#define KEY_SHUNT 3
#define KEY_FLASH 4
#define KEY_MAP 5
#define KEY_GLIDE 6
#define KEY_OLD 7                    /* the flash again, but held */
#define KEYS_SHOWN 8
void hud_key(int which);
/* Show it although it is known: for the first place where it is good for something else. Of the two of the
 * shunt only the left one (side -1) or the right one (1). */
void hud_remind(int which, int side);

/* Drawing: an icon, a box of a colour, words in one of the three hands. The words' functions return
 * where they end. `fade` 0 all there .. 16 not at all. */
void hud_icon(struct Frame* f, int icon, int x, int y, int fade);
void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade);
void hud_dim(struct Frame* f, int x, int y, int w, int h, int fade);
/* A photograph of the album (photo.h), 80 x 59 points times `large` (1, 2). */
void hud_photo(struct Frame* f, int number, int x, int y, int large, int fade);
/* An icon in another colour, 0x0BGR. */
void hud_tinted(struct Frame* f, int icon, int x, int y, int colour, int fade);
/* `hand` is the icon of the blank of a lettering: ICON_LED, ICON_HAND, ICON_MENU. */
int hud_text(struct Frame* f, int hand, int x, int y, char* text, int colour, int fade);
int hud_width(int hand, char* text);
/* A number at the end of a text; returns the end. */
char* number_text(char* to, int n);
#endif
