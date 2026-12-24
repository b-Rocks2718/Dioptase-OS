#ifndef FIREDAMP_DRAUGHT_H
#define FIREDAMP_DRAUGHT_H

/* The draught. Air moves through the mine towards what comes next, and when Wick
 * sits still, sparks of his fire drift along with it, and a light runs ahead of them:
 * whoever does not know where to go has only to wait a moment. If the way is shut
 * somewhere they stop there, before the first thing that has to be opened.
 *
 * What comes next is the first of the map's things "goal x y" that has not been done
 * yet. Each of them stands beside something that can be done: a lamp, a lever, an
 * altar, the upper left corner of a brawl ... (thing.h), or, with nothing beside it, is
 * done when Wick has been there. "goal x y id" is done once signal id has been on, whatever stands there. What only opens
 * the way to something that Wick keeps (a lamp, an altar, a shrine, a gift, a warm stone, a brawl, a gate, a hearth) counts
 * as done as soon as he has got to that. "goal x y 0 id"
 * comes before those after it for as long as signal id is on, and again whenever it is on again: for something that has
 * to be put right before one can go on, like a lake that stands too high for the next door.
 * Where it does not matter what is done first, goals next to each other bear words, "goal x y east": each word is a way of
 * its own, and the sparks lead to the nearest of what comes next on any of them. The first goal without a word after them
 * has to wait for all.
 * A map without any leads to its lamps, the gate, the hearth and the way on, in the
 * order in which they are in it. When a great one is fought alone (rival.h) nothing but
 * the way to its hall is asked for. */

/* Room for its tables; -1 if there is none. */
int draught_init(void);

/* The world of a stratum is ready, or Wick begins again somewhere in it. */
void draught_enter(void);

/* Once a tick; and the light the sparks give, once a picture. */
void draught_tick(void);
void draught_draw(void);

/* Does that light in the last picture (scene_lamp) come from one of the sparks? They only show the way: to whatever minds
 * fire they are none. */
int draught_shines(int x, int y);

/* These w x h cells cannot be passed at present, though nothing in them says so by itself: a grating, a current that is too
 * strong, wood too wet to burn. The way then leads around them, and if there is no way around, to
 * them and not through. Holds for one tick, so whoever says it does so every tick, wherever Wick is; up to 12. */
void draught_bar(int x, int y, int w, int h);

/* These will be free in a moment, because a door is opening: the way leads through them already. Holds for one tick, too,
 * and counts among the 12. */
void draught_opens(int x, int y, int w, int h);

/* Something has shut, or has opened without having said so before: the way is looked for again at once, for there may be a
 * shorter one. The old one is shown until then. */
void draught_anew(void);

/* What comes next has to be done right here, where Wick is just now: the sparks do not set out by themselves then. `what` is
 * what Marl says about it to whoever asks; with NULL that is the map's line about that goal. Holds for one tick as
 * well. */
void draught_stays(char* what);

/* The mine stands still behind the map, but the search for the way goes on: once a picture of it. Returns 1 when another
 * way has been found. So whoever opens the map right after something else has opened sees where that leads. */
int draught_ponder(void);

/* The way there from where Wick is, for the map: up to `most` characters of it, row * MAP_W + column each, as far as the
 * first thing that is shut. Returns how many, 0 if no way is known. */
int draught_way(unsigned short* out, int most);

/* What Wick has to burn or dig away to get from a character of that way to the next one: the material, or AIR. */
int draught_digs(int at);

/* What Marl says has to be done where the draught leads to now, for whoever asks on the map: the map's line
 * "say goal-N ..." about that goal, or what draught_stays has said. NULL if there is none. */
char* draught_advice(void);

/* The place (cells) of the goal that is about that signal. Returns 0 if there is none. */
int draught_place(int signal, int* x, int* y);

/* The same goal is about somebody who moves about, and who is there now (cells): from now on the way leads to that place. */
void draught_moves(int signal, int x, int y);

/* On the floors of the deep shaft it leads to the lift, or to whatever else he wants to get to first: a thing by its number
 * on the map, or -1 for the lift again, as it is once that has been used. And what it is now. */
void draught_aim(int thing);
int draught_aimed(void);

/* For tests: the place the draught leads to, in cells, and how many characters of the
 * map it is away along the way. Returns 0 if there is nothing more to do, 1 if there is
 * a way, 2 if there would be one through what is still shut, 3 while it is not known or
 * if there is none. */
int draught_leads(int* x, int* y, int* far);

#endif
