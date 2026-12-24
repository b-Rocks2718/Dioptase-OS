#ifndef FIREDAMP_STRATUM4_H
#define FIREDAMP_STRATUM4_H
#include "beast.h"
#include "land.h"

/* The Rime Vaults are in four files: stratum4.c has the cold and holds the rest
 * together, stratum4_ice.c bells, icicles, braziers and what becomes of the
 * frozen, stratum4_beasts.c the creatures, stratum4_tam.c Tam. All of it runs in
 * the main process. */

/* Colours of what is drawn from balls here, from SKIN_BEASTS on. */
#define C_BRONZE SKIN_BEASTS         /* 4: a bell, dark to light, and its worn rim */
#define C_RIME (SKIN_BEASTS + 4)     /* 3: ice on things, shadow to glint */
#define C_BOWL (SKIN_BEASTS + 7)     /* 3: iron of a brazier, dark to light, and its copper band */
#define C_SNOW (SKIN_BEASTS + 10)    /* 3: snow that is thrown, shadow to light */

/* ---- stratum4.c ---- */

/* Something that burns is close to Wick: the cold lets go of it for a while. */
void rime_warms(void);

/* Something very cold is at Wick in this tick: it gets so much colder, and no
 * fire near by helps against it. */
void rime_chill(int more);

/* Something makes the place where Wick is as draughty in this tick as a cave (1)
 * or the open (2), even if it is a room. */
void rime_draught(int much);

/* A bell has been struck out of its turn in a row of lights that waits for
 * bells in an order of its own, and the row has gone dark again. Whoever does
 * that more often than the riddle needs may read the hint of the belfry in the
 * end, which is not there before. */
void rime_bells_wrong(void);

/* Wick is in the room of a row of lights that waits for bells in an order of
 * its own, in this tick: there the guide does not take it for lost, and Marl
 * says how lights and bells belong together to whoever asks (draught_stays). */
void rime_at_bells(void);

/* The cold comes from one side of the picture in this tick, and so does the
 * frost on it: from the left with 1, from the right with 2. If nobody says so
 * it is 3. */
void rime_frost_from(int sides);

/* How cold Wick is, 0 to 256; from RIME_BITES on its flame dwindles. */
#define RIME_BITES 102
int rime_cold(void);

/* Is Wick beside a fire just now? Some creatures keep away then. */
int rime_by_fire(void);

/* Snow that is thrown up, or ice that has gone to steam: pale clouds around a
 * place (1/256 cells), about r cells across as they appear, which drift apart
 * to twice that and rise. Nothing about them is left to chance, so that what
 * is only looked at does not move the game's dice. */
void rime_puff(int x, int y, int r);

/* Something at x has made the ground jump, on a floor at `floor` (both 1/256
 * cells): whoever clings to a wall or a ceiling falls off, and whoever stands
 * up on something well above that floor loses his footing, unless he holds on.
 * Returns 1 if Wick came down: then the key that holds on is shown to him
 * (teach.h). */
int rime_shaken(int x, int floor);

/* ---- stratum4_ice.c ---- */

/* Its share of what the game calls of a stratum (strata.h), passed on by
 * stratum4.c: once at the start, for the painted parts, for a map that has been
 * loaded, when Wick has rested, and in every tick and picture. */
void rime_ice_init(void);
void rime_ice_dress(void);
void rime_ice_enter(void);
void rime_ice_rest(void);
void rime_ice_tick(void);
void rime_ice_draw(void);

