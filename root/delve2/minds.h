#ifndef MINDS_H
#define MINDS_H
#include "game.h"
#include "body.h"
#include "figures.h"

/* The minds of the creatures, by the place they belong to: b_mine.c, b_halls.c, b_sea.c,
 * b_wood.c, b_house.c. Each kind has some of these functions; minds.c calls them.
 *
 * NAME_think   every tick while it is awake and free (beast_awake), and when it is dead,
 *              calm or an ally
 * NAME_answers its own answer to a sign: 1 it did something, 0 nothing happens, -1 what
 *              happens to everybody (beast_sign in beast.c)
 * NAME_armour  how many of so many blows from a place get through
 * NAME_silenced its sign was broken by its answer
 * NAME_adorn   what is drawn with it */

void dog_think(struct Beast* b);
int dog_answers(struct Beast* b, int sign, int by);
void porridge_think(struct Beast* b);
int porridge_answers(struct Beast* b, int sign, int by);
void bird_think(struct Beast* b);
int bird_answers(struct Beast* b, int sign, int by);
void bigdog_think(struct Beast* b);
int bigdog_answers(struct Beast* b, int sign, int by);
int bigdog_armour(struct Beast* b, int blows, int x, int y, int z);
void bigdog_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);
void gooddog_think(struct Beast* b);
int gooddog_answers(struct Beast* b, int sign, int by);
void lamplighter_think(struct Beast* b);
int lamplighter_answers(struct Beast* b, int sign, int by);

void soldier_think(struct Beast* b);
int soldier_answers(struct Beast* b, int sign, int by);
int soldier_armour(struct Beast* b, int blows, int x, int y, int z);
void soldier_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);
void answerer_think(struct Beast* b);
int answerer_answers(struct Beast* b, int sign, int by);
void answerer_silenced(struct Beast* b, int sign);
void precentor_think(struct Beast* b);
int precentor_answers(struct Beast* b, int sign, int by);
int precentor_armour(struct Beast* b, int blows, int x, int y, int z);
void precentor_silenced(struct Beast* b, int sign);
void precentor_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);
void verger_think(struct Beast* b);
int verger_answers(struct Beast* b, int sign, int by);

void fish_think(struct Beast* b);
int fish_answers(struct Beast* b, int sign, int by);
void bigfish_think(struct Beast* b);
int bigfish_answers(struct Beast* b, int sign, int by);
int bigfish_armour(struct Beast* b, int blows, int x, int y, int z);
void bigfish_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);

void moon_think(struct Beast* b);
int moon_answers(struct Beast* b, int sign, int by);
int moon_armour(struct Beast* b, int blows, int x, int y, int z);
void moon_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);
void tree_think(struct Beast* b);
int tree_answers(struct Beast* b, int sign, int by);
void sun_think(struct Beast* b);
int sun_answers(struct Beast* b, int sign, int by);
int sun_armour(struct Beast* b, int blows, int x, int y, int z);
void sun_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);

void guest_think(struct Beast* b);
int guest_answers(struct Beast* b, int sign, int by);
int guest_armour(struct Beast* b, int blows, int x, int y, int z);
void gown_think(struct Beast* b);
int gown_answers(struct Beast* b, int sign, int by);
void horse_think(struct Beast* b);
int horse_answers(struct Beast* b, int sign, int by);
int horse_armour(struct Beast* b, int blows, int x, int y, int z);
void mother_think(struct Beast* b);
int mother_answers(struct Beast* b, int sign, int by);
int mother_armour(struct Beast* b, int blows, int x, int y, int z);
void mother_silenced(struct Beast* b, int sign);
void mother_adorn(struct Frame* f, struct Beast* b, int x, int y, int z);

/* What several of them do alike (minds.c). */
/* Lying dead: the movement `anim` once, then still; gone after a while if `fades`. */
void mind_dead(struct Beast* b, int anim, int fades);
/* Fighting for the player: towards the nearest enemy, a blow every second. Returns that one. */
struct Beast* mind_ally(struct Beast* b, int go, int strike, int blows);
/* Back to where it came from; 1 when it is there. */
int mind_home(struct Beast* b, int speed);
/* The next place of a walk (things "way" named after it), for those who go about. */
int mind_walk(struct Beast* b, int speed);

#endif
