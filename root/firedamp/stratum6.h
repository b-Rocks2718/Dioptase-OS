#ifndef FIREDAMP_STRATUM6_H
#define FIREDAMP_STRATUM6_H
#include "land.h"
#include "hero.h"
#include "beast.h"

/* What the parts of the Salt Cathedral know of each other.
 *
 * Its map has things of its own; places are in characters, sizes in cells unless
 * something else is said:
 *
 *   iris x y quick id hue  a flower of crystal that opens in light of its hue: signal id is on while it does,
 *                         and for a moment after; without the moment if the word "quick" is there. Close
 *                         to light of any other hue it winces and says what it wants. Signal id + 32 is on
 *                         as long as it is shut and a door through which he has not gone yet waits for it.
 *                         With the word "any" it opens in whatever fire Wick comes along with, and takes its hue
 *   source x y hue way    a ray of light that never goes out: way is where to, in eighths of a turn, 0 to the
 *                         right, 2 down, 4 to the left, 6 up
 *   slab x y bowls id n   a door of crystal, open while signals id .. id + n - 1 are on; once Wick has
 *                         gone through it stays open, and if it takes several signals as soon as it is. It
 *                         wears beads in the hues of the flowers and plates that send them; the word "bowls"
 *                         is for blue ones, where bowls do, and "clear" for one that shows what is behind it.
 *                         What it says to key E while it is shut is the map's line "say slab-id ...", or else
 *                         only that its beads are cold
 *   hatch x y bowls id n  the same in a floor, with a line "say hatch-id ..."
 *   plate x y id          signal id is on while Wick or his echo stands on it
 *   grille x y w h        golden bars, which lie or stand: spits fly through them, and what creeps along the
 *                         ground goes through below those that stand
 *   pane x y mirror w h   clear crystal: solid, but light and sight go through; with the word it is the glass of the mirror
 *   cut x y w h           empty space with exact edges
 *   fill x y name w h     "salt", which is loose, or "dirt", with exact edges
 *   veil x y name w h     another wall ("curtain", "pale") for w x h characters
 *   mirror x y w h        what is above is copied, upside down, to below: w characters, and h cells down to
 *                         the pane that is put between
 *   crystals x y name n h  n crystals that grow apart, the tallest h cells high, of salt that is "rose",
 *                         "lilac", "teal", "white" or "gold"
 *   hanging x y name n h  the same, down from the ceiling
 *   shards x y name n h   standing again, but only as a picture on the wall
 *   spire x y name h      one crystal, h cells high, that a song can burst; it is whole again after a rest
 *   lancet x y w h        a tall window to the far view; x is its middle, y its sill
 *   glass x y w h         a window in the floor that does not bear Wick; there can be only one
 *   candle x y again w h  of wax, w x h cells: it takes the hue of the fire that lights it, and burns down;
 *                         with the word "again" it is whole once more after a while
 *   echo x y w h          in w x h characters Wick has an echo
 *   pedals x y id         ten of them, of the organ; signal id is on when the psalm has been played. Once two
 *                         lamps burn the echo plays it but for the last note, Wick adds that, and what they play
 *                         together breaks
 *   disc x y w            glass in the floor before the organ, w cells wide
 *   bubble x y id         a ball of clear crystal around a warm stone; signal id bursts it, and the stone falls down to
 *                         the pedals
 *   farewell x y w id     in these w characters the echo leaves Wick when lamp 1 burns: it steps out of him, goes through
 *                         the door of crystal at their right end, and waits for him before the organ. Signal id opens
 *                         that door
 *   blue x y how to late  the echo is there, blue, and runs to column `to` when somebody comes: "runs", or
 *                         "digs" down through what is loose there, or "stays" until the hearth burns; with
 *                         late 0 only before Wick has found sulphur, with 1 only after that
 *
 *   late x y n id         hint n for whoever has been around for a long while and has not done what signal id belongs to
 *                         (see glass_solved)
 *   stage x y w h         a hall with its corner at x, y that is seen as a whole while Wick is in it
 *
 * two creatures that are none:
 *
 *   foe x y harp id       asks to be answered; then signal id is on
 *   foe x y turner way to  a crystal that sends on the ray that falls on it: `way` is where to, as for a source.
 *                         With each touch it turns by an eighth, and once it has been lit and has stood in the
 *                         way `to` it stands like that when the stratum is entered again
 *
 * and two more that nobody needs to get on:
 *
 *   foe x y horn n        a horn of brass that says back what was sung to it while it cooled, once fire has made it hot;
 *                         the first time n embers come out of it
 *   foe x y chime n       a splinter in the picture "decor-f" that hums back the note of any fire; for three different
 *                         ones it gives n embers
 *
 * Each part has some of the same functions, which stratum6.c calls at the moments that
 * strata.h describes: init, dress, enter, steer, tick, draw, rest. "clear" forgets the
 * map that was here before, and "thing" returns 1 if a thing of the map was meant for
 * this part.
 */

