#ifndef REALM_H
#define REALM_H
#include "game.h"

/* What belongs to one region alone is in r_NAME.c; realm.c calls these. Each may be missing
 * from the table in realm.c. */

/* It has been entered: pieces, lamps, creatures as its flags (region_own()) say. */
void home_begin(void);
void home_tick(void);
void home_draw(struct Frame* f);
int home_sign(int sign, int x, int y, int z);
void home_signal(int name, int on);
void home_beast(struct Beast* b, int what);

void shaft_begin(void);
void shaft_tick(void);
void shaft_draw(struct Frame* f);
int shaft_sign(int sign, int x, int y, int z);
int shaft_self(int sign);
void shaft_signal(int name, int on);

void mine_begin(void);
void mine_tick(void);
void mine_draw(struct Frame* f);
int mine_sign(int sign, int x, int y, int z);
void mine_signal(int name, int on);
void mine_beast(struct Beast* b, int what);

void halls_begin(void);
void halls_tick(void);
void halls_draw(struct Frame* f);
int halls_sign(int sign, int x, int y, int z);
void halls_signal(int name, int on);
void halls_beast(struct Beast* b, int what);

void sea_begin(void);
void sea_tick(void);
void sea_draw(struct Frame* f);
int sea_sign(int sign, int x, int y, int z);
void sea_signal(int name, int on);
void sea_beast(struct Beast* b, int what);

void wood_begin(void);
void wood_tick(void);
void wood_draw(struct Frame* f);
int wood_sign(int sign, int x, int y, int z);
void wood_struck(int x, int y, int z);
int wood_meets(int* at);
void wood_signal(int name, int on);
void wood_beast(struct Beast* b, int what);

void house_begin(void);
int house_step(void);
/* Where HELLO leads when the goals of the region do not know better; 0: they do. */
int house_goal(int* x, int* y, int* z);
int halls_goal(int* x, int* y, int* z);
int shaft_goal(int* x, int* y, int* z);
void house_tick(void);
void house_draw(struct Frame* f);
int house_sign(int sign, int x, int y, int z);
int house_self(int sign);
void house_signal(int name, int on);
void house_beast(struct Beast* b, int what);

void small_begin(void);
void small_tick(void);
void small_draw(struct Frame* f);
int small_sign(int sign, int x, int y, int z);
int small_self(int sign);
void small_signal(int name, int on);

/* Fill in region_file. */
void files_ready(void);
/* Helpers for them. */
/* Whether a name (an offset) is this word. */
int named(int name, char* word);
/* Tell everything of this name. */
void tell_named(char* word, int on);
/* Everybody loads the region's file: crew.c on the machine, the test programs on theirs. */
int region_take(char* path, int dark);

#endif