/* A thing of the map that belongs to the ice: returns 1 if it was one.
 *   bell x y note rope         hangs from the ceiling above; note 0 (deep and large) to 7,
 *                              rope so many cells long
 *   chime x y id code          lights that wait for the notes in the digits of code; then
 *                              signal id is on for good
 *   brazier x y fickle         a bowl that any fire wakes; 1: breath can put it out again
 *   icicle x y count apart     a row of them under the ceiling above, so many cells apart
 *   greatbell x y              where the sound of the great bell comes from
 *   sheet x y w thick          thin ice along the upper edge of w characters
 *   pane x y h                 thin ice across a niche, h characters high from this corner: warmth opens it
 *   girder x y across down [west]  a bar of iron from this place so many cells to the side and down
 *   hatch x y w signal         an iron grating for a mouth w characters wide: shut once the signal is on
 *   shaft x y reach strength   strong pale light from outside: blocks, and 1024 for full
 *   shun x y w h [word]        the guide's way keeps out of these characters: water, ice for the lance. With
 *                              "cold" only until Wick has pale fire: a shaft of ice that nothing else climbs.
 *                              With "lamp1" only until that lamp burns: a way on that would be taken too early */
int rime_ice_thing(struct Thing* t, int number);

/* What a shut door that waits for a signal says when it is hit: one under a row
 * of lights lets them blink as well, the others open for whoever comes to them
 * from behind. */
char* rime_shut(int signal);

/* A sound like a bell's goes out from a place: within `reach` cells ice breaks,
 * icicles come down, the frozen burst and sleepers wake. */
void rime_ring(int x, int y, int reach);

/* How many rings there have been, and where the newest began and how far it
 * carries (cells). Creatures that listen compare the count with what it was when
 * they last heard one. */
extern int rime_rang;
extern int rime_rang_x;
extern int rime_rang_y;
extern int rime_rang_reach;

/* An icicle comes loose at a place and falls; `wait` ticks it trembles first. */
void rime_icicle(int x, int y, int wait);

/* How much it would hurt to be at a place (1/256 cells) so many ticks from now,
 * by icicles that have come loose and can be seen to. */
int rime_icicle_danger(int x, int y, int ticks);

/* The braziers, by their number among them (0.. in the order of the map): how
 * many there are, whether one is alight, and where its fire is (1/256 cells).
 * rime_brazier_blow puts out one of those that can be put out;
 * rime_brazier_freeze does so and covers it with ice, which a warm Wick beside
 * it or a few spits melt; rime_brazier_light sets fire to one, whatever it is
 * under and however little it has left. */
int rime_braziers(void);
int rime_brazier_lit(int n);
void rime_brazier_place(int n, int* x, int* y);
void rime_brazier_blow(int n);
void rime_brazier_freeze(int n);
void rime_brazier_light(int n);

/* What Wick's flame has grown by them since this was last asked, sixteenths of
 * a point. */
int rime_fed(void);

/* ---- stratum4_beasts.c ---- */

/* The same for the creatures: their kinds, their painted moves, and a tick for
 * what they share. */
void rime_beasts_init(void);
void rime_beasts_dress(void);
void rime_beasts_tick(void);

/* The block of ice a frozen creature becomes: its middle (1/256 cells), and how
 * many cells it reaches from there. */
int rime_block(struct Beast* b, int* x, int* y);

/* ---- stratum4_tam.c ---- */

/* The same for Tam. Before the fight and after it he is no creature: what sits
 * in the hall then is ticked and drawn here. */
void rime_tam_init(void);
void rime_tam_dress(void);
void rime_tam_enter(void);
void rime_tam_rest(void);
void rime_tam_tick(void);
void rime_tam_draw(void);

/* What comes at Wick in his hall, each by its number: his fists with the ridges
 * that run from them, his hand along the floor, his breath, the block in the
 * air, icicles, and ridges on their way. rime_tam_shows: for how many ticks one
 * of them has been there for all to see, 0 if there is none. rime_tam_danger:
 * how much it would hurt to be at a place (1/256 cells) so many ticks from now.
 * The players for tests (tools/host/tam.h) look at them. */
#define TAM_FISTS 0
#define TAM_HAND 1
#define TAM_BREATH 2
#define TAM_BLOCK 3
#define TAM_ICICLES 4
#define TAM_RIDGES 5                 /* the first of four */
#define TAM_DANGERS 9
int rime_tam_shows(int what);
int rime_tam_danger(int what, int x, int y, int ticks);

#endif
