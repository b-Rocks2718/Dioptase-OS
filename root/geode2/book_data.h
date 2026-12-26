#ifndef BOOK_DATA_H
#define BOOK_DATA_H
#define BOOK_MAGIC 0x324B4F42u
#define BOOK_PAGES 19
#define BOOK_SCENE_PAGES 15
#define BOOK_PAGE_END1 15
#define BOOK_PAGE_END2 16
#define BOOK_PAGE_MAP_L 17
#define BOOK_PAGE_MAP_R 18
#define BOOK_PLATE_W 112
#define BOOK_PLATE_H 84
#define BOOK_MAP_W 116
#define BOOK_MAP_H 126
#define HINT_BOOK 7
/* Fade (0..8) for an active HUD hint, and permanent dismissal (hud.c). */
int hud_hint_fade(int which);
void hud_hint_done(int which);
/* Loose-sheet preview shown briefly when a scene is first unlocked (book.c). */
struct Frame;
void book_sheet_tick(void);
void book_sheet_draw(struct Frame* f);
#endif
