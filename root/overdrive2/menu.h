#ifndef MENU_H
#define MENU_H
#include "game.h"

/* The title, the pause, the glove box (menu.c). While a page is open the game stands still behind it. */

#define PAGE_NONE 0
#define PAGE_TITLE 1
#define PAGE_PAUSE 2
#define PAGE_KEYS 3
#define PAGE_SETTINGS 4
#define PAGE_BOX 5                   /* the glove box: cassettes, postcards, paint */
#define PAGE_NIGHT 7                  /* the night: go on, or another one */
#define PAGE_SURE 6                  /* begin anew although there is a night to go on with? */

/* What the player has decided. */
#define MENU_STAYS 0
#define MENU_DRIVES_ON 1             /* the page has been shut */
#define MENU_NEW 2
#define MENU_GO_ON 3
#define MENU_LEAVES 4
#define MENU_PRIX 5                  /* to the Grand Prix (gp_page.h) */

void menu_open(int page);
int menu_page(void);
/* A beat with a page open. */
int menu_beat(struct Input* in);
void menu_draw(struct Frame* f);
/* Volumes and the like are kept in a file of their own. */
void menu_settings_load(void);
#endif
