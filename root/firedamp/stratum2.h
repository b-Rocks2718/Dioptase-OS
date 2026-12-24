#ifndef FIREDAMP_STRATUM2_H
#define FIREDAMP_STRATUM2_H

/* What the files of Rootwell share: the lights that moths fly to, the moves of
 * its painted creatures, and its colours. stratum2.c has the stratum's hooks
 * and machines, stratum2_beasts.c its creatures, stratum2_mother.c the Mother
 * of Moths and her hall. All of it runs in the main process. */

/* Colours, from SKIN_BEASTS on. */
#define C_SILK SKIN_BEASTS           /* 3: silk in shadow, in the half light, in light */
#define C_ORANGE (SKIN_BEASTS + 3)   /* 2: fruit, and its light side */
#define C_GREEN (SKIN_BEASTS + 5)    /* 3: stalks and leaves, dark to light */
#define C_PALE (SKIN_BEASTS + 8)     /* 3: what is drawn in balls of a moth, wings to eyes */
#define C_GLASS (SKIN_BEASTS + 11)   /* 2: the glass of a hall lantern, and its brass */

/* ---- Lights that moths fly to ---- */

#define LURE_NONE 0
#define LURE_WICK 1
#define LURE_FLARE 2                 /* a spit that has stuck somewhere and burns on */
#define LURE_LAMP 3                  /* a lantern, a lit bowl, a fungus lamp */
#define LURE_FIRE 4                  /* fire in the world */
#define LURE_HALL 5                  /* a lantern of the Mother's hall */

/* The light that something at (x, y) would fly to, within `range` cells and in
 * sight: the strongest, less the further it is. Its place goes to (lx, ly), and
 * what it is to `which` (a spit, a beast, a glow or a fire, by kind). Returns
 * its LURE_ kind, LURE_NONE if it sees none. hall: only what is in the Mother's
 * hall counts, and Wick only if he is brighter than all else. */
int lure_find(int x, int y, int range, int hall, int* lx, int* ly, int* which);

/* Something drinks from a light that lure_find gave: it grows weaker. */
void lure_drink(int kind, int which, int amount);

/* Something burning has been seen at a place: moths will come to it for a while. */
void lure_fire(int x, int y);

/* ---- Fungus lamps: lights of the map that moths drink and that come back ---- */

#define GLOWS 24
/* One of them: where it is, and how much of its light is left. */
struct Glow {
  int x;                             /* 1/256 cells */
  int y;
  int hue;
  int reach;                         /* blocks */
  int bright;                        /* 0..256: what the moths have left */
};
extern struct Glow glows[GLOWS];
extern int glow_count;

/* ---- Moves of the painted creatures: -1 where there is none ---- */

extern int mv_moth_flies;
extern int mv_moth_sits;
extern int mv_moth_feeds;
extern int mv_grub_spits;
extern int mv_snap_waits;
extern int mv_snap_opens;
extern int mv_snap_bites;
extern int mv_weevil_walks;
extern int mv_weevil_charges;
extern int mv_weevil_lies;
extern int mv_weevil_turns;
extern int mv_puff_walks;
extern int mv_puff_puffs;
extern int mv_puff_sleeps;
extern int mv_mother_flies;
extern int mv_mother_feeds;
extern int mv_mother_gusts;
extern int mv_mother_rages;
extern int mv_mother_falls;

/* Parts that are drawn one by one. */
extern int pt_grub_head;
extern int pt_grub_link;
extern int pt_grub_tail;
extern int pt_cocoon;
extern int pt_snap_upper;
extern int pt_moth_body;

/* ---- Between the files ---- */

/* Wick has been hit by silk: he is slower for so many ticks. */
extern int webbed;

/* Is a circle of radius r at (x, y) on the oval of half sizes w and h around
 * (cx, cy)? All in 1/256 cells. Bodies that are not round are ovals. */
int on_oval(int cx, int cy, int w, int h, int x, int y, int r);

/* Register the creatures, and the Mother; once. */
void root_beasts(void);
void root_mother(void);

/* A spore cloud of r cells let out at a place: it goes up all at once if fire
 * comes to it. lit: the hue of a fire that is already in it, or -1. */
void spores_add(int x, int y, int r, int lit);

/* What became of the balls of silk that grubs spat. */
void webs_tick(void);

/* Is the Mother drinking from one of her lanterns? Her brood leaves Wick alone
 * meanwhile. */
int mother_drinks(void);

/* The Mother's hall, when the stratum is entered and after a rest, and what it
 * draws and does every tick. */
void hall_enter(void);
void hall_tick(void);
void hall_draw(void);

#endif
