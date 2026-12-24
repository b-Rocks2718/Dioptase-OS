#ifndef FIREDAMP_THING_H
#define FIREDAMP_THING_H
#include "land.h"

/* Everything that stands and hangs in a stratum and does something, by the map's
 * list of things (land.h). Places are in characters of the map. What stands is
 * put on the first firm ground below its place, starting one character above it;
 * what hangs goes up to the first firm ceiling in the same way.
 *
 *   start x y                 where Wick comes in
 *   lamp x y n                the Stokers' lamps, 0..2: all three open the gate
 *   gate x y n                0 the way to the boss, opened by three lamps; 1 the way on when
 *                             it is beaten; 2 the way down when the hearth burns; 3 open, but it
 *                             shuts behind Wick for as long as the boss lives
 *   arena x y w h             the boss's room: upper left corner, and its size
 *   boss x y name             where the boss appears when Wick comes into the arena
 *   stand x y                 where Wick begins when the boss alone is fought (rival.h,
 *                             deep.h); without one it is before gate 3
 *   hearth x y                burns again when the boss is beaten
 *   way x y n                 leads to stratum n
 *   tube x y line             a speaking tube; line is a name of tools/script.py
 *   tablet x y n              text n (0..5) of the stratum, words.c
 *   cache x y n               n embers
 *   tally x y n               a Stoker's tag, TALLY_ in game.h
 *   altar x y hue             a new salt
 *   shrine x y form           a new form
 *   gift x y n                0 dash, 1 leap in the air, 2 burrowing, 3 gliding
 *   heart x y id              more flame for good; with a signal (below) it is only there once that is on
 *   hint x y n [l]            below 20 the keys KEYS_ n of teach.h hang over Wick here until he has pressed them; from 20 on
 *                             line n - 20 of the stratum's own (strata.h), for whoever has been about here for more than a
 *                             minute and has not found it out. With l only while lamp l - 1 does not burn
 *   foe x y name              an enemy; it is there again after a rest
 *   nest x y name n           lets out enemies, at most n at a time, until it is destroyed
 *   stamp x y name            a prop of the look; stampm: mirrored
 *   hang x y name             the same from the ceiling; wall x y name: centred, no floor needed
 *   lantern x y n             hangs on a chain of n x 4 cells; falls and burns when it is hit
 *   callbell x y n            a bell that hangs from the ceiling and rings, note n of 0..4; it opens nothing
 *   keg x y, barrel x y       black powder; oil
 *   light x y hue n           a light that is always there; n: how many blocks it reaches
 *   niche x y                 a small fire in a niche that is painted on the wall there: it leaps over to Wick
 *                             when he comes by with less than he could have, and after a while it burns again
 *   vent x y material n id    lets out n cells of it each time; only while signal id is on, if there is one
 *   drain x y id r            sucks in what is loose or liquid within r cells while signal id is on
 *
 * A fight behind bars, with foes in waves:
 *   brawl x y w h             the room: upper left corner, and its size. It begins when Wick is well
 *                             inside, and is over for good when the last foe of the last wave is dead. If he
 *                             has got out before the bars were down it is called off, and begins anew with him
 *   wave x y name n more      a foe that comes out of the dark in wave n = 1, 2 ... of the room it is in; with 128 in
 *                             more only where a fight may ask for more (game_bites), the rest of it is the foe's own
 *   bars x y n                0 shut while the fight lasts; 1 shut until it is won. They stand in the
 *                             room, or up to two characters outside of it
 * As long as such a fight lasts signal 63 is on.
 *
 * Signals 1..63 connect what is switched with what it moves. A switch and the door it
 * works bear the same plate, and the first time the picture goes there to look:
 *   lever x y id [1]          switched on by a blow or by E, for good; with 1 it has a spring and goes back
 *                             when the stratum takes the signal away again
 *   bowl x y id hue           on when fire gets into it; only that hue if hue is not 0 (8 for carbon)
 *   coil x y id               on when green fire comes to it through metal
 *   eye x y id hue            on while it is brightly lit
 *   door x y id n             sinks into the ground when signals id .. id + n - 1 are on
 *   zone x y id r             on for good when Wick comes within r characters
 *   sign x y id [n]           the plate of a signal, on the wall, green while that is on. With n = 1 .. 12 (data/all.fig, not
 *                             the bell, 3) the signal has that plate, whatever switches it
 *
 *   hum x y loop r            is heard within r characters, loudest at its place: a loop of sound.h, 6 for a
 *                             machine, 5 for a draught
 *
 *   goal x y id               something the story wants done, beside the thing it is about: in the order of the
 *                             map the draught leads from one to the next (draught.h). With an id it is about that
 *                             signal instead, and done as soon as it has been on. "goal x y 0 id" comes before
 *                             those after it for as long as signal id is on
 *   frame x y w h             a room that is a picture: as long as Wick is in it the camera shows nothing
 *                             outside of it, if it is larger than the screen, or else its middle; not during a fight
 *                             behind bars, which has a picture of its own
 */

#define SIGNALS 64
#define SIGNAL_FIGHT 63

/* Register what can be hit among them. Once. */
void thing_init(void);

/* Put props into the world that is being built, between land_rows and
 * land_finish. */
void thing_build(void);

