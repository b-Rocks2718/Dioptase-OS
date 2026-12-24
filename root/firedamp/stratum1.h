#ifndef FIREDAMP_STRATUM1_H
#define FIREDAMP_STRATUM1_H

/* Old Hundredweight, the train that runs without a driver, and what is left of it: the
 * part of the first stratum that is in stratum1_train.c. */

/* Register its kind, once; find its parts by name, whenever the figures are new. */
void s1_train_init(void);
void s1_train_dress(void);

/* The world is built: where it has been beaten in the story its wreck lies in the hall,
 * and what it has broken down stays down. */
void s1_train_enter(void);

/* Wick has rested, or gone out: what the train has broken is whole again, unless that fight
 * is over. */
void s1_train_rest(void);

/* What goes on without it: stones come from the roof, what has been torn off flies,
 * lands and lies. */
void s1_train_tick(void);

/* The wreck, and the bars before the tunnels; behind Wick. */
void s1_train_draw(void);

/* What the run is for that it has last whistled for. The game shows that before it comes:
 * bars that stay down, and dust from the posts that it will take along; the fighter of
 * tools/host asks here. */
#define RUN_THROUGH 0
#define RUN_BRAKES 1                 /* it means to stop below him */
#define RUN_RAMS 2                   /* it runs into the bars at the far end */
int s1_train_plan(void);

#endif
