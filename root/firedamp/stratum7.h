#ifndef FIREDAMP_STRATUM7_H
#define FIREDAMP_STRATUM7_H
#include "land.h"
#include "hero.h"
#include "beast.h"

/* What the files of the Damp share with each other. Everything here runs in the
 * main process. Places are in cells unless it says otherwise.
 *
 * The stratum is a great hall with a rose window of eight dead petals. Eight
 * trials lie around it, and each gives one colour back to the world: a petal
 * lights up, and the gloom that fills the hall sinks and uncovers the next
 * doors. */

/* Creature colours of this stratum, SKIN_BEASTS on. */
#define C_TWIN (SKIN_BEASTS)         /* 16: whoever wears Wick's shape: 8 of the skin, eye, pupil, 6 of the throat */
#define C_PETAL (SKIN_BEASTS + 16)   /* 8: glass without its colour, dark to light, two by two */
#define C_INK (SKIN_BEASTS + 24)     /* 4: liquid dark with a rim of cold blue */
#define C_CLOTH (SKIN_BEASTS + 28)   /* 4: Marl's apron, dark to light */

/* Signals that are always sent: SIGNAL_HUE + n while the colour of hue n is back. */
#define SIGNAL_HUE 1
/* Others by which the doors of the map know what they say, see tools/map7.py: */
#define SIGNAL_GEMS 10               /* the colours of the gems beside the foundry's door are back */
#define SIGNAL_KEPT 40               /* all lights of the gallery burn */
#define SIGNAL_WARM 43               /* the little ones sit by the fire */

/* ---- Colours, stratum7.c ---- */

/* Has a colour come back to the world, and how many have? */
int hue_is_back(int hue);
int hues_back(void);

/* The trial that keeps a colour is over: the glass it hangs in opens. */
void hue_free(int hue);

/* Something that has kept one from afar is out, at that place (1/256 cells): the light that it leaves flies over to the
 * glass, and there some of the fingers let go. */
void drop_paid(int hue, int x, int y);

/* The one that no glass keeps is given to him by whoever had it, at that place (cells). */
void hue_give(int hue, int x, int y);

/* Is one on its way to the rose just now? */
int home_is_on(void);

/* The note of a hue, as a pitch of SFX_BELL: all eight are a scale. */
int hue_note(int hue);

/* A hint of this stratum, by the number the map would give it, in place of the one before; one that cannot wait, after
 * which the one before comes again (0: it has not been written, because it is too soon for that in this fight); it is over
 * without his doing anything for it, so it goes once he could have read it; and one that belongs to the story and is
 * written in any case. */
void damp_hint(int number);
int damp_warn(int number);
void damp_past(int number);
void damp_story(int number);

/* He has found out what the hint of that number says: it goes, and the map does not give it any more. */
void damp_learnt(int number);

/* Nothing down here explains itself to whoever has only just come: that is for the eye and the ear. But nobody has to try the
 * same in vain for ever. Called whenever he does, with what he does within a second as one try, this gives the hint of
 * that number with every `most`-th of them. */
void damp_fails(int number, int most);

/* Something takes no harm from his fire: it flares up in the colour of the one that it wants, and rings in the note of
 * that colour. Place in 1/256 cells. After some volleys in vain damp_refuses also hangs the crystal of that hue over it. */
void damp_flares(int x, int y, int hue);
void damp_refuses(int x, int y, int hue);

/* He is where the goal of that name ("goal-N", land.h) has to be done: what Marl says about it he hears on the map,
 * and also unasked if he needs very long. Holds for one tick. */
void damp_stays(char* goal);

/* ---- The dark, stratum7_dark.c ---- */

/* Its breath: -256 when it is all out and the pools are at their lowest, 256 when
 * they are at their highest. */
int dark_breath(void);

/* Things of the map it knows:
 *
 *   pool x y w h word         gloom lies here: upper left corner, and size. It rises to the upper
 *                             edge with every breath and sinks again: by 12 cells, by 4 if the word is
 *                             "calm" and by 30 if it is "wild". It comes back where there is no light.
 *                             If the word is "flood" there is none until dark_tide says so, and if it is
 *                             "sleeps", only while somebody feeds it: see dark_feed
 *   level x y n               once n colours are back, the gloom of the pool around this place goes no
 *                             higher than y
 *
 * dark_begin forgets those of the last world; dark_thing returns 1 for its own;
 * dark_enter finishes them when the world stands. */
void dark_init(void);
void dark_begin(void);
int dark_thing(struct Thing* t, int number);
void dark_enter(void);
void dark_tick(void);
void dark_draw(void);

/* The gloom of the pool "flood" rises, or sinks, until it is so many cells deep.
 * The pool around a place falls dry for good. */
void dark_tide(int rows);
void dark_dry(int x, int y);

/* Somebody lives in the pool at a place: for the next moments its gloom goes, slowly, to
 * so many rows above its bottom, and gives way only to the brightest light. */
void dark_feed(int x, int y, int rows);

/* It is day: one pool after the other falls dry, one at every call, and no eyes are
 * to be seen in the dark any more. Returns 1 once that is done. */
int dark_day(void);

/* A pair of eyes opens at a place, 1/256 cells, if it is dark there. */
void dark_stare(int x, int y);

/* The first row of gloom at or below a place, at most so many rows down, or -1. */
int dark_surface(int x, int y, int most);

/* The salamander's colours for whoever has only his shape; and its head turns to
 * look at a place (1/256 cells), for one that hero_follow moves. */
