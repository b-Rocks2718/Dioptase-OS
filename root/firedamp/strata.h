#ifndef FIREDAMP_STRATA_H
#define FIREDAMP_STRATA_H
#include "land.h"
#include "hero.h"
#include "game.h"

#define OVER_ICON 12                 /* the icon places of hud.h that the core leaves to the strata: from here on, */
#define OVER_ICONS 3                 /* so many */

/* What is special about each stratum: its creatures, its boss, its machines.
 * All functions may be NULL. */
struct Stratum {
  int boss_music;                    /* MUSIC_ of sound.h */
  int quiet_end;                     /* its boss has had an end of its own when it dies: nothing bursts any more */
  void (*init)(void);                /* register the creatures; once */
  void (*dress)(void);               /* set the creature colours from SKIN_BEASTS on */
  void (*enter)(void);               /* the world is built */
  void (*steer)(struct Pad* pad);    /* may change what the keys say, before Wick acts on it */
  void (*tick)(void);
  void (*draw)(void);
  void (*front)(void);               /* draw what Wick can be behind */
  void (*over)(void);                /* the core has written what it has to say on the layer over the picture (hud.h), and a stratum
                                        can add to that, with the icon places from OVER_ICON on; not while a scene is shown */
  int (*thing)(struct Thing* t, int number);   /* a thing the others do not know, while the world is built:
                                                  returns 1 if it is taken care of */
  void (*rest)(void);                /* Wick has rested: put back what comes back with the enemies */
  char** hints;                      /* its own hints, for map things "hint" from number 20 on; one that is NULL now waits
                                      * until there are words for it */
  int hint_count;
  char* (*shut)(int signal);         /* what a door says to key E that waits for this signal and is shut, if its plates do not
                                        say it all; NULL: they do */
  int (*knock)(int x, int y, int mat, int hue);     /* something of its own is hit with fire of that hue at a firm cell of that
                                                       material, and lets see what it wants instead, without a word: then 1,
                                                       and it is heard. 0: nothing is there */
  char* (*ask)(void);                /* what something of its own says to key E that Wick stands beside, and that is neither a
                                        creature nor a prop; NULL: nothing is there */
  void (*plate)(int signal, int x, int y);   /* draws what a door bears that waits for this signal, if there is no enamel plate
                                                for it; 1/256 cells */
  char* (*riddle)(int now, int* x, int* y);          /* a riddle of its own beside Wick that is not a creature, a prop or
                                                       scenery, offered to key E: what the key would do there, and where
                                                       to show that (1/256 cells). With now 1 the key is pressed, and it
                                                       tells what it is itself. Unlike ask it is offered on the screen,
                                                       and it comes before scenery and shut doors (thing.h); NULL:
                                                       nothing is there */
  /* Where the gate wants more than three lamps, these four say so. */
  char* (*errand)(int n);            /* what is still to be done before it opens: line n of those that take turns at the foot of
                                        the map, 36 letters at most, or NULL if there are no more. n -1: a lamp has just
                                        been lit; a sentence for the note there, or NULL if the pictures say it */
  int (*charted)(int n, int* x, int* y, int* ink);     /* drop n of its own on the map: where (cells) and in which ink
                                                          (hud.h); 0 if there are no more */
  int (*opener)(int signal, int n, int* x, int* y);    /* number n of what still has to be done for this signal, by which
                                                          the map shows how a door opens (thing_opener); 0 if there is no
                                                          such thing, or if the map can find it by itself */
  void (*status)(int x, int y);      /* shows beside the lamps in the corner of the picture how much of that is done; it has the
                                        room of one more of them there (screen pixels), and the place PLACE_OWN for an icon */
};
#define PLACE_OWN 12                 /* hud_icon */
extern struct Stratum strata[STRATA];

/* Fill in the table and register everything; what each stratum adds to it is in
 * a file of its own, stratumN.c. */
void strata_init(void);

void stratum0(struct Stratum* s);
void stratum1(struct Stratum* s);
void stratum2(struct Stratum* s);
void stratum3(struct Stratum* s);
void stratum4(struct Stratum* s);
void stratum5(struct Stratum* s);
void stratum6(struct Stratum* s);
void stratum7(struct Stratum* s);

/* The title: "New fire" has been chosen, the picture sinks to the bottom of the
 * shaft. Returns how far it has come, 0..256. */
void title_sink(void);
int title_sunk(void);

/* Somebody has pressed a key: the picture need not wander about by itself. */
void title_wake(void);

#endif
