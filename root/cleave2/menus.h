#ifndef CLEAVE_MENUS_H
#define CLEAVE_MENUS_H

/* Lists of lines to choose from, by keys or with the mouse, on top of a
 * picture that keeps moving. All of these return when a choice is made. */

#define MENU_MAX 24
#define MENU_BACK -1

/* The part of the picture to darken behind the list or screen being shown:
 * column, row, columns and rows. */
extern int menu_panel[4];

/* Start a list of n lines whose texts follow: line i at cell row
 * row + i * step. sel is the one marked at first. */
void menu_begin(int row, int step, int n, int sel);

/* Set the text of a line. One that is not open can be read but not chosen. */
void menu_line(int i, int open, char* text);

/* Wait for a choice: the line's number or MENU_BACK. If change is not null,
 * left and right also end the wait, and set it to -1 or 1; otherwise it is 0. */
int menu_choose(int* change);

/* Take the text away again. */
void menu_end(void);

/* No more lists for now, or no more use of the mouse in them: the pointer goes
 * and does not mark a line again until the mouse is moved on purpose. */
void menu_let_go(void);

/* The screens that the title and the pause have in common. */
void menu_settings(void);
void menu_controls(void);

/* The rooms somebody has been to, a page for each realm. Returns the number of
 * the one they want to go to, or -1. `here` is where they are. */
int menu_places(int here);

/* Pass the settings on to the parts of the game that follow them. */
void menu_apply(void);

/* A time of so many ticks as m:ss, appended to a string. */
char* menu_time(char* to, int ticks);

#endif
