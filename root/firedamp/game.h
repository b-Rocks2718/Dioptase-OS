#ifndef FIREDAMP_GAME_H
#define FIREDAMP_GAME_H
#include "hero.h"
#include "look.h"
#include "ui.h"

/* The state of the game that everything in the main process shares. Time runs in
 * ticks, 60 to the second; places are in 1/256 cells. */

/* Strata: 0 is the title's shaft, 1..7 the story, 8 the crucible (crucible.h). The
 * deep shaft (deep.h) has none of its own: 9 only asks for it, on the command
 * line. */
#define STRATA 9
#define STRATUM_TITLE 0
#define STRATUM_LAST 7
#define STRATUM_CRUCIBLE 8
#define STRATUM_DEEP 9

/* The special things fire can be made to do. */
#define FORM_JET 0
#define FORM_BOMB 1
#define FORM_NOVA 2
#define FORM_LANCE 3
#define FORM_BRAZIER 4
#define FORM_WISPS 5
#define FORMS 6

/* The brass tags of the Stokers, and what wearing one does. The names are in
 * words.c. */
#define TALLY_TAM 0                  /* a quarter more flame */
#define TALLY_ANSA 1                 /* motes come from far away */
#define TALLY_CORRIE 2               /* dashing burns what is in the way */
#define TALLY_ILSE 3                 /* fires warm twice as fast */
#define TALLY_BRAM 4                 /* spits go through the first enemy */
#define TALLY_ODD 5                  /* every fourth spit is a big one */
#define TALLY_JORUN 6                /* a second hue on a burning enemy bursts */
#define TALLY_PETRA 7                /* a third less harm */
#define TALLY_NILS 8                 /* water takes half as much */
#define TALLY_WENNA 9                /* half as many embers again */
#define TALLY_HOB 10                 /* below a third of the flame, spits do double harm */
#define TALLY_MAUD 11                /* the last ember glows twice as long */
#define TALLY_SIV 12                 /* light reaches further; the Damp takes less */
#define TALLY_GARTH 13               /* specials cost a third less */
#define TALLY_LOTTE 14               /* spitting is faster */
#define TALLY_PER 15                 /* sitting still kindles the flame */
#define TALLY_UNA 16                 /* a third leap in the air, and higher ones */
#define TALLY_FITCH 17               /* what burns sets fire to its neighbours */
#define TALLY_DAGNY 18               /* now and then a blow is caught */
#define TALLY_QUERN 19               /* the map shows what is hidden */
#define TALLY_ROOK 20                /* from above, spits do half as much harm again */
#define TALLY_TILDA 21               /* faster on walls and ceilings */
#define TALLY_ASH 22                 /* enemies burst when they die */
#define TALLY_MARL 23                /* once after each rest, the fire comes back by itself */
#define TALLIES_ALL 24

/* What the way down has taught Wick, besides salts and forms. */
#define GIFT_DASH 1
#define GIFT_PUFF 2                  /* a second leap in the air */
#define GIFT_BURROW 4                /* through loose ground and earth */
#define GIFT_SAIL 8                  /* gliding, and rising over fire */

/* Bits of saved.lamps for each stratum. */
#define LIT_LAMPS 7                  /* the three lamps */
#define LIT_BOSS 8                   /* its boss is beaten */
#define LIT_HEARTH 16
#define LIT_SEEN 32                  /* Wick has been there */

#define DONE_WORDS 10                /* 320 things of a map that can be used up */
#define SEEN_WORDS 384               /* 12288 characters of a map, a bit each */

