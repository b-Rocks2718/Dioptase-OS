#ifndef FIREDAMP_BOARD_H
#define FIREDAMP_BOARD_H

/* Small pictures. There are no more than 16 sprites: where more of them are to be seen at once than that, they are painted a pixel
 * for a cell, a quarter of what the icon has, into a plate that everybody shares: what is on it is always for one thing only.
 * Main process only. */

struct Icon;

#define BOARD_X 24                   /* cells: where its left edge is on the screen */
#define BOARD_W 272
#define BOARD_H 76
#define SMALL_W 16                   /* cells: a picture on it. It is as large as a sprite. */

/* Reserve it. If there is no room for it only what has a sprite is seen. */
void board_init(void);

/* Is there anything to be painted for these two numbers, or is that on it already? If there is, it is empty now. The second number is
 * one of these, plus whatever else its painter knows it by. */
#define BOARD_TAGS 1                 /* .. 3: with one of the three rows left out */
#define BOARD_GIFTS 256
#define BOARD_ROW (1 << 29)
#define BOARD_BELT (1 << 30)
int board_wants(int what, int whose);

/* Paint an icon on it, with its upper left corner there, or as something that lies in the dark. */
void board_icon(struct Icon* icon, int left, int top, int dark);

/* Lay its upper `high` rows over the picture, from row y on. */
void board_lay(int y, int high);

#endif