/* May a thing say now what it wants? One text at a time: not while another is to be read. If it may, no hint comes until
 * its words have been read. */
int nave_may_say(void);

/* Fire does nothing to a part of a riddle: a hit on these w x h cells from (x, y) on is only to be heard; key E says what it
 * is (sight.h). number: of the thing on the map that it belongs to, if it is gone once that is done, or -1. */
void nave_shrugs(int number, int x, int y, int w, int h);

/* ---- What it is built of: stratum6_salt.c ---- */

void salt_clear(void);
void salt_tick(void);
void salt_draw(void);
void salt_rest(void);
int salt_thing(struct Thing* t);

/* The crystals that stand alone, from 0 on: the middle of one, 1/256 cells. Returns 1
 * if it is whole, 0 if it has burst or is about to, -1 if there is no such number. And: it
 * begins to ring with a note, and bursts after a moment. */
int salt_spire(int i, int* x, int* y);
void salt_burst(int i, int hue);

/* What creatures of salt are drawn in (skin.h): white, rose, lilac, dark. 40-55 are the echo's. */
#define SKIN_SALT (SKIN_BEASTS + 16)

/* A cell of crystal: kinds of salt, and the sides of a crystal. */
#define SALT_ROSE 0
#define SALT_LILAC 1
#define SALT_TEAL 2
#define SALT_WHITE 3
#define SALT_GOLD 4
#define SALT_LIGHT 0
#define SALT_MAIN 1
#define SALT_DARK 2
#define SALT_EDGE 3
int salt_cell(int kind, int part);

/* The colour of the present palette that comes closest to a tone (look.h) and leans
 * as wanted, and does not shine. It looks at all of them: for finding colours
 * once. */
int salt_closest(unsigned tone, int lean_x, int lean_y);

/* Put a cell while the world is built; and w x h cells of clear crystal; and a window that lies in a
 * floor, of a material: coloured glass between strips of brass. */
void salt_put(int x, int y, int cell);
void salt_pane(int x, int y, int w, int h);
void salt_window(int x, int y, int w, int h, int mat);

/* ---- Light as a key: stratum6_light.c ---- */

void glass_init(void);
void glass_clear(void);              /* no devices: before a map is built */
int glass_thing(struct Thing* t, int number);
void glass_enter(void);
void glass_rest(void);
void glass_tick(void);
void glass_draw(void);

/* A door of crystal that is shut is asked what opens it: its beads blink, and the map shows where that is. The one beside
 * which key E is pressed says it, too (NULL: there is none); the one that Wick's fire has hit at this cell only rings, and
 * then 1 is returned (strata.h). */
char* glass_ask(void);
int glass_knock(int x, int y);

/* A breath goes to a place (1/256 cells): all candles within `far` cells of it are
 * out. What is left of them can be lit again. */
void glass_blow_out(int x, int y, int far);