void dark_dress(struct Hero* h);
void dark_look(struct Hero* h, int x, int y);

/* A speck of light on a cell, added to what is there. */
void dark_dot(int x, int y, unsigned tone);

/* What a light at (x, y), 1/256 cells, leaves on still water below it. strong is
 * how many sixteenths of an octave brighter than usual. */
void dark_shine(int x, int y, int hue, int strong);

/* No reflections and no eyes in the dark for now: something is being told. */
extern int dark_quiet;

/* ---- Lights that can be drunk, stratum7_lights.c ---- */

/* Things of the map it knows:
 *
 *   watch x y word id         a watch light, a glass on a stand: any fire of Wick's lights it, and it burns on
 *                             until something drinks it. Signal id is on while it burns. With the word
 *                             "round" it burns already when he comes
 *   dial x y                  the clock of the vigil: its hand goes round once
 *   vigil x y w h             the room whose watch lights have to be kept: see lights_watch
 *   brood x y n               as long as something burns not too far from here, gloomlings come out of this
 *                             place, or out of the gloom below it: up to n at once
 */
#define WATCH_FULL 170               /* what there is to drink in a watch light: ticks one gloomling takes */
void lights_begin(void);
int lights_thing(struct Thing* t, int number);
void lights_enter(void);
void lights_rest(void);
void lights_tick(void);
void lights_draw(void);

/* The nearest thing that burns by itself within so many cells of a place (1/256
 * cells): a watch light, a brazier, a flare that has stuck. Returns a number for
 * it, or 0. */
int light_near(int x, int y, int range);

/* Where it is (1/256 cells) and in what hue it burns. Returns 0 when it is out. */
int light_where(int light, int* x, int* y, int* hue);

/* Take so many ticks off its life. Light it again, if it is a watch light. */
void light_drink(int light, int ticks);
void light_feed(int light, int hue);

/* What burns at a place (cells) warms him while he is beside it, and is none the less for that; and it calls him when he needs
 * it. An ember always gets its flame back; a flame only grows while there is no fight, or else none beside a light could
 * be lost. */
void light_warms(int x, int y, int hue);

/* The n-th of the lights that burn from the beginning, or 0; and where the n-th of those is that have gone out since (cells),
 * returning 0 if there are not so many. */
int light_round(int n);
int light_out(int n, int* x, int* y);

/* How far the watch has got, 0 .. 256. */
int lights_watched(void);

/* ---- The rooms, stratum7_rooms.c ---- */

/* Things of the map it knows are listed there. */
void rooms_init(void);
void rooms_begin(void);
int rooms_thing(struct Thing* t, int number);
void rooms_rest(void);
void rooms_steer(struct Pad* pad);
void rooms_tick(void);
void rooms_draw(void);

/* Does light of the train fall on this place (cells)? It shines where its rails are, and once it has come home they stay. */
int rooms_train_shines(int x, int y);

/* So many of the white flowers are open now. */
int rooms_flowers(void);

/* He has asked with E, and nothing else has answered: what waits here for fire of one colour shows which one. */
void rooms_asked(void);

/* The ledges of the last hall, those of the groups whose bits are set, are
 * remembered now; the others are forgotten. rooms_break: something goes through
 * them within r cells of x, and there is a hole for a while. */
void rooms_remember(int groups);
void rooms_break(int x, int r);

/* ---- Those who live there, stratum7_foes.c ---- */

void shadows_init(void);
void shadows_dress(void);
void foes_begin(void);
void foes_rest(void);
void shadows_draw(void);

/* A tick of the day: nobody hunts any more, and the eyes only look after him. */
void foes_day(void);

/* A bit for each watching eye that is out, by the number the map gives it: of those that keep deep blue also from an earlier
 * day, of all others since the last rest. */
int foes_eyes_out(void);

/* ---- The long walk, stratum7_walk.c ---- */

/* Things of the map it knows are listed there. */
void walk_init(void);
void walk_begin(void);
int walk_thing(struct Thing* t, int number);
void walk_enter(void);
void walk_rest(void);
void walk_tick(void);
void walk_draw(void);

/* What the door at the end of the gallery says to whoever asks it. */
char* walk_door_wants(void);

/* ---- Where the egg lay, stratum7_nest.c ---- */

void nest_init(void);
void nest_front(void);

/* ---- Whoever has Wick's shape, stratum7_twin.c ---- */

void twin_init(void);
void twin_begin(void);
int twin_thing(struct Thing* t, int number);
void twin_rest(void);
void twin_tick(void);
void twin_draw(void);

/* Where is whoever has run off with the last colour, cells? 0 as long as nobody has. */
int twin_where(int* x, int* y);

/* What key E does while that one waits somewhere for him: see riddle in strata.h. */
char* twin_calls(int now, int* x, int* y);

/* ---- The last hall, stratum7_shape.c ---- */

void shape_init(void);
void shape_begin(void);
int shape_thing(struct Thing* t, int number);
void shape_enter(void);
void shape_rest(void);
void shape_tick(void);
void shape_draw(void);

/* ---- Marl's chair, stratum7_chair.c ---- */

void chair_init(void);
void chair_draw(void);

/* By day the mirror shows another's fire around whoever stands at x (1/256 cells): so many cells to either side, `most` at
 * the most. It ends before Marl's corner and before the last hearth when that burns, which are alike on both sides. */
int chair_other(int x, int most);

#endif