/* What outlasts the end of the program. Every field is an int. */
struct Saved {
  int version;
  int stratum;
  int rest;                          /* where Wick wakes up: number of a lamp, 3 the hearth, -1 where it came in, or
                                      * REST_THING + the number of something else, see game_wakes_at */
  int ticks;                         /* played */
  int embers;
  int most;                          /* flame at its fullest, points */
  int salts;                         /* a bit for each hue */
  int hue;                           /* the one that burns */
  int forms;
  int form;
  int gifts;
  int tallies;                       /* found */
  int worn;
  int ring;                          /* how many can be worn */
  int heat;                          /* times the spit was made stronger */
  int lamps[STRATA];                 /* by stratum: LIT_ bits */
  int done[90];                      /* STRATA x DONE_WORDS */
  int seen[3456];                    /* STRATA x SEEN_WORDS: characters of the maps that were on the screen */
  int tubes[4];                      /* Marl's lines that were heard, a bit each; the last word is not theirs: a bit for each thing that
                                      * he has done with a key (KEYS_ of teach.h) */
  int deaths;
  int kills;
  int deepest;                       /* of the endless run */
  int best;
  int voice;                         /* loudness 0..8 */
  int music;
  int effects;
  int level;                         /* 0 gentle, 1 as meant, 2 hard */
  int aim;                           /* 0 keys, 1 mouse too */
  int finished;                      /* the last hearth was lit once, in this game or one before it */
  int fights[8];                     /* ticks of the quickest victory over the boss of a stratum, 0 for none; the
                                        first is for all of them in a row (rival.h). They outlast a new game too */
  int spare[7];                      /* a stratum's own, by its number; the first counts the larger flames that were bought */
  int bright;                        /* 0 the picture as it was painted, 1 a little brighter, 2 brighter, 3 darker */
  int met[3];                        /* a bit for each kind of creature that Wick knows how to deal with (KINDS in beast.h) */
  int told[STRATA];                  /* by stratum: a bit for each of its tags and warm stones that a lamp has told of */
  int wagers;                        /* a bit for each wager of the shift that was won in the deep shaft (wager.h), */
  int along[6];                      /* and what it gives him to take along: codes of offers (deep.h), 0 for nothing; the last
                                      * one is for two other things (TAKE_GOLD in wager.h). All that outlasts a new game too */
};
extern struct Saved saved;

/* What lasts until Wick goes somewhere else. */
struct Play {
  int stratum;                       /* where Wick is; saved.stratum is where the story goes on */
  int time;                          /* ticks since the stratum was entered */
  int flame;                         /* 1/16 points */
  int ember;                         /* ticks left of the last ember; 0 while the fire burns */
  int safe;                          /* ticks in which nothing can hurt it */
  int cool;                          /* ticks until it can spit again */
  int form_cool;
  int spits;                         /* counted for every fourth */
  int cold;                          /* how much water, gloom or bad air is around: 0..25 samples */
  int drunk;                         /* rises up to DRUNK_MOST while something drinks from its flame, and falls again after that */
  int smothered;                     /* it is in heavy air: no fire comes out here, and its own is low */
  int warm;                          /* fuel burning close by, 0..25 */
  int still;                         /* ticks without moving */
  int shield;                        /* ticks until Dagny's catches a blow again */
  int watch;                         /* Marl's has been used since the last rest */
  int shake;                         /* 1/256 cells */
  int stop;                          /* ticks for which everything holds its breath */
  int flash;                         /* light of a blast in the whole picture */
  int danger;                        /* 0..256, for the music */
  int fight;                         /* ticks since an enemy last noticed or was hit */
  int fight_near;                    /* the same as a yes or no */
  int lamps_left;                    /* of the stratum's three */
  int held;                          /* the keys do nothing: something is being shown */
  int died;                          /* ticks since the fire went out for good */
  int brace;                         /* Shift is held: he holds on to what he is on */
  int arena[4];                      /* the camera stays in here: x0, y0, x1, y1 in cells; x1 0 for nowhere */
  int rim;                           /* but may show so many cells to the left and right of it */
  int frame[4];                      /* the same for the camera alone: a room that is shown as a picture */
  int far[2];                        /* the far view is moved by this many of its pixels, to the left and up */
  int look[2];                       /* cells: the camera goes there and stays, instead of with Wick, until x is 0 again;
                                        for showing something, with held set so that nothing happens meanwhile */
  int rush;                          /* and it goes as fast as it has to, behind something that flies, not at a pace to look around;
                                        while Wick is held as well this is a scene, and the lantern does not show */
  int pan;                           /* how far it goes in a tick while Wick is held, 1/256 cells; 0: at the usual pace */
};
#define DRUNK_MOST 40
#define DRUNK_SEEN 12                /* from here on it is no wave any more that has only touched him: the bar beside the lantern flickers */
extern struct Play play;
extern struct Hero wick;