/* Is there nothing firm between two places (cells) that stops light? */
int glass_clear_way(int x0, int y0, int x1, int y1);

/* Whether what a signal belongs to has been done. That of a flower goes off again: there it is only when he is through the
 * door that waits for it, or when that has opened if it waits for several at once. */
int glass_solved(int id);

/* A ray of dust between two places (cells) in which light of a hue shows. */
void glass_ray(int x0, int y0, int x1, int y1, int hue, int strong);

/* A bead in a ring of brass, in place and size as doors wear them for 256: dull or burning, or for hue -1 only the
 * ring. */
void glass_bead(int x, int y, int hue, int lit, int size);

/* ---- What answers: stratum6_echo.c ---- */

void echo_init(void);
void echo_dress(void);
void echo_clear(void);
int echo_thing(struct Thing* t, int number);
void echo_rest(void);
void echo_tick(void);
void echo_draw(void);

/* Where the echo is to be seen, 1/256 cells; 0 if there is none. */
int echo_at(int* x, int* y);

/* It has just done something for Wick that he could not have done alone. */
void echo_helps(void);

/* What it is doing: nothing, or what Wick did; from ECHO_ACTS on it goes its own
 * way, and stratum6_organ.c moves it. */
#define ECHO_NONE 0
#define ECHO_FOLLOWS 1
#define ECHO_ACTS 2
extern struct Hero echo;
extern int echo_state;
void echo_go(int state);
void echo_appear(int x, int y);
void echo_vanish(void);
void echo_wear(int hue);             /* the fire it carries */

/* ---- The light behind the walls: stratum6_sky.c ---- */

void sky_enter(void);
void sky_tick(void);

/* For as long as it is said in every tick: the far view takes on a hue, by 0..256,
 * and is darker by so many sixteenths of an octave. */
void sky_want(int hue, int strong, int dim);
void sky_draw(void);                 /* salt dust in the air */

/* ---- The organ, and the echo on its own ways: stratum6_organ.c ---- */

void organ_clear(void);
int organ_thing(struct Thing* t, int number);
void organ_rest(void);
void organ_tick(void);
void organ_draw(void);
int organ_knock(int x, int y);       /* Wick's fire has hit a cell: does the glass in the floor ring? */
int organ_echo_free(void);           /* it goes its own way or has done so: only a reflection is left of it */
int organ_farewell(void);            /* it is leaving him just now: nothing else is to be offered or said */
int organ_psalm(int i);              /* the hue of a note of the psalm, from 0 on; -1 after the last */

/* ---- The harp: stratum6_harp.c ---- */

void harp_init(void);
void harp_clear(void);               /* it has not played yet, and nothing has come back */

/* What key E does beside it, and where to write that; or NULL. With now it does it. As strata.h has it for a riddle. */
char* harp_asked(int now, int* x, int* y);

/* ---- The horn and the splinters: stratum6_song.c ---- */

void song_init(void);
void song_clear(void);               /* the horn is cold, and the psalm of the last mass is in it */

/* ---- What somebody yields to ---- */

#include "sign.h"

/* ---- Creatures: stratum6_foes.c ---- */

void foes_init(void);
void foes_dress(void);
void foes_clear(void);
void foes_tick(void);
void foes_draw(void);

/* The note of each hue, as a pitch for SFX_CHOIR; and the hues from the lowest to
 * the highest, 0..6, which is also their order in the rainbow. */
int foes_note(int hue);
int foes_rainbow(int i);

void foes_quiet(void);               /* all rings are gone */

/* Is a lamp at a place (1/256 cells) the light of somebody who sings? */
int foes_shines(int x, int y);

/* The only hue that hurts it, if it is a cantor; else -1. */
int foes_yields(struct Beast* b);

/* A nova has just answered here: no song gets in. */
int foes_answered(int x, int y);

/* Splinters of crystal and porcelain; salt is 0 white .. 3 dark. */
void foes_shatter(int x, int y, int count, int speed, int salt);

