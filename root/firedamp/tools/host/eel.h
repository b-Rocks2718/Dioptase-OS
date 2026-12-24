#ifndef FIREDAMP_EEL_H
#define FIREDAMP_EEL_H

/* Somebody who fights the Weir, the boss of the third stratum, with the keys and
 * with what can be seen: where it is, what it is doing, how the water stands. It
 * notices everything a little late, like a player of middling skill. */

/* Press and release the keys for the next tick. */
void eel_keys(void);

/* How good it is: `more` ticks later than at its best it notices what happens, or up to
 * half as many again, and of 100 attacks it does something about `cares`. */
void eel_skill(int more, int cares);

/* How it goes: ticks in each third of the fight, blows it has taken. */
void eel_report(void);

/* The same for a fight with others, where there is water: it looks for a dry place
 * to hold on to with a clear view of `foe` and away from the rest, and spits from
 * there. */
struct Beast;
void brawl_keys(struct Beast* foe);

#endif
