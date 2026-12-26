#ifndef MENU_H
#define MENU_H

/* The title and the menu. Words are allowed here. */
#define MENU_QUIT 0
#define MENU_NEW 1
#define MENU_GO_ON 2
#define MENU_FIRST 3                 /* a new game, and the island behind the title is that of one */
#define MENU_FREE_NEW 4
#define MENU_FREE_GO_ON 5
extern int menu_free_seed;
int menu_title(void);
/* 1 if the player wants to leave the game. */
int menu_pause(void);
/* Read the settings from their file and use them. */
void menu_settings_load(void);

#endif
