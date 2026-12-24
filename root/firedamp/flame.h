#ifndef FIREDAMP_FLAME_H
#define FIREDAMP_FLAME_H
#include "hero.h"

/* Wick's fire: its life, its light and its weapon. */

/* A fresh start in a stratum or at a lamp. */
void flame_reset(void);

/* One tick: what is around the hero kindles or drains the fire, and the keys
 * make it spit. special: its key is held; special_now: it has just been pressed.
 * aim_x, aim_y: where the mouse points, 1/256 cells, or 0, 0. */
void flame_tick(struct Pad* pad, int special, int special_now, int aim_x, int aim_y);

/* The fire grows by so many points. */
void flame_gain(int points);

/* It dwindles by so many sixteenths of a point, as in water: for what drains it
 * tick by tick. */
void flame_drain(int sixteenths);

/* The same where nobody would see at once why. For as long as that goes on, the bar beside the lantern flickers. */
void flame_drinks(int sixteenths);

/* The fire is hurt by something at (x, y). Returns 1 if it was. */
int flame_hurt(int points, int x, int y);

/* A blast throws the hero away from (x, y). */
void flame_throw(int x, int y, int speed);

/* What he hangs on trembles: whoever clings to a wall or a ceiling falls off, unless he
 * holds on (Shift). Returns 1 if he did. */
int flame_shaken(void);

/* Burn another salt, if it has been found; the next one that has been. */
void flame_hue(int hue);
void flame_next(int step);

/* The same for the special forms. */
void flame_form(int step);

/* How many ticks the last ember glows. */
int flame_last(void);

/* What a special costs now, points. */
int flame_cost(int form);

/* What a spit does now, points: grows with saved.heat. */
int flame_power(int hue);
int flame_power_at(int hue, int heat);  /* the same for a fire that is so hot */

/* What comes out of a mouth at (x, y) at an angle when a hue is spat: Wick's, or
 * that of somebody who spits like him. (vx, vy) is what it takes along of his
 * speed. */
void flame_shoot(int hue, int x, int y, int angle, int vx, int vy, int power, int big);

/* The braziers that stand around: number n (0 .. BRAZIERS - 1) has as many ticks
 * left to burn as is returned, 0 if there is none, and its fire is at (x, y) with
 * that hue. Something can drink from it: ticks are taken off its life. */
#define BRAZIERS 2
int flame_brazier(int n, int* x, int* y, int* hue);
void flame_brazier_drink(int n, int ticks);

/* Whether a burning brazier is within radius cells of this point. */
int flame_brazier_near(int x, int y, int radius);

/* How far around Wick a nova holds water off now, cells; 0 if none does. */
int flame_bubble(void);

/* What gives an ember its flame back and is no matter that burns, such as a lamp or a bit of flame that lies about, says
 * here where it is (cells), in every tick in which it would: then the ember is shown it like all else that burns. */
void flame_offer(int x, int y);

/* Is there something in the picture that would give an ember its flame back, and where (cells)? */
int flame_hope(int* x, int* y);

/* Light, and what stands around burning: draw it. */
void flame_draw(void);

#endif
