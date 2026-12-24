#ifndef FIREDAMP_WORDS_H
#define FIREDAMP_WORDS_H
#include "game.h"

/* All names and texts of the game that are not spoken by Marl (script.h). */

extern char* word_stratum[STRATA];   /* by number, 0..8 */
extern char* word_way[STRATA];       /* the same with where it lies: down, or up again */
extern char* word_boss[STRATA];
extern char* word_boss_end[STRATA];  /* what is to be said when it is over */
extern char* word_lamp[32];          /* where the lamps are: stratum * 4 + number, 3 for the hearth */
extern char* word_hue[HUES];
extern char* word_hue_text[HUES];    /* what it does, */
extern char* word_hue_use[HUES];     /* and what it is good for */
extern char* word_form[FORMS];
extern char* word_form_text[FORMS];
extern char* word_gift[4];           /* by bit */
extern char* word_gift_text[4];
extern char* word_tally[TALLIES_ALL];         /* names of the Stokers */
extern char* word_tally_trade[TALLIES_ALL];   /* what they were remembered for */
extern char* word_tally_does[TALLIES_ALL];

/* What stands under the name of a salt, a form or a gift (by bit) when it is found: only what it is. */
extern char* word_hue_found[HUES];
extern char* word_form_found[FORMS];
extern char* word_gift_found[4];

/* The text of a tablet; NULL if there is none. */
char* word_tablet(int stratum, int n);

/* So many letters has the first sentence of a text; all of them if there is no other. Its end is the first mark with a space
 * after it: tools/sound/voice.py and tools/check.py part Marl's advice in the same way. */
int word_sentence(char* s);

/* What Marl says, as text: script.h. */

/* Put together a line in one of a few buffers, valid until the eighth call
 * after it: s with every '#' replaced by the number n. */
char* word_with(char* s, int n);

/* A number of ticks as minutes and seconds, valid until the tenth call after it. */
char* word_clock(int ticks);

#endif
