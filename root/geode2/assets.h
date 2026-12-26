#ifndef ASSETS_H
#define ASSETS_H
#include "icons.h"

/* The icons, as tools/icons.py wrote them: ICON_AT(i) is the word of width and
 * height of icon i, the next one says where its pixels are, the third its hot spot. */
extern unsigned* g_icons;
#define ICON_AT(i) (g_icons + 2 + (i) * 3)
int icons_load(char* path);

/* What the player has in their hands (tools/held.py), in the same form. */
extern unsigned* g_held;
#define HELD_AT(i) (g_held + 2 + (i) * 3)
int held_load(char* path);

/* The drawings of the picture book (tools/book.py), in the same form. */
extern unsigned* g_book;
int book_load(char* path);

/* The pictures at half size: 64 texels a tile, column by column. */
extern unsigned char* g_mips;

#endif