/* The look of the stratum and its other pictures. */
extern struct Look* game_look;

/* The level of difficulty changes blows and lives: percent. */
int game_blow(int points);

#define WORN(tally) (saved.worn >> (tally) & 1)
#define HAS_GIFT(gift) (saved.gifts & (gift))

/* The most flame there can be now, 1/16 points. */
int game_most(void);
int game_most_with(int more);        /* the same with so many points more of his own */

/* Used up for good? Things are numbered as in the map of the present stratum. */
int game_done(int thing);
void game_do(int thing);

/* The picture trembles, time stands still for a moment, the air lights up, in white or in
 * the colour of a fire (fire.h). */
void game_shake(int strength);
void game_stop(int ticks);
void game_flash(int strength);
void game_flash_in(int strength, int hue);

/* Something fights: the music shall know. */
void game_alarm(void);

/* Words on the screen are the last resort. What can be seen or heard, or found out by trying, is not said; whoever is at a
 * loss sits still and sees where the sparks go, or asks Marl on the map.
 *
 * A line of text for a few seconds, large in the middle; and one at the foot of the picture that says how something is
 * done. In a fight with a great one none of the latter is written before he has lost to it twice (game_tries). */
void game_note(char* text);
int game_hint(char* text);             /* these three return 0 if it was not written because it is too soon for that */
int game_teach(char* text);            /* like a hint, but it lets the one before it be read */
int game_warn(char* text);             /* like a hint, but what it takes the place of comes again after it */
void game_tell(char* text);            /* about something Wick has asked with E: it goes as soon as he has walked on */
void game_story(char* text);           /* what belongs to the story and gives no advice, also in a fight with a great one */

/* Fights with the great one of this stratum that he has lost since he came here; 0 in the deep shaft and in a rematch, where
 * nobody is told anything. */
int game_tries(void);
#define TRIES_SILENT 2               /* before he has lost so many nothing is explained to him in there */

/* What was said and taught lately can be read again. Hints and lines of Marl's are kept by themselves; and the text
 * that was the last but `back`, or NULL if there were not so many. */
void game_keep(char* text, int by_marl);
char* game_kept(int back, int* by_marl);

/* In percent: so much less life a great one has than it was meant to, for the wounds that it kept from those tries
 * in which it won. */
int game_scars(void);

/* Do the great ones fight with all they have? Not on the gentle level, which is for whoever wants the story, nor in the upper
 * floors of the deep shaft, where one loss ends everything: there they keep a slower pace. */
int game_bites(void);

/* The tag of a Stoker (TALLY_) that Wick wears has just done what it is there for: it shows below the lantern. */
void game_tag(int tally);
void game_learnt(char* text);          /* what this hint (the same string) asks for has been done: it goes */
void game_past(char* text);            /* it is over, whoever ended it: the hint goes once it could be read */
void game_taught(void);                /* nobody needs any of the hints any more, as when a fight is over */

/* Something has met fire that it has no use for: the crystal of the hue that it yields to hangs over it for a while, or the
 * icon of the special that it does (WANTS_FORM + FORM_). It is over the place where his fire has met something last
 * (1/256 cells), which game_struck says, or over himself. */
void game_wants(int what);
#define WANTS_FORM 8                 /* after the hues */
void game_struck(int x, int y);

/* There is less flame than something takes, points: the lantern shows how much that is. */
void game_lacks(int points);

/* Large letters in light, for the great moments: a plate of data/ui. */
void game_announce(char* plate);

/* For as long as it is said in every tick, the picture goes slowly to a place (1/256
 * cells) and stays there, but never so far that Wick is not in it any more. With an x
 * or y below 0 it goes on following him in that direction. As long as play.look says
 * something else it waits. */
