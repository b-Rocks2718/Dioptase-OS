#ifndef FIREDAMP_TEACH_H
#define FIREDAMP_TEACH_H

/* How somebody learns to play this: by playing it. What a key does is shown and not said. Where it is of use for the first
 * time its cap hangs over Wick, going down and up, until it has been pressed. And what helps against a creature
 * everybody finds out for himself: only whoever has paid dearly for one kind reads a line about it, when the fight is
 * over. Main process only. */

struct Kind;

/* What there is to do. A map shows the keys for one of the first ten where they are needed ("hint x y n", thing.h). */
#define KEYS_RUN 0
#define KEYS_LEAP 1
#define KEYS_SPIT 2
#define KEYS_UP 3                    /* spit upwards */
#define KEYS_HOLD 4                  /* hold on to what one stands on */
#define KEYS_SALT 5                  /* take another salt */
#define KEYS_SPECIAL 6
#define KEYS_FORM 7                  /* choose another special: this cap hangs beside the special's icon at the top of the picture */
#define KEYS_DASH 8
#define KEYS_DASH_UP 9
#define KEYS_PUFF 10                 /* leap once more in the air */
#define KEYS_SAIL 11
#define KEYS_OFF 12                  /* let go of a ceiling, or lean over an edge */
#define KEYS_MAP 13
#define KEYS_KIT 14
#define KEYS_ALL 15

/* This would be of use now. Its caps are there for so many ticks from the last time on that somebody says so, but not once he
 * has done it, in this game or in an earlier part of it; and not for what he does not have yet. */
void teach_keys(int which, int ticks);
#define HOLD_SHOWN 400               /* ticks for which that of KEYS_HOLD is there after something has thrown him off */

/* He has done it; and whether he ever has. */
void teach_did(int which);
int teach_done(int which);

/* How he sits at the keyboard, by what has been in use in this tick: with his right hand on the arrows, so that the left one does all the
 * rest; or with the left one on W A S D, and the right one on the letters opposite, or on the mouse. Every key works for everybody, but
 * those that he is shown are the ones that lie under his fingers. */
void teach_hands(int arrows, int letters, int mouse);

/* The keys for it, for hud_keys, and which of them are down now if they have been there for so many ticks. */
char* teach_caps(int which);
int teach_pressed(int which, int ticks);

/* One of a kind has cost him so many points of flame, or a spit that did nothing; and one of them is beaten. */
void teach_costs(struct Kind* k, int points);
void teach_beaten(struct Kind* k);

/* The fire of whoever has not beaten a kind yet has gone out for good: that counts for the one that cost him most lately. */
void teach_out(void);

/* Is anybody hurt by it at the moment, whose line is still to come? One tick; and a picture, over everything else. */
void teach_tick(void);
void teach_draw(void);
#define PLACE_KEYS 4                 /* hud_icon: the two places that caps take, here and in a box; else the icons of the special and
                                      * of the embers are there */
#define TEACH_OVER 1                 /* caps hang over Wick now, */
#define TEACH_BESIDE 2               /* or one beside the special's icon, which needs only the second place */
int teach_shows(void);               /* one of these, or 0 */

/* Another game begins, or goes on. */
void teach_forget(void);

#endif