/* The world is ready: remember what was done here before. */
void thing_enter(void);

void thing_tick(void);
void thing_draw(void);
/* The warm stones that wait for a signal. Whoever lets go of one draws it, for it lies in front of him. */
void thing_draw_stones(void);

/* After a rest the enemies are back. */
void thing_rest(void);

/* If a fight behind bars goes on: the place (cells) where he last stood before he went
 * in. Returns 0 if there is none, or no such place. */
int thing_outside(int* x, int* y);

/* A creature of the map has died: it stays away until the next rest. */
void thing_fell(int thing);

/* Those of a kind of things ("lantern") between two columns, cells, that have fallen are there
 * again. Returns how many that are. */
int thing_again(char* kind, int from, int to);

/* How many foes are still to come or to be beaten where Wick is shut in; 0 if he is not. */
int thing_left(void);

int thing_signal(int id);
void thing_send(int id, int on);

/* The place (cells) of the first thing of a kind with this value, or of any if
 * value is -1. Returns its number, or -1. */
int thing_find(char* kind, int value, int* x, int* y);

/* What stands for thing number `thing` of the map (a warm stone, a tag, a light) is at another place, cells, until the
 * stratum is entered again: something has fallen, or been carried. */
void thing_moves(int thing, int x, int y);

/* The picture leaves Wick, who waits and cannot be hurt, shows a place (cells) for
 * some ticks, and comes back. Returns 0 if nothing comes of it, as in the middle of a
 * fight or while something else is shown. */
int thing_show(int x, int y, int ticks);
int thing_shows(void);                 /* it does that now */

/* A signal has come on that something of a stratum's own has switched. If the door it opens is out of sight the
 * picture goes there, once in a visit, and the door waits until it is seen. */
void thing_show_work(int id);

/* Something that can be used and has not been yet: once in a while it catches the
 * light, also in the dark. To be called every tick; seed keeps neighbours apart. */
void thing_glint(int x, int y, int seed);

/* A flame as it burns on lamps and in bowls, made of balls, with its foot at a place: all in 1/256 cells. The seed keeps
 * neighbours from flickering together. */
void thing_flame(int x, int y, int size, int hue, int seed);

/* What hangs over whatever waits for a fire that stays: the ghost of its flame and that one's light, pale and blue as in
 * the corner of the screen. It breathes, and lets a cold spark go now and then. */
void thing_ghost(int x, int y, int seed);

/* The eye that is on the bars of a room for as long as somebody has to be fought in there, for whatever else only opens when
 * a fight is over. It is awake while one goes on. */
void thing_lock(int x, int y, int seed);

/* Here, and now: eight strokes in the colour of his fire close on a place, again and again, up to r cells from its
 * middle. For what a great one shows for a short while only, and what hurts it there. To be called for every picture
 * while that lasts. */
void thing_mark(int x, int y, int r);

struct Beast;

/* For a kind's `use` (beast.h). What cannot be moved by hand answers to the key E: what waits for fire of a hue, for as long
 * as its state is 0, with the crystal of that salt; and what has a text with that: `waits`, or `done` if its state is not
 * 0. Neither says by itself that it does so before he has sat still beside it for a while. */
char* thing_wants(struct Beast* b, int now, int hue);
char* thing_tells(struct Beast* b, int now, char* waits, char* done);
#define THING_PONDERS 70             /* ticks of that */

/* What key E would do here, as text for the screen, or NULL, and the place (1/256 cells) of
 * the upper end of what it would do it to; and do it. A riddle that only one stratum has
 * (strata.h, riddle) comes after props and creatures and before scenery and shut doors; what
 * a stratum says to E alone (ask) comes after them, and only if neither is there. */
char* thing_offer(int* x, int* y);

/* A scene goes on that nobody should hang a cap over: nothing is offered for one tick. */
void thing_hush(void);
void thing_use(void);

/* Wick's fire has hit something firm at a cell: if that is the metal of a door which is shut, it rings, and the
 * plates of what opens it light up. In a fight nothing answers, and while a great one lives only a
 * door near Wick. What only one stratum has may answer as well, of whatever it is made, see strata.h. */
void thing_knock(int x, int y, int mat, int hue);

/* What opens the door that he has last asked in this way: the nth place (cells) of a switch that is still off, from 0 on.
 * Returns 0 if there are no more, or if the door is open by now. */
int thing_opener(int n, int* x, int* y);

/* So many ticks more the door that waits for signals id .. id + n - 1 answers to whoever has hit it or asked it while it was
 * shut; 0: it does not. Meanwhile a stratum with plates of its own above its doors shows what is missing. */
int thing_answers(int id, int n);

/* A door that only one stratum has, and that waits for signals id .. id + n - 1, has been asked in the same way while it was
 * shut; or, with n 0, the one that was asked last of these is open now. */
void thing_asked(int id, int n);

/* Draw the plate of a signal, if a lever, a bowl or the like bears one, with its middle at a cell: for what a
 * stratum lets that signal open besides the doors. */
void thing_plate(int id, int x, int y);

/* The boss is dead: the way is free. */
void thing_boss_dies(void);
extern int thing_boss;               /* number in beasts, or -1 while none is there */

/* Do two words say the same? */
int thing_same(char* a, char* b);

#endif
