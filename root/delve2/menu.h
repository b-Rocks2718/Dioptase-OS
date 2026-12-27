#ifndef MENU_H
#define MENU_H

/* The title, the pause, the settings. */
#define MENU_QUIT 0
#define MENU_NEW 1
#define MENU_GO_ON 2
#define MENU_EVENING 3

/* Show the title until something is chosen. */
int menu_title(void);
/* While the game stands still. Returns 1 to leave it. */
int menu_pause(void);
/* Settings are kept in a file of their own. */
void menu_settings_load(void);

#endif
