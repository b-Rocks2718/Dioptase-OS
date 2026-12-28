#ifndef MENU_H
#define MENU_H
#include "game.h"

/* The pages: title, the war with its missions, briefing, what a mission has brought, races, their tables, the long day,
 * hangar, pause, keys, settings. menu.c decides, pages.c draws. While one is open the game stands still behind it; behind
 * most of them the eye goes round the place that is meant. */

#define PAGE_NONE 0
#define PAGE_TITLE 1
#define PAGE_PAUSE 2
#define PAGE_KEYS 3
#define PAGE_SETTINGS 4
#define PAGE_WAR 5
#define PAGE_BRIEF 6
#define PAGE_RESULT 7
#define PAGE_RACES 8
#define PAGE_HANGAR 9
#define PAGE_FINISH 10               /* the places after a race */
#define PAGE_DAY 11                  /* the long day: weapons and the best five */
#define PAGE_CUP 12                  /* the three first of a whole cup */

/* What the player has decided. */
#define MENU_STAYS 0
#define MENU_FLIES_ON 1              /* the page has been shut */
#define MENU_LEAVES 2
#define MENU_MISSION 3               /* fly the mission menu_choice() */
#define MENU_RACE 4                  /* menu_choice(): cup * 4 + course, menu_speed() */
#define MENU_DAY 5
#define MENU_FREE 6
#define MENU_BACK 7                  /* give up what is being flown: the title */
#define MENU_END 8                   /* the film after the last mission */

void menu_open(int page);
int menu_page(void);
/* Whether the page stands over the flight as it is, with our plane in it, and not over some place of the land. */
int menu_over_flight(void);
int menu_choice(void);
int menu_speed(void);
int menu_trial(void);                /* against the clock, alone */
/* A beat with a page open. */
int menu_beat(struct Input* in);
void menu_draw(struct Frame* f);     /* pages.c */
/* The eye of a page that looks at the land by itself. 1 if there is one. */
int menu_eye(struct Camera* c);
/* Volumes and the like are kept in a file of their own. */
void menu_settings_load(void);
#endif