void game_watch(int x, int y);

/* He follows this creature: if it is out of the next picture an arrow at the edge of that points to it, in the colour of a
 * hue, as one does to a great one. */
void game_points(int beast, int hue);

/* For as long as it is said in every tick, the arrow at the edge of the picture that
 * points to the great one out of sight is gold, not red: now is the moment to go to
 * it (the Mother of Moths drinks). */
void game_arrow_gold(void);

/* Marl says a line (script.h), if it was not said before; `again` says it in any
 * case. game_line says number n (from 1) of a row of lines like the ones for the
 * lamps of the first stratum, but those of the present one, a moment later. */
void game_say(int line, int again);
void game_line(int first, int n);

/* A text in a frame that stops the game until a key is pressed: something was
 * found, a Stoker's tag was found, a tablet is read. */
void game_show(char* title, char* text);
void game_show_tally(int tally);

/* An icon of data/ui for the text that was just shown, and the keys for what it is about (KEYS_ of teach.h). The icons of
 * the forms, and those of a tag and of a salt. */
void game_picture(char* icon);
void game_keys(int which);
extern char* game_salt_icons[HUES];
extern char* game_form_icons[FORMS];
extern char* game_gift_icons[4];
struct Icon* game_tally_icon(int tally);
struct Icon* game_want_icon(int what);                 /* as in game_wants: of a salt, or of a form */
void game_read(char* text);

/* A picture of data/ui by name, or NULL. */
struct Plate* game_plate(char* name);

/* Turning points. */
void game_boss(void);                /* the boss has appeared */
void game_boss_dies(void);
void game_hearth(void);              /* a hearth has begun to burn */
void game_rest(void);                /* sit down at a lamp */
/* Thing n of the map does one part of what a lamp does: from now on, until he rests or lights another, Wick wakes up beside
 * it. For what a stratum has besides its three lamps; nobody comes back for that, as when he rests. */
#define REST_THING 1000
void game_wakes_at(int n);
void game_go(int stratum);           /* to another stratum */
void game_save(void);

/* A place is on the screen, or at most `more` cells outside. */
int game_near(int x, int y, int more);

/* Is there something on the screen that the player should be left to read? */
int game_reading(void);
int game_noted(void);                  /* a note (game_note) is on the screen */
int game_quiet(void);                  /* nothing at all is written there or waits for that, and nobody speaks: whoever has to say
                                        * something with an effect of its own waits for this */

/* The number of the line of Marl's that is there to be read, plus one; 0 if there is none. */
int game_speaks(void);

/* ---- For the screens (screens.h) ---- */

extern struct Ui* game_ui;           /* data/ui */
extern struct Ui* game_cards;        /* data/cards */

void game_start(int stratum, int rest);   /* go there, to a place like those in saved.rest */
void game_tale(int which);                /* show a picture story */
void game_told(void);                     /* it is over */
void game_leave(void);                    /* to the title */
void game_stand(int x, int y);            /* Wick stands on the floor below that place, cells, with a full flame */
int game_leaves(void);                    /* one of these has been asked for, and the picture goes dark now */
void game_return(void);                   /* back to where Wick rested last, in the same stratum; enemies are there again */
void game_rivals(void);                   /* a fight with one of the great ones is over (rival.h) */
void game_quit(void);

/* ---- For main.c ---- */

/* Reserve all memory and read all tables. Returns 0, or -1 if something is
 * missing. Afterwards plat_shared_touch, then game_begin; first is a stratum to
 * begin with at once, or 0 for the title. */
int game_init(void);
void game_begin(int first);

/* Make the world of a stratum from its files, with everybody's help. Returns 0 if
 * something is wrong with them. The game does this whenever somebody goes to one;
 * tools/host/worlds.c does nothing else. */
int game_build(int stratum);

/* One picture, with as many ticks as have passed since the last one. Returns 0
 * when the player has had enough. */
int game_frame(int ticks);
void game_end(void);

#endif