/* A ring of sound: it runs outwards from a place (1/256 cells), beginning `from`
 * cells away from it and reaching `reach` cells, until something firm stops it,
 * and hurts Wick where it passes him. With a force it breaks what is not harder
 * (edit.h) and shoves salt aside. */
void foes_ring(int x, int y, int from, int reach, int speed, int hue, int points, int force);

/* Something of a hue that came from a place (1/256 cells) has just hurt Wick: he shall see what it was. */
void foes_wound(int x, int y, int hue);

/* The players for tests (tools/host) are to see what comes no better than people do: only when it has been on its way for so
 * many ticks, or up to half as many more, and of a hundred such things so many never. Everything that can hurt Wick gets a
 * number, on which that depends: the notes of one volley have the same. */
extern int foes_late;
extern int foes_misses;
int foes_number(void);
int foes_sees(int number, int age);

/* How much it would hurt to be at a place (1/256 cells) so many ticks from now, as far
 * as somebody can see it coming who watches the rings; the Choir's notes and hands;
 * or the echo. */
int foes_danger(int x, int y, int ticks);
int choir_danger(int x, int y, int ticks);
int echo_danger(int x, int y, int ticks);      /* it goes where Wick has gone */

/* The hue that whoever sings now yields to, or -1; if `early` also of whoever still draws breath for it. */
int choir_yields(int early);

/* Fire of a hue has met somebody at a place (1/256 cells) who does not yield to it: it flies back to Wick. */
void choir_returns(int hue, int x, int y);

/* What flies out of a mouth, in the way of its hue: to where Wick is, from a place (1/256 cells). So many ticks before that it
 * begins and can be heard; then needles of light close on the place, as long as there are ticks left. */
#define CHOIR_GATHERS 24
int choir_gathers(int hue);          /* returns that number */
void choir_needles(int x, int y, int ticks, int hue);
void choir_spits(int hue, int x, int y);
void choir_drips(int hue, int x, int y);       /* only one bead, which falls straight down */

/* The salt that hangs above whoever has been hit with another shakes for so many ticks more: how far it is off its place
 * now, 1/256 cells. */
int choir_shakes(int ticks);

/* ---- Statues in the wall: stratum6_still.c ---- */

/* Reserve the memory for their pictures. */
void still_init(void);

/* The hall is ready, and the middle of its floor is at (x, y), cells. moves are those
 * of the three looks, whose first pose is taken; wheel is the part behind their
 * heads that is made of spokes instead. */
void still_enter(int x, int y, int* moves, int wheel);
void still_clear(void);
void still_tick(void);

/* From now on statue i (0..6) stands in the wall with its neck at (x, y), 1/256
 * cells; or no longer. That takes a few ticks, and as long as still_shows says 0 it
 * has to be drawn by whoever moves it. */
void still_put(int i, int cast, int x, int y, int turned);
void still_take(int i);
int still_shows(int i);

/* ---- What the seven sing together: stratum6_arcade.c ---- */

/* A song begins to come: a thread between two walls and above the ground (cells) swings wider and wider in arches, `wide`
 * cells from crown to crown, one of them above Wick, and after so many ticks it hurts whoever is under one. */
void arcade_begin(int left, int right, int floor, int hue, int wide, int warns);
int arcade_rests(void);              /* there is none now, or no longer */
void arcade_clear(void);
void arcade_tick(void);
void arcade_draw(void);

/* For the players for tests, as foes_danger; and the nearest place to x, cells, where the thread lies still, or -1 as long
 * as they see none. */
int arcade_danger(int x, int y, int ticks);
int arcade_still(int x);

/* ---- The Choir and its novice: stratum6_choir.c ---- */

void choir_init(void);
void choir_dress(void);
void choir_clear(void);
void choir_enter(void);
void choir_steer(void);              /* before Wick moves */
void choir_tick(void);
void choir_draw(void);

#endif
