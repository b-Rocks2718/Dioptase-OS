#ifndef MENU_H
#define MENU_H
#include "game.h"

/* The title and the menus around the game. menu.c runs them on the machine; s_menu.c is what
 * is on the pages, the same for the story and for the sandbox, and runs on the development
 * machine as well. */

/* What menu_title says. */
#define MENU_QUIT 0
#define MENU_NEW 1
#define MENU_GO_ON 2
#define MENU_FIRST 3                 /* a new game, and the island behind the title is that of one */
#define MENU_FREE_NEW 4
#define MENU_FREE_GO_ON 5
#define MENU_SAND 6                  /* a world of the sandbox is there and waits (sand.h) */
extern int menu_free_seed;
int menu_title(void);
/* 1 if the player wants to leave the game. */
int menu_pause(void);
/* Read the settings from their file and use them. */
void menu_settings_load(void);

/* ---- s_menu.c ---- */

#define PAGE_TITLE 0
#define PAGE_NINTH 1                 /* the story: go on, or anew */
#define PAGE_WORLDS 2
#define PAGE_NEW 3                   /* a new world */
#define PAGE_SETTINGS 4
#define PAGE_PAUSE 5
/* Open one; `story`: there is a saved game of the story. */
void pages_open(int page, int story);
/* A tick; what the pages have been told to do: PAGES_*. */
int pages_tick(struct Input* in);
#define PAGES_STAY 0
#define PAGES_GO_ON 1                /* close the pause */
#define PAGES_LEAVE 2                /* save and leave the game, or from the title the program */
#define PAGES_STORY 3                /* go on with the story */
#define PAGES_STORY_NEW 4
#define PAGES_WORLD 5                /* a world has been chosen: pages_world brings it up */
int pages_world(void);               /* 0, or -1 */
void pages_draw(struct Frame* f);
int pages_now(void);                 /* PAGE_* */
/* Keep this picture, VIEW_W x VIEW_H, as the small view of the world one plays in. */
void pages_shot(unsigned short* picture);

#endif
