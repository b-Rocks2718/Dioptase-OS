#ifndef FIREDAMP_UI_H
#define FIREDAMP_UI_H

/* Pictures that belong to no stratum: lettering, story cards, the frames of
 * menus, icons and the font. Files data/ui and data/cards, both made with
 * tools/packui.py, begin with a struct Ui. */

/* A picture that is laid over the game's own, a pixel for a cell. Its colours are
 * tones with the light in them, like those of a far view (look.h). */
struct Plate {
  char name[16];
  short w;
  short h;
  int add;                           /* 1: its light is added; 0: it covers what is behind */
  int tones;                         /* where its 256 tones are, counted from this struct */
  int pixels;                        /* the same for its w * h bytes; 0 is not drawn */
};

/* An icon for a sprite: 32 x 32 screen colours, half as wide as a cell. */
#define ICON_W 32
#define ICON_CLEAR 0xF000
struct Icon {
  char name[16];
  int pixels;                        /* where its ICON_W * ICON_W halfwords are, counted from this struct */
};

/* Letters are 8 x 16 pixels of the tile layer: two tiles, the upper one first. */
#define FONT_FIRST 32
#define FONT_LETTERS 95
#define FONT_INK 0xC000              /* a pixel that takes the colour of its cell */
struct Ui {
  int plates;
  int plate_list;                    /* offset of that many struct Plate from here */
  int icons;
  int icon_list;
  int font;                          /* offset of FONT_LETTERS * 128 halfwords, or 0 */
};

/* The one of that name, or NULL. */
struct Plate* ui_plate(struct Ui* ui, char* name);
struct Icon* ui_icon(struct Ui* ui, char* name);

#endif
