/* The Foreman. Attack targets are fixed before a hand moves, and that same
 * target sets the warning, the final pose and the collision. Main process.
 *
 * Three kinds of blows count against him, and each takes a sixth of his life: the great press and the ladle, if somebody
 * pulls their lever while he stands under them, and fire that is spat into his open door until he boils over. None of them
 * counts twice in a row. Of the two machines he remembers the one that hit him last, and holds his claw over himself against
 * it, until the other has hit him; and once he has boiled over he keeps his door shut, until a machine has sprung it open.
 * So nobody gets far with one lever. Nothing else takes anything from him.
 *
 * With teeth (game_bites: every level but the gentle one, and the lower floors of the shaft) he does as many jobs in a row as
 * the third of his life counts before his door opens, and from the second third on he steps out from under a machine that
 * comes, unless a job or his open door holds him: then the moment for a lever is while a hand of his works, and the lamp over
 * it is green only while a pull would hit. When he can take one more blow he does piecework: his fists fall by turns, faster
 * and faster, a wave runs from each, and after the last one, with both, he is out of breath and his door hangs open for a long
 * time. His water runs on its own clock beside all that. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "land.h"
#include "thing.h"
#include "game.h"
#include "fire.h"
#include "flame.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "spark.h"
#include "sound.h"
#include "spit.h"
#include "mote.h"
#include "sight.h"
#include "stratum5.h"

#define FORE_WAKES 0
#define FORE_WAITS 1
#define FORE_HAMMER 2
#define FORE_CLAW 3
#define FORE_LIFTS 4
#define FORE_INSIDE 5
#define FORE_EXHALES 6              /* his door stands open */
#define FORE_QUENCH 7
#define FORE_CHANGES 8
#define FORE_ENDS 9
#define FORE_SWEEPS 10              /* a hand runs along the floor from the wall to the middle: over it, or behind it */
#define FORE_REELS 11               /* one of the blows that count has hit him, and his door has sprung open */
#define FORE_DRAGS 12               /* the hammer that has just come down is dragged along the floor after Wick: over it */
#define FORE_WORKS 13               /* piecework: his fists strike by turns, faster and faster, and at last both at once */

#define FORE_CENTRE 48              /* height of the painted firebox above its feet */
#define FORE_SHOULDER 93
#define FORE_SHOULDER_X 65
#define FORE_UPPER 59
#define FORE_LOWER 64
#define FORE_DISPLAY 224            /* keep the painted head and both wrists in a picture */
#define FORE_TOP 162                /* cells from the rails up to the top of his helmet, */
#define FORE_SHOULDERS 106          /* and of his shoulders */
#define FORE_LEFT 84                /* cells he walks to each side of the place where he woke */
#define FORE_RIGHT 111
#define HAMMER_RESTS 105            /* cells from his middle to where the hammer hangs at rest, */
#define CLAW_RESTS 112              /* and the claw, */
#define LIFT_HIGH 46                /* and by which it is raised if Wick is behind it */
#define FORE_LOCK 19
#define FORE_HIT 44
#define FORE_CATCH 48
#define FORE_LIFT_TIME 32
#define FORE_WARM_TIME 126
#define FORE_WATER 49
#define FORE_RING 145
#define FORE_RELEASE 240
#define SIGN_WAITS 34               /* ticks after the bell until the sign on his chest turns, */
#define SIGN_TURNS 16               /* and how long it takes */
#define FORE_FINISH 335
#define FORE_LIFE 1500
#define FORE_PIECES 6               /* so many blows it takes */
#define FORE_WALKS 520              /* 1/256 cells in a tick */
#define FORE_ANGRY 22               /* ticks between two jobs after a blow that has hurt, */
#define FORE_EAGER 12               /* the same with teeth, */
#define FORE_GOES_ON 8              /* between two jobs of one run, */
#define FORE_PAUSE 64               /* and before the first job of a new third, while what is new in it is read */
#define FORE_AGAIN 16               /* ticks after which a hand that has come down is raised again, */
#define FORE_AFTER 22               /* or his door swings open */
#define DOOR_SWINGS 12              /* ticks until fire gets in, */
#define REEL_LONG 92                /* ticks for which he does nothing after a blow that counts */
#define HAND_OUT 26                 /* ticks in which a hand that has come down is drawn to his side, off the door, */
#define HAND_BACK 60                /* and until it rests */
#define HAMMER_WIDE 34              /* cells to each side of the marked place for the hammer, */
#define CLAW_WIDE 26                /* for the claw, which reaches about as far up and down, */
#define HAND_WIDE 15                /* and for a hand that runs along the floor */
#define HAMMER_HARM 30
#define SHOCK_HARM 20
#define SWEEP_SETS 30               /* ticks in which the hand goes to its place, with sparks where it will run */
#define SWEEP_RUNS 38
#define SWEEP_TURN 16               /* before it runs back */
#define SWEEP_FAR 168               /* cells from his middle to where it begins, */
#define SWEEP_LONG 182              /* and how far it runs */
#define SWEEP_HARM 24
#define BOX_TAKES 2                 /* ticks in the firebox for a point of flame, which he gets */
#define SQUEEZE 12                  /* points that the claw costs, */
#define FLING_HARM 12               /* and what it costs besides to be flung away by it, */
#define FLING_LONG 34               /* after so many ticks, */
#define FLING_FLIES 40              /* for about so many, */
#define FLING_TO 900                /* to the floor between the left bath and him, cells */
#define UNDER_LONG 80               /* ticks somebody may stand between his feet */
#define UNDER_WARNS 34              /* ticks of hissing before the steam comes */
#define UNDER_WIDE 46               /* cells to each side */
#define UNDER_HARM 14
#define BATH_LEFT 792               /* the middles of the two baths, cells, */
#define BATH_RIGHT 1224
#define BATH_NEAR 46                /* and how far from there their warmth is felt */
#define BATH_LONG 100               /* 1/2 ticks somebody warms himself at one, and he turns the water on; */
#define BATH_SHORT 60               /* with teeth */
#define BATH_CRUST 560              /* ticks it takes to melt again */
#define FORE_ARMOUR 0
#define FORE_HATCH 1

/* The blows that count: S5_PRESS, S5_LADLE, and what is spat into his firebox. */
#define LINING 2
#define BLOWS 3
#define HEAT_FULL 150               /* points of fire until he boils over, on the middle level; eight lights under his door show how
                                     * much of it is in there */
#define HEAT_BITE 48                /* so much of one blow at the most, */
#define HEAT_FADES 9                /* and in so many ticks one goes again while his door is shut */
#define FED_LONG 9                  /* ticks for which it flares up when something hits it */
#define HOT_LONG 200                /* ticks until his helmet has cooled */
#define PRESSED_LOW 150             /* 1/256 of his height, under the press, */
#define PRESSED_HELD 220            /* or if he holds it off, */
#define PRESSED_IN 6                /* after so many ticks, */
#define PRESSED_LONG 28             /* for so many; */
#define PRESSED_RISES 60            /* then he comes up behind it, */
#define PRESSED_POPS 16             /* and a little too far when it lets go of him */
#define SHADE_FAST 17               /* 1/256 of the way in a tick for the claw that he holds over himself, */
#define HOLDS_LONG 44               /* and ticks for which it stays there under a machine that has come down on it */
#define LOOKS_LONG 90               /* ticks for which he looks up at the most: each of them is there earlier */

/* Whoever stays where he is gets the water. The place where Wick stays goes after him slowly. */
#define STAY_FOLLOWS 90             /* 1/256 cells in a tick */
#define STAY_NEAR 56                /* cells from there in which he counts as staying, */
#define STAY_LONG 430               /* ticks until the water comes, */
#define STAY_AGAIN 210              /* and until it comes again if he is still there */

/* The wave in the floor, in the last third. */
#define WAVES 3
#define WAVE_FAST 690               /* 1/256 cells in a tick */
#define WAVE_LONG 40                /* ticks, */
#define WAVE_FAR 130                /* or as far as the walls */
#define WAVE_HIGH 15                /* cells */
#define WAVE_WIDE 11

/* ---- His teeth (game_bites): shorter rests, what came singly comes in pairs from the second third on, water that closes in
 * on somebody, and piecework when he can take only one more blow. ---- */
#define DRAG_SETS 28                /* ticks in which the hammer draws back, with sparks where it will run, */
#define DRAG_RUNS 26                /* and in which it runs */
#define DRAG_LONG 128               /* so many cells, */
#define DRAG_LEAST 48               /* if there is room for this many, */
#define DRAG_BACK 9                 /* after this many the other way */
#define CLOSES_FROM 44              /* cells from somebody to each of the two jets at first, */
#define CLOSES_TO 6                 /* and at last, */
#define CLOSES_LONG 39              /* so many ticks after they have reached the floor */
#define JET_HARM 10
#define WORK_RISES 64               /* ticks until the first blow: the whistle blows, and both his fists go up */
#define WORK_FALLS 25               /* ticks in which a fist comes down on its mark, */
#define WORK_LIES 6                 /* for which it lies there, */
#define WORK_LIFTS 16               /* and in which it goes up again */
#define WORK_BLOWS 7                /* so many by turns, and then one with both, */
#define WORK_BOTH 72                /* so many cells to his left and his right */
#define WORK_EVERY 5                /* jobs from one time to the next */
#define GAPES_LONG 190              /* ticks for which his door hangs open after that; in the last HAND_BACK he gets his fists out of the floor */
#define HIGH_X 96                   /* cells from his middle, and above the rails, to a raised fist */
#define HIGH_Y 148

/* A wave on its way along the floor. */
struct Ripple {
  int x;                            /* where it began, */
  int t;                            /* so many ticks ago, or 0 for none, */
  int lasts;                        /* and how long it runs */
};

/* Where a hand of his lay last, as it is drawn, and how old he was when it was let go of there: then it is drawn back to his
 * side, or raised for the next blow. */
struct Fist {
  int x;
  int y;
  int at;
};

/* The encounter has one Foreman. Its hand positions are derived from the
 * locked target, so an animation does not depend on how often it gets drawn. */
struct Foreman {
  struct Beast* boss;
  int stage;
  int order;
  int floor;
  int origin;
  int mark_x;
  int mark_y;
  int grab_x;
  int grab_y;
  int return_side;
  int bell;
  int fitted;
  int side;                         /* of the sweeping hand: -1 the hammer, 1 the claw */
  int blows;                        /* of this job so far */
  int doubles;                      /* and how many more there will be */
  int run;                          /* jobs, with the present one, until he opens his door */
  struct Fist fists[2];             /* the hammer, and the claw */
  int leaps;                        /* somebody in there wants to leap out */
  int under;                        /* how long somebody has been between his feet; from UNDER_LONG on it hisses */
  int bathed;                       /* how long somebody has been in a bath */
  int pour;                         /* ticks since two pipes have come out of the roof, or 0, */
  int pour_x;                       /* the middle between them, */
  int pour_to;                      /* how far down their water comes, */
  int pours_on;                     /* and what it is for: 0 to shut him in between two curtains, or POURS_ */
  int crust_x;                      /* a bath under a crust, cells, */
  int crust;                        /* and the ticks left until it melts */
  int wet;                          /* ticks for which the floor boils off what was poured on it */
  int stay_x;                       /* where Wick stays, how long, and how long he may */
  int stayed;
  int patience;
  int whole;                        /* his life, had he no wounds from earlier fights */
  int blow;                         /* what is hitting him right now, plus one */
  int how;                          /* which of the blows that count was the last one, */
  int hits[BLOWS];                  /* and how often each has hit him */
  int knows;                        /* the machine that hit him last, or -1 */
  int shade;                        /* how far his claw is over him, 0..256 */
  int looks;                        /* ticks until a machine that has been set going strikes: he stands still and looks up, */
  int comes;                        /* which one it is, */
  int comes_x;                      /* and on which column, cells */
  int angry;
  int heat;                         /* in his firebox, points, */
  int full;                         /* with so many of them he boils over */
  int fed;                          /* ticks left of FED_LONG */
  int hot;                          /* of HOT_LONG */
  int pressed;                      /* ticks since the press has come down on him, or 0, */
  int low;                          /* and how far it pushes him together, PRESSED_ */
  int lift[2];                      /* how far the hammer and the claw are raised, so that Wick is not hidden behind them, 0..256 */
  struct Ripple waves[WAVES];
  int teeth;                        /* he fights with all he has: game_bites */
  int drag;                         /* cells that the hammer is dragged, towards `side` */
  int beat;                         /* of his piecework, from 0 on, */
  int lands;                        /* the tick in which its blow comes down, */
  int till_work;                    /* and how many jobs there are until he does it again */
  int gapes;                        /* piecework has taken his breath: his door hangs open, whatever hit him last */
  int idle;                         /* ticks since anything that counts has hit him */
  int told;                         /* what has been said: 1 and 2, that he stands under the press or the ladle, for as long as
                                     * he does; and 4 more for each time that his door was open */
  int parries;                      /* and how often: machines that he has held off, */
  int shuts;                        /* and his door, shut where it stood open before */
};
#define POURS_BATH 1
#define POURS_HIM 2

static struct Foreman fore;
static int still_x, still_floor;
static int fore_torso, fore_joint, fore_head, fore_jaw, fore_lamp, fore_door;
static int fore_upper, fore_lower, fore_hammer, fore_claw_a, fore_claw_b, fore_out;
static int fore_waits, fore_points, fore_hammers, fore_grabs, fore_opens, fore_hurt, fore_burns, fore_stops;

/* All that is said here, to somebody who has lost to him often enough (game_hint), is one line, or it would lie over the
 * floor. */
static char door_hint[] = "His door stands open! Spit into it until he boils over.";
static char* under_hints[2] = {"He stands right under the press. Pull the lever!", "He stands right under the ladle. Pull the lever!"};
static char lure_hint[] = "Both levers are ready. Lure him under the ladle, or the press.";
static char* lure_hints[2] = {"He looks out for the press now. Lure him under the ladle!", "He looks out for the ladle now. Lure him under the press!"};
static char knows_hint[] = "He holds it off: he knows that one now. The other lever!";
static char iron_hint[] = "Fire glances off his iron. Spit into his door when it is open.";
static char shut_hint[] = "He keeps his door shut now, until a machine has hit him.";

/* The body and face come from the painted moves. The long arms use the painted
 * pieces as bones so they can reach live targets instead of fixed keyframes. */
void s5_fore_dress(void){
  fore_torso = skin_figure("fore-torso");
  fore_joint = skin_figure("fore-joint");
  fore_head = skin_figure("fore-head");
  fore_jaw = skin_figure("fore-jaw");
  fore_lamp = skin_figure("fore-lamp");
  fore_door = skin_figure("fore-door");
  fore_upper = skin_figure("fore-upper");
  fore_lower = skin_figure("fore-lower");
  fore_hammer = skin_figure("fore-hammer");
  fore_claw_a = skin_figure("fore-claw-a");
  fore_claw_b = skin_figure("fore-claw-b");
  fore_out = skin_figure("fore-out");
  fore_waits = act_find("fore-waits");
  fore_points = act_find("fore-points");
  fore_hammers = act_find("fore-hammers");
  fore_grabs = act_find("fore-grabs");
  fore_opens = act_find("fore-opens");
  fore_hurt = act_find("fore-hurt");
  fore_burns = act_find("fore-burns");
  fore_stops = act_find("fore-stops");
}

/* Bookkeeping resets with enemies. The last resting pose is saved by the core
 * boss flag and defaults to the marked place when the world is built again. */
void s5_fore_reset(void){
  fore.boss = NULL;
  fore.fitted = 0;
}

/* Mark the idle sculpture's original place when loading the map. */
void s5_fore_home(int x, int y){
  still_x = x * S5_CELL;
  still_floor = land_floor(x, y - 8) * S5_CELL;
}

/* Seek exact end points from the same locked positions used in the tick. */
static int blend(int a, int b, int part){ return a + (b - a) * part / 256; }

/* Has he boiled over, and has no machine hit him since? Then his door is not to be had, but for the time after piecework. */
static int keeps_shut(void){ return fore.hits[LINING] && fore.how == LINING && !fore.gapes; }

/* Ticks for which he rests between two jobs, and for which his door stands open, in the three thirds of his life: at the slow
 * pace, and with teeth. */
static int rest_long[6] = {44, 30, 16, 18, 16, 14};
static int open_long[6] = {90, 80, 70, 66, 74, 82};
static int by_third(int* table){ return table[fore.teeth * 3 + fore.stage]; }

/* A blow of his costs a little more with teeth. */
static int bites(int points){ return fore.teeth ? points * 115 / 100 : points; }

/* Can fire get into him now? */
static int door_open(struct Beast* b){
  return b->state == FORE_REELS || b->state == FORE_INSIDE || (b->state == FORE_EXHALES && b->timer >= DOOR_SWINGS && !keeps_shut());
}

/* The door is in front: while it is open whatever flies there goes past the rest of him. Shut, he is iron from his helmet
 * to his feet. */
static int fore_touches(struct Beast* b, int x, int y, int r){
  int dx = num_abs(x - b->x) - r;
  int dy = y - b->y;
  if (dx < 31 * S5_CELL && dy > -26 * S5_CELL - r && dy < 27 * S5_CELL + r) return FORE_HATCH + 1;
  if (door_open(b) || dy < (FORE_CENTRE - FORE_TOP) * S5_CELL - r || dy > FORE_CENTRE * S5_CELL + r) return 0;
  int half = dy < (FORE_CENTRE - FORE_SHOULDERS) * S5_CELL ? 34 : dy < -8 * S5_CELL ? 78 : 56;
  return dx < half * S5_CELL ? FORE_ARMOUR + 1 : 0;
}

/* Stow a rider before changing stages or dying, leaving it free to dash. The
 * landing is on the side that was already open when the claw came in. */
static void let_wick_out(struct Beast* b){
  if (b->state != FORE_INSIDE && b->state != FORE_LIFTS) return;
  int x = b->x + fore.return_side * 62 * S5_CELL;
  int y = b->y + 11 * S5_CELL;
  if (!IS_FIRM(CELL_MAT(world_at(x >> S5_SHIFT, y >> S5_SHIFT)))) s5_carry(x, y);
  hero_throw(&wick, fore.return_side * 1020, -480, 13);
  play.safe = num_max(play.safe, 84);
  sound_play(SFX_WHOOSH, 205, 230);
}

/* Where this third of his life ends, and where it begins. With wounds from an earlier fight he is further on in it. */
static int third_ends(void){ return fore.stage == 0 ? fore.whole * 2 / 3 : fore.stage == 1 ? fore.whole / 3 : 1; }
static int third_begins(struct Beast* b){ return num_min(b->most, fore.stage == 0 ? fore.whole : fore.stage == 1 ? fore.whole * 2 / 3 : fore.whole / 3); }

/* The tick in which a sweep is over: later on it comes back once. */
static int sweep_over(void){ return SWEEP_SETS + SWEEP_RUNS + (fore.stage ? SWEEP_TURN + SWEEP_RUNS : 0); }

#define THE_HAMMER 0
#define THE_CLAW 1
/* A hand has done its work and lies there. */
static void lies(struct Beast* b, int hand, int x, int y){
  fore.fists[hand].x = x;
  fore.fists[hand].y = y;
  fore.fists[hand].at = b->age;
}

/* His door swings open. */
static void exhale(struct Beast* b){
  fore.run = 0;
  beast_go(b, FORE_EXHALES);
}

/* A job is done. With teeth he goes straight on to the next, once in the second third and twice in the last, before he has to
 * open his door. */
static void job_over(struct Beast* b){
  if (fore.run-- > 1) beast_go(b, FORE_WAITS);
  else exhale(b);
}

/* ---- What hurts him ---- */

/* Time stands still for a moment, and each of the three blows is seen, heard and felt in its own way. */
static void blow_shows(struct Beast* b, int how, int x){
  int top = fore.floor - FORE_TOP * S5_CELL;
  sound_play(SFX_CRY + 4, 256, 300 + fore.stage * 22);
  if (how == S5_PRESS){
    fore.pressed = 1;
    fore.low = PRESSED_LOW;
    game_stop(9);
    game_shake(3000);
    game_flash(60);
    sound_play(SFX_BLAST_BIG, 250, 170);
    for (int side = -1; side <= 1; side += 2){
      spark_fire(SPARK_SPARK, x + side * 34 * S5_CELL, top, 24, 1200, side * 900, -300, HUE_SODIUM);
      for (int i = 0; i < 5; i++) spark_cloud(b->x + side * (40 + i * 12) * S5_CELL, fore.floor - 900, side * (420 + i * 60), -60 - i * 20, 4600, 50 + i * 4, SKIN_SMOKE);
    }
  } else if (how == S5_LADLE){
    fore.hot = HOT_LONG;
    game_stop(7);
    game_shake(2000);
    game_flash(96);
    sound_play(SFX_WHOOSH, 250, 150);
    spark_fire(SPARK_SPARK, x, top, 50, 1700, 0, -700, HUE_CARBON);
    spark_fire(SPARK_EMBER, x, top, 30, 1100, 0, -300, HUE_CARBON);
    for (int i = -2; i <= 2; i++) spark_cloud(x + i * 9 * S5_CELL, top - 700, i * 70, -330, 4600, 70, SKIN_STEAM);
  } else {
    game_stop(6);
    game_shake(2300);
    game_flash(110);
    sound_play(SFX_BLAST_BIG, 235, 250);
    sound_play(SFX_WHISTLE, 200, 400);
    spark_blast(b->x, b->y, 34, HUE_CARBON);
    spark_fire(SPARK_SPARK, b->x, b->y, 50, 1900, 0, -300, HUE_CARBON);
    for (int side = -1; side <= 1; side += 2)
      for (int i = 0; i < 4; i++) spark_cloud(b->x + side * 32 * S5_CELL, fore.floor - 128 * S5_CELL, side * (260 + i * 90), -200 - i * 60, 4000, 56 + i * 5, SKIN_STEAM);
  }
}

/* One of the three has hit him. A piece of his life goes, and nothing is left over of a third that would not be worth a
 * blow of its own. Whoever is in his box is free. Returns the points. */
static int fells(struct Beast* b, int how, int x){
  int piece = fore.whole / FORE_PIECES + 1;
  int floor = third_ends();
  int points = b->life - piece < floor + piece / 3 ? b->life - floor : piece;
  let_wick_out(b);
  game_learnt(how == LINING ? door_hint : under_hints[how]);
  fore.hits[how]++;
  fore.how = how;
  if (how != LINING){
    fore.knows = how;
    game_learnt(shut_hint);
  }
  fore.heat = 0;
  fore.angry = 1;
  fore.idle = 0;
  fore.run = 0;
  fore.gapes = 0;
  fore.pour = 0;
  b->bore = 0;                      /* for this blow counts to the full, or he would not be where the next third begins */
  blow_shows(b, how, x);
  if (floor > 1 || points < b->life - floor){
    beast_go(b, FORE_REELS);
    return points;
  }
  fore.bell = 0;
  beast_go(b, FORE_ENDS);
  play.safe = num_max(play.safe, FORE_FINISH + 50);
  sound_play(SFX_CLANG, 250, 115);
  return points;
}

/* What gets into his firebox makes it hotter, which takes nothing from him yet, but shows and sounds like a hit. White fire
 * goes through iron, and half of it gets there with the door shut. While he boils over he blows out whatever comes. */
static int fore_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == FORE_ENDS) return fore.fitted ? points : 0;
  if (hue == HUES){
    int how = fore.blow - 1;
    fore.blow = 0;
    return how < 0 ? 0 : fells(b, how, x);
  }
  int gets_in = b->state == FORE_INSIDE || (door_open(b) && fore_touches(b, x, y, 1000) == FORE_HATCH + 1);
  if (!gets_in && hue == HUE_MAGNESIUM && b->state != FORE_WAKES && b->state != FORE_CHANGES && !keeps_shut()){
    points = (points + 1) / 2;
    gets_in = 1;
  }
  if (!gets_in){
    if (!(b->age & 3)) sound_play(SFX_CLANG, 107, 286);
    return 0;
  }
  if (keeps_shut()){
    sound_play(SFX_PUFF, 120, 300);
    b->life++;
    return 1;
  }
  points = num_min(points, HEAT_BITE);
  if (b->state == FORE_REELS) points = (points + 1) / 2;
  fore.heat += points;
  fore.fed = FED_LONG;
  sound_play(SFX_WHOOSH, 130, 210 + num_min(fore.heat, fore.full) * 170 / fore.full);
  spark_fire(SPARK_EMBER, b->x, b->y, 5, 700, 0, -500, hue);
  if (fore.heat >= fore.full) return fells(b, LINING, x);
  b->life++;
  return 1;
}

/* How tall he is, 1/256, so many ticks after the press has met him: it pushes him together, and he comes up again under it.
 * In the first two, between which time stands still, it only touches him. */
static int tall(int t){
  int rises = t - PRESSED_LONG;
  int pops = rises - PRESSED_RISES;
  if (t <= 2 || pops >= PRESSED_POPS) return 256;
  if (rises <= 0) return 256 - (256 - fore.low) * num_min(t - 2, PRESSED_IN) / PRESSED_IN;
  if (pops <= 0) return fore.low + (256 - fore.low) * rises / PRESSED_RISES;
  return 256 + (num_sin(pops * TURN / 2 / PRESSED_POPS) * 18 >> 12);
}

/* Is he there to be hit at all? */
static int stands(void){ return fore.boss && fore.boss->kind && fore.boss->state != FORE_ENDS; }

/* From the second third on he has learnt, if he has teeth: he steps out from under a machine that comes, unless a job holds
 * him where he is, or his open door. Ticks that he will still be held so, at the least. */
static int held_for(struct Beast* b){
  int t = b->timer;
  int open = fore.run > 1 ? 0 : by_third(open_long);
  if (b->state == FORE_WAITS) return 0;
  if (b->state == FORE_EXHALES) return (keeps_shut() ? HAND_BACK : fore.gapes ? GAPES_LONG : by_third(open_long)) - t;
  if (b->state == FORE_REELS) return REEL_LONG - t;
  if (b->state == FORE_HAMMER) return FORE_HIT + FORE_AFTER + open - t;
  if (b->state == FORE_CLAW) return FORE_CATCH + FORE_AFTER + open - t;
  if (b->state == FORE_SWEEPS) return sweep_over() + open - t;
  if (b->state == FORE_DRAGS) return DRAG_SETS + DRAG_RUNS + open - t;
  if (b->state == FORE_QUENCH) return FORE_WATER + open - t;
  return GAPES_LONG;                /* piecework, or he has somebody in his claw */
}
/* Has he learnt it? */
static int is_wary(void){ return fore.teeth && fore.stage; }

#define UNDER_IT 52                 /* cells from his middle within which a machine meets him */
#define UNDER_LEAVES 14             /* ticks that he needs for the way out from there, at the least */
int s5_fore_top(int x, int half_width){
  if (!fore.boss || !fore.boss->kind) return 0;
  int dx = num_abs((fore.boss->x >> S5_SHIFT) - x);
  if (dx >= UNDER_IT || (!stands() && fore.boss->timer > PRESSED_LONG)) return 0;
  /* It is asked for before his own clocks go on. */
  int high = fore.shade > 128 ? FORE_TOP + 12 : dx < 34 + half_width ? FORE_TOP : FORE_SHOULDERS;
  return high * tall(fore.pressed ? fore.pressed + 1 : 0) / 256;
}

int s5_fore_under(int which){
  int strikes;
  int lever;
  if (!stands() || fore.knows == which || s5_machine(which, &strikes, &lever) < 0 || num_abs((fore.boss->x >> S5_SHIFT) - strikes) >= UNDER_IT) return 0;
  return !is_wary() || held_for(fore.boss) >= s5_machine_falls(which) - UNDER_LEAVES;
}

void s5_fore_sees(int which, int x){
  struct Beast* b = fore.boss;
  if (!stands() || num_abs((b->x >> S5_SHIFT) - x) >= UNDER_IT) return;
  game_learnt(under_hints[which]);
  game_learnt(fore.knows < 0 ? lure_hint : lure_hints[fore.knows]);
  fore.looks = LOOKS_LONG;
  fore.comes = which;
  fore.comes_x = x;
  /* The hand that he needs for this lets go of its work. */
  if (fore.knows == which && (b->state == FORE_CLAW || (b->state == FORE_SWEEPS && fore.side > 0))) beast_go(b, FORE_WAITS);
}

int s5_fore_blow(int which, int x, int half_width){
  struct Beast* b = fore.boss;
  if (!stands()) return 0;
  if (!s5_fore_top(x, half_width)){
    fore.looks = 0;
    return 0;
  }
  if (fore.knows == which){
    fore.looks = HOLDS_LONG;
    if (which == S5_PRESS){
      fore.pressed = 1;
      fore.low = PRESSED_HELD;
    }
    game_shake(1300);
    sound_play(SFX_CLANG, 256, 210);
    sound_play(SFX_CLANG, 200, 420);
    spark_fire(SPARK_SPARK, x * S5_CELL, fore.floor - (FORE_TOP + 14) * S5_CELL, 40, 1500, 0, -200, HUE_SODIUM);
    if (fore.parries++ < 3) game_hint(knows_hint);
    return 1;
  }
  fore.looks = 0;
  fore.blow = which + 1;
  beast_harm(b, 1, HUES, x * S5_CELL, b->y, 0, 0);
  return 2;
}

/* ---- What he does ---- */

/* Keep both feet on the main rail. The low chamber is one picture taller than
 * the furnace, and its arms can reach either bath without entering a wall. */
static void fore_begin(struct Beast* b){
  int* p = (int*)&fore;
  for (int i = 0; i < (int)sizeof fore / 4; i++) p[i] = 0;
  fore.boss = b;
  fore.origin = b->home_x;
  fore.floor = land_floor(b->x >> S5_SHIFT, (b->y >> S5_SHIFT) - 8) * S5_CELL;
  fore.whole = b->most * 100 / (100 - game_scars());
  while (b->life <= third_ends() + fore.whole / FORE_PIECES / 3) fore.stage++;
  fore.full = HEAT_FULL * (80 + saved.level * 25) / 100;
  fore.teeth = game_bites();
  fore.knows = -1;
  fore.stay_x = wick.x;
  fore.patience = STAY_LONG;
  b->y = fore.floor - FORE_CENTRE * S5_CELL;
  still_x = b->x;
  still_floor = fore.floor;
}

/* How far his hands get, cells from his middle. The hammer works on the left and on the floor; the claw on the right, and up
 * to the landings. */
#define HAMMER_FAR 173
#define CLAW_FAR 172
#define HAND_ACROSS 30              /* past his middle, both */
#define LANDING_UP 60               /* cells above the rails: whoever holds on to something there is on a landing */
static int on_landing(void){ return wick.mode == HERO_HOLDS && wick.y < fore.floor - LANDING_UP * S5_CELL; }

/* Is Wick where neither of them gets to? */
static int out_of_reach(struct Beast* b){
  int dx = wick.x - b->x >> S5_SHIFT;
  return dx > CLAW_FAR + 30 || dx < (on_landing() ? -HAND_ACROSS - 20 : -HAMMER_FAR - 34);
}

/* One arm may reach a little past the furnace's centreline. Its other limit
 * comes from the shoulder height and the length of its two bones. He aims at where somebody who runs will be: that one has
 * to stop, to turn or to dash. */
#define LEAD_LONG 20                /* ticks ahead */
static void lock_mark(struct Beast* b, int hammer){
  int low = hammer ? -HAMMER_FAR : -HAND_ACROSS;
  int high = hammer ? HAND_ACROSS : CLAW_FAR;
  int x = num_clamp(wick.x + (wick.dash ? 0 : wick.vx * LEAD_LONG), b->x + low * S5_CELL, b->x + high * S5_CELL);
  fore.mark_x = num_clamp(x, (play.arena[0] + 35) * S5_CELL, (play.arena[2] - 30) * S5_CELL);
  fore.mark_y = hammer ? fore.floor - 17 * S5_CELL : num_clamp(wick.y, fore.floor - 149 * S5_CELL, fore.floor - 6 * S5_CELL);
}

/* Has somebody been in a bath for so long that he turns the water on? */
static int bathes_long(void){ return fore.bathed > (fore.teeth ? BATH_SHORT : BATH_LONG) && !fore.crust; }

/* Has a new third begun in which he has done nothing yet? What is new in it has just been said. */
static int third_is_new(void){ return fore.stage && !fore.order; }

/* He goes to where Wick is, as far as his part of the hall reaches. */
#define FOLLOWS_FROM 70              /* cells */
static void follow(struct Beast* b){
  int dx = wick.x - b->x;
  if (num_abs(dx) <= FOLLOWS_FROM * S5_CELL) return;
  int x = b->x + (dx > 0 ? 1 : -1) * (FORE_WALKS + fore.stage * 100);
  b->x = num_clamp(x, fore.origin - FORE_LEFT * S5_CELL, fore.origin + FORE_RIGHT * S5_CELL);
}

/* Where a hand is while it has nothing to do: it hangs at his side, out of the way if Wick would be behind it, or is on its way
 * there from where it lay. */
static void hand_rests(int i, int x, int floor, int* hx, int* hy){
  struct Fist* f = &fore.fists[i];
  int since = fore.boss->age - f->at;
  *hx = x + (i ? CLAW_RESTS : -HAMMER_RESTS) * S5_CELL;
  *hy = floor - (i ? 47 + (num_sin(fore.boss->timer * 17) >> 10) : 29) * S5_CELL - fore.lift[i] * LIFT_HIGH;
  if (!f->at || since >= HAND_BACK) return;
  *hx = blend(f->x, *hx, num_min(since * 256 / HAND_OUT, 256));
  *hy = blend(f->y, *hy, num_clamp((since - HAND_OUT / 2) * 256 / (HAND_BACK - HAND_OUT / 2), 0, 256));
}

/* Piecework: both fists go up beside his helmet, and the whistle blows. */
static int work_beats[8] = {WORK_RISES, 42, 40, 38, 36, 34, 32, 60};   /* ticks from one blow to the next, WORK_BLOWS and the last */
static void work_begins(struct Beast* b){
  fore.till_work = WORK_EVERY;
  fore.beat = 0;
  fore.lands = work_beats[0];
  fore.side = -1;
  fore.run = 0;
  for (int i = 0; i < 2; i++){
    int x;
    int y;
    hand_rests(i, b->x, fore.floor, &x, &y);
    lies(b, i, x, y);
  }
  beast_go(b, FORE_WORKS);
  sound_play(SFX_WHISTLE, 256, 340);
}

/* Look, then commit: a hand on the side where Wick is, every third time along the floor. In the
 * middle, where both could, the hands take turns. Whoever sits in a bath for long, stays in one place, or is where no hand
 * gets to, has the water turned on over him; the last two not as the first thing in a new third, for what is new in that
 * has just been said, and has to be read. */
static void next_job(struct Beast* b){
  if (fore.teeth && fore.stage == 2 && b->life <= fore.whole / FORE_PIECES * 4 / 3 && --fore.till_work <= 0){
    work_begins(b);
    return;
  }
  if (!fore.run) fore.run = fore.teeth ? fore.stage + 1 : 1;
  int t = ++fore.order;
  int x = wick.x >> S5_SHIFT;
  int stays = t > 1 && (fore.stayed > fore.patience || out_of_reach(b));
  fore.blows = 0;
  fore.doubles = fore.stage || fore.angry;
  fore.angry = 0;
  int pours_on = fore.pour ? 0 : bathes_long() ? POURS_BATH : stays ? POURS_HIM : 0;
  if (pours_on || (fore.stage && t % 5 == 2 && !fore.pour)){
    beast_go(b, FORE_QUENCH);
    fore.pour = 1;
    fore.pours_on = pours_on;
    fore.pour_to = fore.floor;
    if (fore.pours_on == POURS_BATH){
      fore.pour_x = (wick.x < fore.origin ? BATH_LEFT : BATH_RIGHT) * S5_CELL;
    } else if (fore.pours_on){
      fore.pour_x = num_clamp(x, play.arena[0] + 14, play.arena[2] - 14) * S5_CELL;
      if (on_landing()) fore.pour_to = land_floor(x, wick.y >> S5_SHIFT) * S5_CELL;
      fore.stayed = 0;
      fore.patience = STAY_AGAIN;
    } else fore.pour_x = num_clamp(x, play.arena[0] + 85, play.arena[2] - 85) * S5_CELL;
    sound_play(SFX_WARN, 245, 179);
    return;
  }
  int far = wick.x - b->x;
  int left = on_landing() ? 0 : num_abs(far) < HAND_ACROSS * S5_CELL ? t & 1 : far < 0;
  fore.side = left ? -1 : 1;
  if (t % 3 == 0 && !on_landing()){
    beast_go(b, FORE_SWEEPS);
    sound_play(SFX_WARN, 248, 215);
    return;
  }
  beast_go(b, left ? FORE_HAMMER : FORE_CLAW);
  lock_mark(b, left);
  sound_play(SFX_WARN, 248, left ? 125 : 310);
}

/* Where the sweeping hand is, 1/256 cells: out by the wall, then to the middle and a little past
 * it, and later back again. */
static int sweep_at(struct Beast* b, int t){
  int p = num_clamp(t - SWEEP_SETS, 0, SWEEP_RUNS);
  if (fore.stage && t > SWEEP_SETS + SWEEP_RUNS + SWEEP_TURN) p = num_max(SWEEP_SETS + SWEEP_RUNS * 2 + SWEEP_TURN - t, 0);
  int x = (b->x >> S5_SHIFT) + fore.side * (SWEEP_FAR - SWEEP_LONG * p / SWEEP_RUNS);
  return num_clamp(x, play.arena[0] + 12, play.arena[2] - 12) * S5_CELL;
}

/* The hand is as high as Wick can leap over with ease, and does not reach into a bath, nor up to
 * the landings. */
static void sweep_tick(struct Beast* b){
  int t = b->timer;
  int run = t - SWEEP_SETS;
  int back = run - SWEEP_RUNS - SWEEP_TURN;
  int moves = (run > 0 && run <= SWEEP_RUNS) || (fore.stage && back > 0 && back <= SWEEP_RUNS);
  int x = sweep_at(b, t);
  if (run == 1 || (fore.stage && back == 1)) sound_play(SFX_WHOOSH, 240, 170);
  if (moves){
    int ahead = back > 0 ? fore.side : -fore.side;
    beast_strike(x, fore.floor - 9 * S5_CELL, HAND_WIDE * S5_CELL, bites(SWEEP_HARM));
    spark_fire(SPARK_SPARK, x, fore.floor - 2 * S5_CELL, 3, 640, ahead * 520, -260, HUE_SODIUM);
    if (t % 6 == 0) game_shake(320);
  }
  if (t < sweep_over()) return;
  lies(b, fore.side < 0 ? THE_HAMMER : THE_CLAW, x, fore.floor - 12 * S5_CELL);
  job_over(b);
}

/* Between his feet it is safe from both hands, so there he lets off steam: it hisses first. */
static void under_tick(struct Beast* b){
  int close = num_abs(wick.x - b->x) < UNDER_WIDE * S5_CELL && wick.y > b->y + 8 * S5_CELL && b->state != FORE_LIFTS && b->state != FORE_INSIDE;
  if (fore.under >= UNDER_LONG){
    int t = ++fore.under - UNDER_LONG;
    if (t == 1) sound_play(SFX_WARN, 220, 400);
    if (t % 4 == 0) for (int i = -2; i <= 2; i++)
      spark_burst(SPARK_DUST, b->x + i * 19 * S5_CELL, fore.floor - 3 * S5_CELL, 1, 160, 0, -260, 22, skin_mix(210, 206, 200, 0), 2);
    if (t < UNDER_WARNS) return;
    fore.under = 0;
    sound_play(SFX_PUFF, 255, 150);
    sound_play(SFX_WHOOSH, 225, 220);
    game_shake(900);
    for (int i = -2; i <= 2; i++){
      int x = b->x + i * 19 * S5_CELL;
      scene_edit(EDIT_POUR, x >> S5_SHIFT, (fore.floor >> S5_SHIFT) - 9, 6, STEAM, 190);
      spark_burst(SPARK_DUST, x, fore.floor - 5 * S5_CELL, 7, 620, 0, -560, 34, skin_mix(226, 222, 216, 0), 3);
    }
    if (num_abs(wick.x - b->x) < (UNDER_WIDE + 6) * S5_CELL && wick.y > b->y + 8 * S5_CELL && !wick.dash) flame_hurt(UNDER_HARM, b->x, wick.y + 6 * S5_CELL);
    return;
  }
  if (close) fore.under++;
  else if (fore.under) fore.under--;
}

/* Who warms himself at a bath, in it or on its rim, and how long; and a bath that has been put
 * out melts again. */
#define CRUST_WIDE 44                /* cells from the middle of a bath to each side, */
#define CRUST_HIGH 14               /* from the rails up, for what has been splashed, */
#define CRUST_THICK 26              /* and down: a bath begins 16 below the rails */
static void bath_tick(void){
  int bath = wick.x < fore.origin ? BATH_LEFT : BATH_RIGHT;
  if (play.warm > 2 && num_abs((wick.x >> S5_SHIFT) - bath) < BATH_NEAR && wick.y > fore.floor - 24 * S5_CELL) fore.bathed += 2;
  else if (fore.bathed) fore.bathed--;
  if (fore.crust && --fore.crust == 0)
    scene_edit(EDIT_SWAP, fore.crust_x - CRUST_WIDE, (fore.floor >> S5_SHIFT) - CRUST_HIGH, CRUST_WIDE * 2, CRUST_HIGH + CRUST_THICK * 2, OBSIDIAN | LAVA << COL_SHIFT);
}

/* How long Wick has been about the same place. */
static void stay_tick(struct Beast* b){
  fore.stay_x = num_toward(fore.stay_x, wick.x, STAY_FOLLOWS);
  if (fore.pour || b->state == FORE_LIFTS || b->state == FORE_INSIDE || b->state == FORE_REELS || b->state == FORE_WORKS) return;
  if (num_abs(wick.x - fore.stay_x) < STAY_NEAR * S5_CELL) fore.stayed++;
  else {
    fore.stayed = num_max(fore.stayed - 3, 0);
    if (!fore.stayed) fore.patience = STAY_LONG;
  }
}

/* This height strikes the shallow part of a bath and leaves room to swim below. */
static int bath_y(void){ return (fore.floor >> S5_SHIFT) - 7; }

/* The wave runs along the floor to both sides from where the hammer has come down. A leap, a puff, either bath or a dash
 * gets one over it. */
static void wave_tick(void){
  for (int i = 0; i < WAVES; i++){
    struct Ripple* w = &fore.waves[i];
    if (!w->t) continue;
    for (int side = -1; side <= 1; side += 2){
      int x = w->x + side * w->t * WAVE_FAST;
      if (x < play.arena[0] * S5_CELL || x > play.arena[2] * S5_CELL) continue;
      if (wick.mode != HERO_SWIMS) beast_strike(x, fore.floor - 5 * S5_CELL, WAVE_WIDE * S5_CELL, bites(SHOCK_HARM));
      if (w->t % 2 == 0) spark_fire(SPARK_SPARK, x, fore.floor - WAVE_HIGH * S5_CELL, 2, 500, side * 530, -330, HUE_SODIUM);
      if (w->t % 3 == 0) spark_burst(SPARK_DUST, x - side * 8 * S5_CELL, fore.floor - 700, 1, 300, side * 160, -260, 30, skin_mix(140, 122, 106, 0), 2);
    }
    if (++w->t > w->lasts) w->t = 0;
  }
}

/* One sets out: in the place of the oldest, if there are too many. */
static void wave_add(int x, int lasts){
  struct Ripple* w = &fore.waves[0];
  for (int i = 1; i < WAVES; i++) if (!fore.waves[i].t || (w->t && fore.waves[i].t > w->t)) w = &fore.waves[i];
  w->x = x;
  w->t = 1;
  w->lasts = lasts;
}

/* A fist of iron meets the floor, or a landing. */
static void comes_down(struct Beast* b, int x, int y, int wave){
  beast_strike(x, y, HAMMER_WIDE * S5_CELL, bites(HAMMER_HARM));
  s5_crush(x >> S5_SHIFT, bath_y(), 31, 30, S5_ARM, b);
  sound_play(SFX_BLAST_BIG, 240, 142);
  game_shake(2310);
  game_flash(29);
  spark_fire(SPARK_SPARK, x, y, 45, 1750, 0, -610, HUE_SODIUM);
  scene_edit(EDIT_SWEEP, x >> S5_SHIFT, bath_y(), 18, 0, -6);
  if (wave) wave_add(x, wave);
}

/* The hammer that lies on the floor is dragged to the side where Wick is, if it gets anywhere there: the second half of a
 * pair, for whoever has only stepped out from under it. */
#define DRAG_AFTER 6                 /* ticks after the blow */
static int drag_begins(struct Beast* b){
  int side = wick.x < fore.mark_x ? -1 : 1;
  int far = side < 0 ? fore.mark_x - num_max(b->x - HAMMER_FAR * S5_CELL, (play.arena[0] + 12) * S5_CELL) : b->x + HAND_ACROSS * S5_CELL - fore.mark_x;
  if (far < DRAG_LEAST * S5_CELL) return 0;
  fore.side = side;
  fore.drag = num_min(far >> S5_SHIFT, DRAG_LONG);
  beast_go(b, FORE_DRAGS);
  sound_play(SFX_WARN, 240, 190);
  sound_play(SFX_CLANG, 140, 120);
  return 1;
}

/* Where it is then, 1/256 cells: first it draws back a little. */
static int drag_at(int t){
  int back = num_min(t, DRAG_SETS) * DRAG_BACK / DRAG_SETS;
  int runs = num_clamp(t - DRAG_SETS, 0, DRAG_RUNS) * (fore.drag + DRAG_BACK) / DRAG_RUNS;
  return fore.mark_x + fore.side * (runs - back) * S5_CELL;
}

/* As with a hand that sweeps, a leap gets one over it with ease. */
static void drag_tick(struct Beast* b){
  int t = b->timer;
  int x = drag_at(t);
  if (t == DRAG_SETS) sound_play(SFX_WHOOSH, 240, 150);
  if (t > DRAG_SETS){
    beast_strike(x, fore.floor - 9 * S5_CELL, HAND_WIDE * S5_CELL, bites(SWEEP_HARM));
    spark_fire(SPARK_SPARK, x, fore.floor - 2 * S5_CELL, 3, 640, fore.side * 520, -260, HUE_SODIUM);
    if (t % 6 == 0) game_shake(320);
  }
  if (t < DRAG_SETS + DRAG_RUNS) return;
  lies(b, THE_HAMMER, x - 7 * S5_CELL, fore.floor - 26 * S5_CELL);
  job_over(b);
}

/* It comes down where Wick was when it was raised, and in the last third the floor has cracked and a wave runs from there. */
static void hammer_tick(struct Beast* b){
  int t = b->timer;
  if (t < FORE_LOCK) lock_mark(b, 1);
  if (t == FORE_HIT) comes_down(b, fore.mark_x, fore.mark_y, fore.stage == 2 ? WAVE_LONG : 0);
  if (t == FORE_HIT + DRAG_AFTER && fore.teeth && fore.stage && !fore.blows && fore.order & 1 && drag_begins(b)) return;
  if (t < FORE_HIT + FORE_AGAIN || (t < FORE_HIT + FORE_AFTER && fore.blows >= fore.doubles)) return;
  lies(b, THE_HAMMER, fore.mark_x - 7 * S5_CELL, fore.mark_y - 9 * S5_CELL);
  if (fore.blows++ < fore.doubles){
    beast_go(b, FORE_HAMMER);
    sound_play(SFX_WARN, 235, 140);
  } else job_over(b);
}

/* The claw searches while high, then snaps shut exactly at the marked point.
 * Touching its glove outside that moment does not cause an invisible grab. */
static void claw_tick(struct Beast* b){
  int t = b->timer;
  if (t < FORE_LOCK) lock_mark(b, 0);
  if (t == FORE_CATCH){
    sound_play(SFX_CLANG, 210, 210);
    if (num_abs(wick.x - fore.mark_x) < CLAW_WIDE * S5_CELL && num_abs(wick.y - fore.mark_y) < (CLAW_WIDE + 1) * S5_CELL && !wick.dash && !play.ember && !play.died && !play.held){
      fore.grab_x = wick.x;
      fore.grab_y = wick.y;
      fore.return_side = wick.x < b->x ? -1 : 1;
      fore.leaps = 0;
      flame_drain(SQUEEZE * 16);
      wick.hurt = 14;
      beast_go(b, FORE_LIFTS);
      sound_play(SFX_BELL, 192, 232);
      return;
    }
  }
  int again = fore.blows < fore.doubles && fore.stage != 1;
  if (t < FORE_CATCH + (again ? FORE_AGAIN : FORE_AFTER)) return;
  lies(b, THE_CLAW, fore.mark_x - 14 * S5_CELL, fore.mark_y - 4 * S5_CELL);
  fore.blows++;
  if (again){
    beast_go(b, FORE_CLAW);
    sound_play(SFX_WARN, 235, 330);
  } else job_over(b);
}

/* Piecework. His hands strike by turns where Wick will be, or as near to him as they get, and a wave runs from each blow;
 * then both come down at once, and the floor shakes as far as the walls. After that his fists are stuck in it, he is out of
 * breath, and his door hangs open for whoever is still there. While he holds the claw over himself the hammer goes on alone. */
static void work_tick(struct Beast* b){
  int t = b->timer;
  int both = fore.beat == WORK_BLOWS;
  int falls = fore.lands - WORK_FALLS;
  if (t < falls && (!fore.beat || t > fore.lands - work_beats[fore.beat] + WORK_LIES)) follow(b);
  if (!both && t <= falls){
    lock_mark(b, fore.side < 0);
    if (!on_landing()) fore.mark_y = fore.floor - 17 * S5_CELL;
  }
  if (t == falls) sound_play(SFX_WARN, 245, both ? 100 : fore.side < 0 ? 150 : 240);
  if (t < fore.lands) return;
  for (int i = 0; i < 2; i++){
    int side = i ? 1 : -1;
    if (!both && side != fore.side) continue;
    int x = both ? b->x + side * WORK_BOTH * S5_CELL : fore.mark_x;
    int y = both ? fore.floor - 17 * S5_CELL : fore.mark_y;
    lies(b, i, x - (i ? 14 : 7) * S5_CELL, y - (i ? 4 : 9) * S5_CELL);
    if (i && fore.looks) continue;
    comes_down(b, x, y, both ? WAVE_FAR : y > fore.floor - LANDING_UP * S5_CELL ? WAVE_LONG : 0);
  }
  if (both){
    fore.gapes = 1;
    fore.heat = num_max(fore.heat, fore.full / 4);
    exhale(b);
    sound_play(SFX_WHOOSH, 230, 130);
    return;
  }
  fore.beat++;
  fore.side = fore.looks ? -1 : -fore.side;
  fore.lands += work_beats[fore.beat];
}

/* While he keeps his door shut he has no use for what he catches: he swings it past himself, and lets it fly to the other
 * side of the hall. */
static void fling_tick(struct Beast* b){
  int s = b->timer * 256 / FLING_LONG;
  int over = (256 - s) * s >> 7;    /* how much each of the three corners of the way counts, 1/256: so that times cells is a place */
  int from = (256 - s) * (256 - s) >> 8;
  int to = 256 - over - from;
  int x = b->x >> S5_SHIFT;
  int y = fore.floor >> S5_SHIFT;
  s5_carry((fore.grab_x >> S5_SHIFT) * from + (x + 60) * over + (x - 56) * to,
           (fore.grab_y >> S5_SHIFT) * from + (y - 190) * over + (y - 128) * to);
  if (b->timer < FLING_LONG) return;
  flame_drain(FLING_HARM * 16);
  wick.hurt = 14;
  hero_throw(&wick, (FLING_TO * S5_CELL - wick.x) / FLING_FLIES, -200, FLING_FLIES / 2);
  play.safe = num_max(play.safe, FLING_FLIES);
  sound_play(SFX_WHOOSH, 240, 170);
  game_shake(1200);
  lies(b, THE_CLAW, wick.x - 18 * S5_CELL, wick.y);
  exhale(b);
}

/* Up into the firebox in the claw. That is where he thinks all fire belongs: he lives on what
 * burns in there, and his life grows by it. One can leap out, or make it too much for him. */
static void carry_tick(struct Beast* b){
  if (b->state == FORE_LIFTS && keeps_shut()) fling_tick(b);
  else if (b->state == FORE_LIFTS){
    int t = b->timer;
    s5_carry(fore.grab_x + (b->x - fore.grab_x) * t / FORE_LIFT_TIME,
             fore.grab_y + (b->y - fore.grab_y) * t / FORE_LIFT_TIME - t * (FORE_LIFT_TIME - t) * 9);
    if (t >= FORE_LIFT_TIME){
      beast_go(b, FORE_INSIDE);
      sound_play(SFX_WHOOSH, 245, 195);
    }
  } else {
    s5_carry(b->x, b->y + 200);
    if (b->timer % BOX_TAKES == 0 && !play.ember){
      flame_drain(16);
      b->life = num_min(b->life + 2, num_max(third_begins(b), b->life));
    }
    if (b->timer >= FORE_WARM_TIME || play.ember){
      let_wick_out(b);
      exhale(b);
    }
  }
}

#define FORE_POURS 61                /* ticks of water */
#define WATER_FALLS 22               /* until it reaches the floor */
#define JET_WIDE 14                  /* cells from its middle within which one is in it */
#define LANDING_LEFT 884            /* cells: the left landing goes from the wall to here, */
#define LANDING_RIGHT 1164          /* the right one from here to the wall */
#define GATE_LEFT 738               /* and there the low passages to the gates begin */
#define GATE_RIGHT 1294

/* Is it water that closes on somebody from both sides? Where bosses bite it does, unless it is meant for something else. */
static int closes(void){ return fore.teeth && !fore.pours_on; }

/* Where curtain i, -1 or 1, comes down, 1/256 cells. */
static int curtain_x(int i){
  int off = fore.pours_on == POURS_HIM ? 5 : fore.pours_on ? 11 : 31;
  if (closes()) off = CLOSES_FROM - (CLOSES_FROM - CLOSES_TO) * num_clamp(fore.pour - FORE_WATER - WATER_FALLS, 0, CLOSES_LONG) / CLOSES_LONG;
  return fore.pour_x + i * off * S5_CELL;
}

/* The height at which its pipe ends, 1/256 cells: near the walls that is below the landings, unless it is for somebody on
 * one of them, and beside the gates below the roof there. */
static int curtain_y(int i){
  int x = curtain_x(i) >> S5_SHIFT;
  if (fore.pour_to != fore.floor) return fore.floor - 202 * S5_CELL;
  if (x < GATE_LEFT || x > GATE_RIGHT) return fore.floor - 76 * S5_CELL;
  return fore.floor - (x < LANDING_LEFT || x > LANDING_RIGHT ? 121 : 172) * S5_CELL;
}

/* The iron floor is hot: what has been poured on it boils off again, now here and now there, so that nobody has to stand in
 * cold water for long; every second time a bit of what lies on a bath that has been put out. White wisps show it. Only a part
 * becomes steam that drifts about: were it all of it, nine thousand cells would be awake for seconds, and the picture would jerk. */
#define BOIL_LONG 170
#define BOIL_WIDE 30
#define BOIL_BIT 12
#define BOIL_HIGH 12                /* cells above the rails, */
#define BOIL_DEEP 20                /* and below, where the sleepers lie, and in the baths */
#define BOIL_STEAMS 4               /* one time in so many there is steam */
#define BOIL_WISPS 6
static void boil_off(void){
  if (!fore.wet) return;
  fore.wet--;
  int over = fore.crust && fore.wet & 1;
  int wide = over ? BOIL_BIT : BOIL_WIDE;
  int x = over ? fore.crust_x + num_spread(CRUST_WIDE - wide) - wide / 2 : play.arena[0] + num_random(play.arena[2] - play.arena[0] - wide);
  int y = fore.floor >> S5_SHIFT;
  for (int i = 0; i < BOIL_WISPS; i++){
    int at = x + num_random(wide);
    if (CELL_MAT(world_at(at, y - 1)) == WATER || CELL_MAT(world_at(at, y + BOIL_DEEP / 2)) == WATER)
      spark_add(SPARK_GLINT, at * S5_CELL, fore.floor + num_spread(1500), num_spread(90), -420 - num_random(700), 24 + num_random(24), skin_mix(214, 220, 224, 0), 3);
  }
  scene_edit(EDIT_SWAP, x, y - BOIL_HIGH, wide, BOIL_HIGH + BOIL_DEEP, WATER | (fore.wet % BOIL_STEAMS ? AIR : STEAM) << COL_SHIFT);
}

/* The water turns the top of a bath to stone, from the two jets outwards, and washes off whoever
 * is in it. */
static void put_out(int time){
  if (!time){
    fore.crust_x = fore.pour_x >> S5_SHIFT;
    fore.crust = BATH_CRUST;
    fore.bathed = 0;
    if (num_abs(wick.x - fore.pour_x) < CRUST_WIDE * S5_CELL && wick.y > fore.floor - 24 * S5_CELL)
      hero_throw(&wick, wick.x < fore.origin ? 760 : -760, -930, 12);
  }
  int wide = num_min(9 + time * 2, CRUST_WIDE);
  scene_edit(EDIT_SWAP, fore.crust_x - wide, (fore.floor >> S5_SHIFT) - CRUST_HIGH, wide * 2, CRUST_HIGH + CRUST_THICK, LAVA | OBSIDIAN << COL_SHIFT);
}

/* A roof pipe sends two separated curtains down. They fall as water through
 * the actual hall, so cold can interrupt a stream and heat makes it steam. With teeth they close in on the place between
 * them, and only a dash goes through. */
#define POUR_ENDS 31                 /* ticks after the last of it until the pipes are gone */
static void water_tick(void){
  if (!fore.pour) return;
  int t = fore.pour++ - FORE_WATER;
  if (t == 0){
    sound_play(SFX_VALVE, 245, 137);
    game_shake(1300);
  }
  if (t == WATER_FALLS) sound_play(SFX_PUFF, 240, 170);
  if (fore.pours_on == POURS_BATH && t >= WATER_FALLS && t < FORE_POURS && (t - WATER_FALLS) % 3 == 0) put_out(t - WATER_FALLS);
  if (t >= 0 && t < FORE_POURS) for (int i = -1; i <= 1; i += 2){
    int x = curtain_x(i);
    int y = curtain_y(i);
    /* Thin: a cell of water on its way down costs as much as twenty at rest, and the rest of a jet is drawn. */
    if (t % 2 == 0) scene_edit(EDIT_POUR, x >> S5_SHIFT, y >> S5_SHIFT, 4, WATER, 60);
    if (closes()){
      if (t > WATER_FALLS / 2 && num_abs(wick.x - x) < JET_WIDE * S5_CELL && wick.y > y && !wick.dash) flame_hurt(JET_HARM, x, wick.y);
    } else if (t % 6 == 0){
      struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, x, y, 0, 1250, JET_HARM, 45);
      s->size = 760;
      s->mat = WATER;
      s->colour = S5_BLUE;
    }
    if (num_abs(wick.x - x) < JET_WIDE * S5_CELL && wick.y > y && t > WATER_FALLS / 2){
      if (t % 3 == 0) spark_burst(SPARK_DUST, wick.x, wick.y, 3, 500, 0, -500, 30, skin_mix(230, 234, 238, 0), 3);
      if (t % 12 == 0) sound_play(SFX_PUFF, 200, 330);
    }
    if (t > WATER_FALLS && t % 3 == 0)
      spark_burst(SPARK_DUST, x, fore.pour_to - 4 * S5_CELL, 2, 560, 0, -430, 30, skin_mix(214, 220, 224, 0), 3);
  }
  if (t == WATER_FALLS) fore.wet = BOIL_LONG;
  if (t >= FORE_POURS + POUR_ENDS) fore.pour = 0;
}

/* He pulls at the chain that lets it out. With teeth he lets go of that as soon as it runs. */
static void quench_tick(struct Beast* b){
  if (fore.teeth ? b->timer > FORE_WATER : !fore.pour) job_over(b);
}

/* Add one bell per later phase, set back from the floor attack. The image of
 * its chain leads up to the place from which it can be cut down with a shot. */
static void fore_add(struct Beast* b){
  int side = fore.stage == 1 ? -1 : 1;
  int x = num_clamp((b->x >> S5_SHIFT) + side * 112, play.arena[0] + 56, play.arena[2] - 61);
  beast_spawn("snuffer", x * S5_CELL, (play.arena[1] + 4) * S5_CELL);
  spark_fire(SPARK_EMBER, x * S5_CELL, (play.arena[1] + 17) * S5_CELL, 14, 700, 0, -260, HUE_STRONTIUM);
  sound_play(SFX_BELL, 215, 175 + fore.stage * 12);
}

/* The bell at the end of the shift. */
static void ring_out(struct Beast* b){
  fore.bell = b->timer;
  sound_play(SFX_BELL, 251, 202);
  spark_fire(SPARK_GLINT, b->x, b->y, 30, 750, 0, -350, HUE_MAGNESIUM);
}

/* Whoever comes close to him when he has finished can ring it. */
#define BELL_WIDE 108                /* cells */
#define BELL_HIGH 85
char* s5_fore_bell(int now, int* x, int* y){
  struct Beast* b = fore.boss;
  if (!b || !b->kind || b->state != FORE_ENDS || b->timer < FORE_RING || fore.bell) return NULL;
  if (num_abs(wick.x - b->x) > BELL_WIDE * S5_CELL || num_abs(wick.y - b->y) > BELL_HIGH * S5_CELL) return NULL;
  *x = b->x;
  *y = fore.floor - (FORE_TOP + 8) * S5_CELL;
  if (now) ring_out(b);
  return "E";
}

/* A shift ends with a bell, hands off the door, then quiet. It rings by itself when Wick stays away from him. */
static void fore_end(struct Beast* b){
  int t = b->timer;
  if (t >= FORE_RELEASE && !fore.bell) ring_out(b);
  if (t < FORE_RING && t % 6 == 0) spark_fire(SPARK_EMBER, b->x + num_spread(5100), b->y, 2, 350, 0, -280, HUE_CARBON);
  if (t < FORE_FINISH) return;
  still_x = b->x;
  still_floor = fore.floor;
  sight_stands("after", still_x >> S5_SHIFT, (still_floor >> S5_SHIFT) - FORE_CENTRE);
  fore.fitted = 1;
  beast_harm(b, 1, HUES, b->x, b->y, 0, 0);
}

/* The carrying states retain aiming and firing controls; the hatch releases
 * Wick even if no input arrives. Preserve the jump for the floor afterwards. */
void s5_fore_steer(struct Pad* pad){
  struct Beast* b = fore.boss;
  if (!b || !b->kind || (b->state != FORE_LIFTS && b->state != FORE_INSIDE)) return;
  if (b->state == FORE_INSIDE && pad->jump) fore.leaps = 1;
  if (b->state == FORE_INSIDE && b->timer > 34 && fore.leaps){
    let_wick_out(b);
    exhale(b);
    return;
  }
  pad->brace = 1;
  pad->jump = 0;
  pad->jump_held = 0;
  pad->dash = 0;
}

/* What works against him is said when it can be done, and goes when it has been, or when the moment is over: that his door
 * is open, until he has boiled over once; that he stands under a machine, to whoever is at its lever, until it has hit him
 * twice; and after a long time without any of that, that there are levers at all. */
#define DOOR_TELLS 2                /* times that it is said at the most, */
#define SHUT_TELLS 2                /* and that it stays shut */
#define LEVER_NEAR 60               /* cells from a lever */
#define IDLE_LONG 1300              /* ticks */
static void teach(struct Beast* b){
  int ready = 0;
  int pulls = 0;
  for (int which = S5_PRESS; which <= S5_LADLE; which++){
    int strikes;
    int lever;
    int wound = s5_machine(which, &strikes, &lever);
    int now = wound > 0 && !third_is_new() && s5_fore_under(which) && num_abs((wick.x >> S5_SHIFT) - lever) < LEVER_NEAR;
    ready += wound > 0;
    pulls |= now;
    if (!now) game_past(under_hints[which]);
    else if (fore.hits[which] < 2 && !(fore.told >> which & 1)) game_hint(under_hints[which]);
    fore.told = now ? fore.told | 1 << which : fore.told & ~(1 << which);
  }
  if (b->state == FORE_EXHALES && b->timer == DOOR_SWINGS && !fore.hits[LINING] && fore.told >> 2 < DOOR_TELLS && !fore.looks && !pulls){
    fore.told += 4;
    game_hint(door_hint);
  }
  if (!door_open(b)) game_past(door_hint);
  if (b->state == FORE_EXHALES && b->timer == HAND_OUT && keeps_shut() && fore.shuts++ < SHUT_TELLS) game_hint(shut_hint);
  fore.idle += !pulls;
  if (fore.idle < IDLE_LONG || ready < 2) return;
  fore.idle = 0;
  game_teach(fore.knows < 0 ? lure_hint : lure_hints[fore.knows]);
}

#define REST_WIDE 48                /* cells from where a hand rests in which Wick would be behind it */
#define LIFT_FAST 14                /* 1/256 of the way in a tick */
/* Run all clocks of his that go on whatever he does. */
static void fore_clocks(struct Beast* b){
  int strikes;
  int lever;
  int known = fore.knows >= 0 && s5_machine(fore.knows, &strikes, &lever) >= 0 && num_abs((b->x >> S5_SHIFT) - strikes) < UNDER_IT;
  int free = b->state == FORE_WAITS || b->state == FORE_HAMMER || b->state == FORE_DRAGS || b->state == FORE_QUENCH || (b->state == FORE_SWEEPS && fore.side < 0);
  int shades = known && (fore.looks || (free && s5_machine(fore.knows, &strikes, &lever) > 0));
  fore.shade = num_toward(fore.shade, shades ? 256 : 0, SHADE_FAST);
  for (int i = 0; i < 2; i++){
    int rests = b->x + (i ? CLAW_RESTS : -HAMMER_RESTS) * S5_CELL;
    int behind = num_abs(wick.x - rests) < REST_WIDE * S5_CELL && wick.y > fore.floor - 60 * S5_CELL;
    fore.lift[i] = num_toward(fore.lift[i], behind ? 256 : 0, LIFT_FAST);
  }
  if (fore.looks) fore.looks--;
  if (fore.fed) fore.fed--;
  if (fore.hot) fore.hot--;
  if (fore.pressed && ++fore.pressed > PRESSED_LONG + PRESSED_RISES + PRESSED_POPS) fore.pressed = 0;
  if (fore.heat && !door_open(b) && b->age % HEAT_FADES == 0) fore.heat--;
  b->kind->line = keeps_shut() ? shut_hint : iron_hint;
  if (fore.hot > HOT_LONG / 2 && b->age % 5 == 0) spark_cloud(b->x + num_spread(20 * S5_CELL), fore.floor - (FORE_TOP - 6) * S5_CELL, num_spread(60), -300, 3000, 46, SKIN_STEAM);
}

/* Separate attack and rest clocks keep every recovery available, including
 * when both arena machines are firing at once. */
static void fore_think(struct Beast* b){
  int t = b->timer;
  if (play.died) return;
  fore_clocks(b);
  wave_tick();
  if (b->state != FORE_WAKES && b->state != FORE_ENDS && b->state != FORE_CHANGES){
    under_tick(b);
    bath_tick();
    water_tick();
    boil_off();
    stay_tick(b);
    teach(b);
  }
  /* The picture is between the two of them, and so shows who comes, and what hangs over him. */
  if (b->state != FORE_ENDS || !fore.bell) game_watch((wick.x + b->x) / 2, -1);
  if (b->state == FORE_WAKES){
    if (t == 25) sound_play(SFX_CLANG, 240, 137);
    if (t == 34) sound_play(SFX_CRY + 4, 256, 256);
    if (t >= 100) beast_go(b, FORE_WAITS);
  } else if (b->state == FORE_WAITS){
    if (!fore.looks) follow(b);
    else if (is_wary() && fore.comes != fore.knows && num_abs((b->x >> S5_SHIFT) - fore.comes_x) < UNDER_IT + 6){
      b->x += (fore.comes_x < fore.origin >> S5_SHIFT ? 1 : -1) * (FORE_WALKS + fore.stage * 100);
      return;
    }
    if (t >= (third_is_new() ? FORE_PAUSE : fore.run ? FORE_GOES_ON : fore.angry || bathes_long() ? (fore.teeth ? FORE_EAGER : FORE_ANGRY) : by_third(rest_long))) next_job(b);
  } else if (b->state == FORE_HAMMER) hammer_tick(b);
  else if (b->state == FORE_DRAGS) drag_tick(b);
  else if (b->state == FORE_WORKS) work_tick(b);
  else if (b->state == FORE_SWEEPS) sweep_tick(b);
  else if (b->state == FORE_CLAW) claw_tick(b);
  else if (b->state == FORE_LIFTS || b->state == FORE_INSIDE) carry_tick(b);
  else if (b->state == FORE_EXHALES){
    int shut = keeps_shut();
    if (t == 1 && !shut) sound_play(SFX_WHOOSH, 200, 171);
    if (t % 9 == 0 && !shut) scene_edit(EDIT_POUR, b->x >> S5_SHIFT, (b->y >> S5_SHIFT) - 27, 3, STEAM, 100);
    if (fore.gapes && t < GAPES_LONG - HAND_BACK) for (int i = 0; i < 2; i++) fore.fists[i].at = b->age;
    if (fore.gapes && t % 14 == 0) spark_cloud(b->x + num_spread(30 * S5_CELL), fore.floor - (FORE_TOP - 20) * S5_CELL, num_spread(200), -260, 3600, 50, SKIN_STEAM);
    if (t < (shut ? HAND_BACK : fore.gapes ? GAPES_LONG : by_third(open_long))) return;
    fore.gapes = 0;
    beast_go(b, FORE_WAITS);
  } else if (b->state == FORE_REELS){
    if (t % 7 == 0) spark_fire(SPARK_EMBER, b->x + num_spread(26 * S5_CELL), b->y, 2, 500, 0, -380, HUE_CARBON);
    if (t < REEL_LONG) return;
    if (fore.stage < 2 && b->life <= third_ends()){
      fore.stage++;
      fore.order = 0;
      beast_go(b, FORE_CHANGES);
      sound_play(SFX_CRY + 4, 256, 256 + fore.stage * 22);
      game_shake(1430);
      fore_add(b);
    } else beast_go(b, FORE_WAITS);
  } else if (b->state == FORE_QUENCH) quench_tick(b);
  else if (b->state == FORE_CHANGES){
    if (t > 90) beast_go(b, FORE_WAITS);
  } else if (b->state == FORE_ENDS) fore_end(b);
  if (b->kind && b->state != FORE_ENDS) sound_loop(LOOP_MACHINE, 115 + fore.stage * 20);
}

/* ---- What he looks like ---- */

/* Inverse kinematics of the iron arms. The fingers curl towards the same
 * point that is tested for contact. The lower bone is mirrored across its axis. An elbow that would come in front of his
 * door swings round to the outside, and on its way points at whoever looks at the picture. */
#define ELBOW_IN 12                 /* cells inwards from the shoulder where it begins to, */
#define ELBOW_SWINGS 24             /* and how many more until it has */
static void arm(int x, int y, int hx, int hy, int claw, int grip){
  int ex;
  int ey;
  int ox;
  int oy;
  int side = claw ? 1 : -1;
  int dx = (hx - x) >> 4;
  int dy = (hy - y) >> 4;
  int length = num_length(dx, dy);
  int reach = (FORE_UPPER + FORE_LOWER + 13) * (S5_CELL / 16);
  if (length > reach){
    hx = x + dx * reach / length * 16;
    hy = y + dy * reach / length * 16;
  }
  skin_elbow(x, y, hx, hy, FORE_UPPER, FORE_LOWER, side, &ex, &ey);
  skin_elbow(x, y, hx, hy, FORE_UPPER, FORE_LOWER, -side, &ox, &oy);
  int out = num_clamp((side * (x - ex) - ELBOW_IN * S5_CELL) / ELBOW_SWINGS, 0, 256);
  ex = blend(ex, ox, out);
  ey = blend(ey, oy, out);
  skin_bone(fore_upper, x, y, ex, ey, !claw, FORE_UPPER);
  skin_bone(fore_lower, ex, ey, hx, hy, !claw, FORE_LOWER);
  skin_part(fore_joint, x, y, num_angle((ex - x) >> 4, (ey - y) >> 4), 0, FORE_DISPLAY, FORE_DISPLAY);
  if (claw){
    int angle = num_angle((hx - ex) >> 4, (hy - ey) >> 4);
    skin_part(fore_claw_a, hx, hy - 1200, angle - grip, 0, 204, 209);
    skin_part(fore_claw_b, hx, hy + 1200, angle + grip, 0, 204, 209);
  } else skin_part(fore_hammer, hx - 14 * S5_CELL, hy, 9, 0, 194, 195);
}

/* A bright factory fire is drawn inside the hole in its torso: the more has been spat into it, the higher and the whiter, and
 * at last it licks out over the top. The painted door and arms are on separate layers, including when the hands fold over it. */
static void firebox(int x, int y, int t, int inside){
  int part = fore.heat * 256 / num_max(fore.full, 1);
  int high = 12 + part * 20 / 256 + fore.fed;
  int bed = y + 14 * S5_CELL;
  skin_limb(x - 21 * S5_CELL, bed, 1850, x + 20 * S5_CELL, bed, 1850, SKIN_HEARTH + 1);
  for (int i = -2; i <= 2; i++){
    int sway = num_sin(t * 27 + i * 111) >> 4;
    int foot = x + i * 8 * S5_CELL;
    int top = y - (high - num_abs(i) * 2) * S5_CELL + sway * 3;
    skin_layer = 3;
    skin_limb(foot, bed, 1400 + part, foot + sway * 2, top, 300 + part, inside ? SKIN_FIRE(HUE_MAGNESIUM, 5) : SKIN_HEARTH + 1);
    skin_layer = 4;
    skin_limb(foot, bed, 800 + part, foot + sway, top + (10 - part / 40) * S5_CELL, 200 + part, part > 150 || inside ? SKIN_FIRE(HUE_CARBON, 7) : SKIN_HEARTH + 2);
  }
  if (fore.fed) skin_ball(x, y, (8 + fore.fed) * S5_CELL, SKIN_FIRE(HUE_CARBON, 7));
  skin_layer = 3;
}

/* The eight lights under his door: one after the other they come on, until he boils over. */
#define HEAT_LIGHTS 8
#define LIGHTS_X -29                /* the first of them, in pixels of the torso from its foot, */
#define LIGHTS_STEP 9               /* the way to the next, */
#define LIGHTS_UP 7                 /* and how high they are */
static void heat_lights(int x, int foot, int wide, int high, int on){
  for (int i = 0; i < HEAT_LIGHTS; i++){
    int at = x + (LIGHTS_X + i * LIGHTS_STEP) * FORE_DISPLAY * wide / 256;
    int lit = i < on;
    skin_limb(at, foot - (LIGHTS_UP + 3) * FORE_DISPLAY * high / 256, lit ? 760 : 640, at, foot - (LIGHTS_UP - 3) * FORE_DISPLAY * high / 256, lit ? 760 : 640,
              lit ? SKIN_FIRE(HUE_CARBON, 7) : S5_RUBBER);
  }
}

/* The sign on his chest says IN. When the bell has rung it turns over: turned goes from 0 to
 * 256, and a little too far on the way. */
#define SIGN_UP 94                  /* pixels from the foot of the torso to the middle of the sign */
static void sign_turns(int move, int t, int x, int floor, int turned){
  int px;
  int py;
  int pa;
  if (turned <= 0 || !act_where(move, t, x, floor, 0, 0, FORE_DISPLAY, fore_torso, &px, &py, &pa)) return;
  int up = SIGN_UP * FORE_DISPLAY / 16;
  skin_part(fore_out, px + (num_sin(pa) * up >> 8), py - (num_cos(pa) * up >> 8), pa, 0, FORE_DISPLAY, FORE_DISPLAY * turned / 256);
}

/* How he is drawn just now, besides his arms: the move and its time, how open his door is (1 shut, 2 open, 3 with Wick
 * behind it, 0 all is out), and how tall he is. */
struct Pose5 {
  int move;
  int t;
  int fire;
  int tall;
};

/* Artwork is selected for the torso rather than double-drawing the hands or
 * hiding them in a baked strike that cannot aim at Wick. */
static void painted_body(struct Pose5* p, int x, int floor){
  int wide = 256 + (256 - p->tall) / 3;
  int px = x;
  int py = floor;
  int pa;
  act_where(p->move, p->t, x, floor, 0, 0, FORE_DISPLAY, fore_torso, &px, &py, &pa);
  int foot = floor + (py - floor) * p->tall / 256;
  int centre = foot - FORE_CENTRE * FORE_DISPLAY * p->tall / 256;
  act_swap(fore_joint, -1);
  act_swap(fore_upper, -1);
  act_swap(fore_lower, -1);
  act_swap(fore_hammer, -1);
  act_swap(fore_claw_a, -1);
  act_swap(fore_claw_b, -1);
  if (p->fire > 1) firebox(px, centre, p->t, p->fire > 2);
  else if (p->fire) skin_ball(px, centre, 1700 + fore.heat * 6, SKIN_HEARTH + 1);
  /* He roars with his door open. While it is shut in truth it is drawn shut, or it would call for a shot. */
  int hinge_x;
  int hinge_y;
  int shuts = p->move == fore_burns && p->fire == 1 && act_where(p->move, p->t, x, floor, 0, 0, FORE_DISPLAY, fore_door, &hinge_x, &hinge_y, &pa);
  if (shuts) act_swap(fore_door, -1);
  if (p->tall != 256) act_squash(wide, p->tall);
  skin_layer = 5;
  act_draw(p->move, p->t, x, floor, 0, 0, FORE_DISPLAY);
  skin_layer = 6;
  if (shuts) skin_part(fore_door, hinge_x, hinge_y, pa, 0, FORE_DISPLAY, FORE_DISPLAY);
  heat_lights(px, foot, wide, p->tall, p->fire ? fore.heat * HEAT_LIGHTS / num_max(fore.full, 1) : 0);
}

/* Metal lies on his helmet and runs down over it to all sides, as far as it gets in the time since it came. */
#define DRIPS 5
#define DRIPS_LONG 110              /* ticks */
static void drips(int x, int y, int age){
  static signed char way[20] = {-24, -56, -33, -4, -12, -61, -17, -30, 1, -63, 4, -14, 13, -61, 21, -36, 25, -56, 34, 14};   /* pixels from its joint */
  if (age >= DRIPS_LONG) return;
  int part = num_min(age * 5 + 40, 256);
  int thin = num_min((DRIPS_LONG - age) * 8, 256);
  for (int i = 0; i < DRIPS; i++){
    int x0 = x + way[i * 4] * FORE_DISPLAY;
    int y0 = y + way[i * 4 + 1] * FORE_DISPLAY;
    int x1 = x0 + (way[i * 4 + 2] - way[i * 4]) * FORE_DISPLAY * part / 256;
    int y1 = y0 + (way[i * 4 + 3] - way[i * 4 + 1]) * FORE_DISPLAY * part / 256;
    skin_layer = 1;
    if (i) skin_limb(x0, y0, 1500 * thin / 256, x + way[i * 4 - 4] * FORE_DISPLAY, y + way[i * 4 - 3] * FORE_DISPLAY, 1500 * thin / 256, SKIN_HEARTH + 1);
    skin_limb(x0, y0, 1300 * thin / 256, x1, y1, 900 * thin / 256, SKIN_HEARTH + 1);
    skin_layer = 2;
    skin_limb(x0, y0, 700 * thin / 256, x1, y1, 420 * thin / 256, SKIN_HEARTH + 2);
  }
}

/* The helmet right after the ladle: it glows, first yellow, then red, over the painted one, and the face is put on again. */
static void hot_helmet(struct Pose5* p, int x, int floor){
  int px;
  int py;
  int pa;
  int part = fore.hot * 256 / HOT_LONG;
  if (!part || !act_where(p->move, p->t, x, floor, 0, 0, FORE_DISPLAY, fore_head, &px, &py, &pa)) return;
  skin_open();
  skin_tint = TONE(part * 190 >> 8, part * 96 >> 8, 0);
  skin_part(fore_head, px, py, pa, 0, FORE_DISPLAY, FORE_DISPLAY);
  skin_close(0);
  skin_tint = 0;
  skin_open();
  if (act_where(p->move, p->t, x, floor, 0, 0, FORE_DISPLAY, fore_jaw, &px, &py, &pa)) skin_part(fore_jaw, px, py, pa, 0, FORE_DISPLAY, FORE_DISPLAY);
  for (int i = 0; i < 2; i++){
    act_nth(i);
    if (act_where(p->move, p->t, x, floor, 0, 0, FORE_DISPLAY, fore_lamp, &px, &py, &pa)) skin_part(fore_lamp, px, py, pa, 0, FORE_DISPLAY, FORE_DISPLAY);
  }
  skin_close(0);
  act_where(p->move, p->t, x, floor, 0, 0, FORE_DISPLAY, fore_head, &px, &py, &pa);
  skin_open();
  drips(px, py, HOT_LONG - fore.hot);
  skin_close(0);
  fire_lamp(px, py - 9000, 26, HUE_CARBON, 400 + part * 7);
}

/* Where the hammer will come down it glows, brighter from tick to tick. */
static void hammer_mark(int x, int y, int t){
  fire_lamp(x, y, 22, HUE_SODIUM, 920 + t * 13);
  if (t % 3 == 0) for (int i = -2; i <= 2; i++)
    spark_add(SPARK_GLINT, x + i * 13 * S5_CELL, y + (14 - (t & 3)) * S5_CELL, 0, -60, 8, fire_tone(HUE_SODIUM, 5), 2 + SPARK_ADD);
}

/* Caution stripes cover the real footprint. */
static void warnings(struct Beast* b){
  int t = b->timer;
  int x = fore.mark_x;
  int y = fore.mark_y;
  if (b->state == FORE_HAMMER && t < FORE_HIT) hammer_mark(x, y, t);
  else if (b->state == FORE_WORKS && t > fore.lands - WORK_FALLS){
    int shines = FORE_HIT + t - fore.lands;
    if (fore.beat < WORK_BLOWS) hammer_mark(x, y, shines);
    else for (int i = -1; i <= 1; i += 2) hammer_mark(b->x + i * WORK_BOTH * S5_CELL, fore.floor - 17 * S5_CELL, shines);
  } else if (b->state == FORE_DRAGS && t < DRAG_SETS){
    int hx = drag_at(t);
    fire_lamp(hx, fore.floor - 9 * S5_CELL, 18, HUE_SODIUM, 700 + t * 20);
    if (t % 3 == 0) for (int i = 0; i < 6; i++)
      spark_add(SPARK_GLINT, hx + fore.side * (20 + i * 22 + t % 9 * 3) * S5_CELL, fore.floor - 3 * S5_CELL, fore.side * 260, -30, 9, fire_tone(HUE_SODIUM, 5), 2 + SPARK_ADD);
  } else if (b->state == FORE_CLAW && t < FORE_CATCH){
    fire_lamp(x, y, 17, HUE_STRONTIUM, 760 + t * 14);
    if (t % 4 == 0) for (int i = -1; i <= 1; i += 2)
      spark_add(SPARK_GLINT, x + i * 20 * S5_CELL, y - 900, -i * 140, 0, 10, fire_tone(HUE_STRONTIUM, 7), 2 + SPARK_ADD);
  } else if (b->state == FORE_SWEEPS && t < SWEEP_SETS){
    int hx = sweep_at(b, 0);
    fire_lamp(hx, fore.floor - 9 * S5_CELL, 18, HUE_SODIUM, 700 + t * 20);
    if (t % 3 == 0) for (int i = 0; i < 7; i++)
      spark_add(SPARK_GLINT, hx - fore.side * (i * 26 + t % 9 * 3) * S5_CELL, fore.floor - 3 * S5_CELL, -fore.side * 260, -30, 9, fire_tone(HUE_SODIUM, 5), 2 + SPARK_ADD);
  }
}

/* The water: the ends of two pipes that drip and glow blue, and then two jets as thick as Wick is long, down to the floor or
 * to the landing on which he stands, with spray where they meet it. */
static void water_draw(void){
  int t = fore.pour - FORE_WATER;
  if (!fore.pour || t > FORE_POURS + WATER_FALLS) return;
  for (int side = -1; side <= 1; side += 2){
    int x = curtain_x(side);
    int y = curtain_y(side);
    int long_ = fore.pour_to - y;
    int from = y + long_ * num_clamp(t - FORE_POURS, 0, WATER_FALLS) / WATER_FALLS;
    int to = y + long_ * num_clamp(t, 0, WATER_FALLS) / WATER_FALLS;
    skin_open();
    skin_limb(x, y - 12 * S5_CELL, 1700, x, y - 3 * S5_CELL, 1700, S5_STEEL);
    skin_layer = 2;
    skin_limb(x - 1900, y - 2 * S5_CELL, 700, x + 1900, y - 2 * S5_CELL, 700, S5_BRASS);
    skin_layer = 3;
    if (t <= 0){
      int drop = (fore.pour + (side > 0) * 11) % 24;
      skin_ball(x, y + drop * drop * 40, 420, SKIN_FIRE(HUE_CRYOLITE, 6));
    } else for (int k = 0; k < 4; k++){
      int y0 = from + (to - from) * k / 4;
      int y1 = from + (to - from) * (k + 1) / 4;
      int x0 = x + (num_sin(t * 60 + k * 190) >> 5);
      int x1 = x + (num_sin(t * 60 + k * 190 + 190) >> 5);
      skin_layer = 3;
      skin_limb(x0, y0, 1250 + k * 90, x1, y1, 1340 + k * 90, SKIN_FIRE(HUE_CRYOLITE, 4));
      skin_layer = 4;
      skin_limb(x0, y0, 560, x1, y1, 620, SKIN_FIRE(HUE_CRYOLITE, 7));
    }
    if (t > WATER_FALLS) for (int i = -2; i <= 2; i++){
      int up = (6 + (num_sin(t * 97 + i * 211) >> 10)) * S5_CELL;
      skin_layer = 5;
      skin_limb(x + i * 900, fore.pour_to - 500, 900, x + i * 2300, fore.pour_to - up, 420, SKIN_FIRE(HUE_CRYOLITE, 6));
    }
    skin_close(0);
    fire_lamp(x, y + 6 * S5_CELL, 20, HUE_CRYOLITE, 1100);
    if (t > 0) for (int i = 1; i <= 2; i++) fire_lamp(x, y + long_ * i / 2, 20, HUE_CRYOLITE, 1300);
  }
}

/* Where the wave runs one plate of the floor after the other tips up, highest at its front, with light under them. */
#define WAVE_PLATES 4
#define PLATE_LONG 9                /* cells */
static void wave_draw(struct Ripple* w){
  if (!w->t) return;
  for (int side = -1; side <= 1; side += 2){
    int x = w->x + side * w->t * WAVE_FAST;
    if (x < play.arena[0] * S5_CELL || x > play.arena[2] * S5_CELL) continue;
    skin_open();
    for (int i = 0; i < WAVE_PLATES; i++){
      int edge = x + side * (PLATE_LONG - i * PLATE_LONG) * S5_CELL;
      int back = edge - side * (PLATE_LONG + 2) * S5_CELL;
      int top = fore.floor - (WAVE_HIGH + 1 - i * 5 + (w->t + i & 1)) * S5_CELL;
      skin_layer = 1;
      skin_limb(edge - side * 700, fore.floor - 300, 1100, edge - side * 300, top + 200, 420, SKIN_HEARTH);
      skin_limb(back, fore.floor - 300, 700, edge - side * 900, top + 900, 900, SKIN_HEARTH);
      skin_layer = 2;
      skin_limb(edge - side * 700, fore.floor - 200, 620, edge - side * 600, top + 900, 200, SKIN_HEARTH + 2);
      skin_layer = 3 + i;
      skin_limb(back, fore.floor - 300, 520, edge + side * 300, top, 420, S5_RUBBER);
      skin_limb(back, fore.floor - 800, 170, edge + side * 300, top - 420, 170, S5_BRASS);
    }
    skin_close(0);
    fire_lamp(x, fore.floor - 8 * S5_CELL, 24, HUE_CARBON, 900);
  }
}

/* Where one of his fists is during piecework, 0 the hammer and 1 the claw: up beside his helmet, on its way down to its
 * mark, or still where it has come down. */
static void work_fist(int i, int x, int floor, int t, int* hx, int* hy){
  int side = i ? 1 : -1;
  struct Fist* f = &fore.fists[i];
  int lifts = num_clamp((fore.boss->age - f->at - WORK_LIES) * 256 / WORK_LIFTS, 0, 256);
  int shivers = lifts == 256 ? num_sin(t * 170 + i * 300) >> 5 : 0;
  *hx = blend(f->x, x + side * HIGH_X * S5_CELL, lifts) + shivers;
  *hy = blend(f->y, floor - HIGH_Y * S5_CELL, lifts);
  int both = fore.beat == WORK_BLOWS;
  if (!both && side != fore.side) return;
  int falls = num_clamp((t - fore.lands + WORK_FALLS) * 256 / WORK_FALLS, 0, 256);
  *hx = blend(*hx, (both ? x + side * WORK_BOTH * S5_CELL : fore.mark_x) - (i ? 14 : 7) * S5_CELL, falls);
  *hy = blend(*hy, (both ? floor - 17 * S5_CELL : fore.mark_y) - (i ? 4 : 9) * S5_CELL, falls * falls >> 8);
}

/* Place the arms on top of the torso, interpolating wrist positions in each
 * state. The falling die and lifting glove are the only large fast motions. */
static void fore_picture(int x, int floor, int state, int t, int flash, int still){
  struct Pose5 p;
  int hand_l;
  int hand_r;
  int ly;
  int ry;
  int grip = 22;
  if (!still){
    hand_rests(THE_HAMMER, x, floor, &hand_l, &ly);
    hand_rests(THE_CLAW, x, floor, &hand_r, &ry);
  }
  p.move = fore_waits;
  p.t = t;
  p.fire = state == FORE_CHANGES ? 2 : 1;
  p.tall = still ? 256 : tall(fore.pressed);
  if (state == FORE_ENDS && t < REEL_LONG && !still) state = FORE_REELS;
  if (state == FORE_HAMMER){
    int part = num_clamp((t - FORE_LOCK) * 256 / (FORE_HIT - FORE_LOCK), 0, 256);
    int held = num_min(t * 256 / FORE_LOCK, 256);
    hand_l = blend(hand_l, fore.mark_x - 7 * S5_CELL, part);
    ly = blend(ly, floor - 145 * S5_CELL, held);
    ly = blend(ly, fore.mark_y - 9 * S5_CELL, part * part >> 8);
    p.move = fore_hammers;
  } else if (state == FORE_CLAW){
    int part = num_clamp((t - FORE_LOCK) * 256 / (FORE_CATCH - FORE_LOCK), 0, 256);
    hand_r = blend(hand_r, fore.mark_x - 14 * S5_CELL, part);
    ry = blend(ry, fore.mark_y - 4 * S5_CELL, part);
    grip = t < FORE_CATCH ? 75 : -13;
    p.move = t < FORE_LOCK ? fore_points : fore_grabs;
  } else if (state == FORE_SWEEPS){
    int part = num_min(t * 256 / (SWEEP_SETS - 6), 256);
    int hx = sweep_at(fore.boss, t);
    if (fore.side < 0){
      hand_l = blend(hand_l, hx, part);
      ly = blend(ly, floor - 12 * S5_CELL, part);
      p.move = fore_hammers;
    } else {
      hand_r = blend(hand_r, hx, part);
      ry = blend(ry, floor - 11 * S5_CELL, part);
      grip = 40;
      p.move = fore_points;
    }
    p.t = num_min(t, FORE_LOCK);
  } else if (state == FORE_DRAGS){
    hand_l = drag_at(t) - 7 * S5_CELL;
    ly = floor - 26 * S5_CELL;
    p.move = fore_hammers;
    p.t = FORE_HIT + num_min(t, DRAG_AFTER);
  } else if (state == FORE_WORKS){
    work_fist(0, x, floor, t, &hand_l, &ly);
    work_fist(1, x, floor, t, &hand_r, &ry);
    grip = -9;
    /* His body goes with the blow that comes, or with the one before for as long as its fist lies there. */
    p.move = t < WORK_RISES - WORK_FALLS || fore.beat == WORK_BLOWS ? fore_burns : fore.side < 0 ? fore_hammers : fore_grabs;
    if (p.move != fore_burns) p.t = num_max((fore.side < 0 ? FORE_HIT : FORE_CATCH) + t - fore.lands, 0);
  } else if (state == FORE_LIFTS || state == FORE_INSIDE){
    /* Once he is in there the claw waits beside the door, and leaves the sight of him free. */
    int part = state == FORE_INSIDE ? num_min(t * 14, 256) : 0;
    hand_r = blend(wick.x - 18 * S5_CELL, x + 76 * S5_CELL, part);
    ry = blend(wick.y, floor - 50 * S5_CELL, part);
    grip = state == FORE_LIFTS ? -9 : 65;
    p.move = state == FORE_LIFTS ? fore_grabs : fore_opens;
    p.fire = keeps_shut() ? 1 : 3;
  } else if (state == FORE_EXHALES){
    if (fore.gapes){
      /* Both fists are stuck in the floor. He pulls at them, now the one, now the other. */
      int tugs = num_sin(t * 40) >> 4;
      ly -= num_max(tugs, 0) * 3;
      ry -= num_max(-tugs, 0) * 3;
      grip = -9;
    }
    if (!keeps_shut()){
      p.fire = 2;
      p.move = fore_opens;
      p.t = t + 12;
    }
  } else if (state == FORE_REELS){
    int shakes = num_sin(t * 70) * num_max(REEL_LONG - t, 0) / REEL_LONG;
    int part = num_min(num_max(REEL_LONG - t, 0) * 10, 256);
    p.fire = 2;
    p.move = fore.how == LINING ? fore_burns : fore_hurt;
    p.t = fore.how == LINING ? t : t % 40;
    /* The arms fly up, or one hand goes to where it hurts. */
    int low = (256 - p.tall) * 40;
    hand_l = blend(hand_l, x - 104 * S5_CELL - shakes, part);
    hand_r = blend(hand_r, x + (fore.how == S5_LADLE ? 44 : 108) * S5_CELL + shakes, part);
    ly = blend(ly, floor - 126 * S5_CELL + low + shakes, part);
    ry = blend(ry, floor - (fore.how == S5_LADLE ? 138 : 146) * S5_CELL + low - shakes, part);
    grip = 60;
    if (fore.how != S5_PRESS) x += shakes >> 2;
  } else if (state == FORE_QUENCH || state == FORE_CHANGES){
    hand_r = x + 119 * S5_CELL;
    ry = floor - 126 * S5_CELL;
    p.move = state == FORE_QUENCH ? fore_points : fore_burns;
  } else if (state == FORE_ENDS){
    int release = fore.bell ? num_clamp((t - fore.bell) * 256 / 70, 0, 256) : 0;
    hand_l = blend(x - 47 * S5_CELL, x - 104 * S5_CELL, release);
    hand_r = blend(x + 13 * S5_CELL, x + 107 * S5_CELL, release);
    ly = blend(floor - 54 * S5_CELL, floor - 20 * S5_CELL, release);
    ry = blend(floor - 49 * S5_CELL, floor - 25 * S5_CELL, release);
    grip = 46 - (release >> 4);
    p.move = fore.bell ? fore_stops : fore_waits;
    p.fire = fore.bell ? 0 : 1;
  }
  if (still){
    p.move = fore_stops;
    hand_l = x - 104 * S5_CELL;
    hand_r = x + 107 * S5_CELL;
    ly = floor - 20 * S5_CELL;
    ry = floor - 25 * S5_CELL;
    p.fire = 0;
  } else if (fore.shade && state != FORE_LIFTS && state != FORE_INSIDE){
    hand_r = blend(hand_r, x + 6 * S5_CELL, fore.shade);
    ry = blend(ry, floor - (FORE_TOP + 4) * p.tall, fore.shade);
    grip = blend(grip, 88, fore.shade);
  }
  skin_open();
  skin_layer = 3;
  painted_body(&p, x, floor);
  int rung = still ? SIGN_TURNS : state == FORE_ENDS && fore.bell ? t - fore.bell - SIGN_WAITS : 0;
  sign_turns(p.move, p.t, x, floor, rung >= SIGN_TURNS ? 256 : num_sin(num_max(rung, 0) * 340 / SIGN_TURNS) / 14);
  skin_layer = 15;
  int base_y = floor - FORE_SHOULDER * FORE_DISPLAY * p.tall / 256;
  arm(x - FORE_SHOULDER_X * FORE_DISPLAY, base_y, hand_l, ly, 0, 0);
  arm(x + FORE_SHOULDER_X * FORE_DISPLAY, base_y, hand_r, ry, 1, grip);
  skin_close(flash);
  if (!still) hot_helmet(&p, x, floor);
}

/* Marks close on what can be hit now: on his open door, and on his helmet, for whoever is at the lever of a machine under
 * which he stands. */
static void fore_draw(struct Beast* b){
  warnings(b);
  if (b->state != FORE_ENDS || !fore.bell){
    fire_lamp(b->x, b->y - 4800, 21, b->state == FORE_INSIDE ? HUE_MAGNESIUM : HUE_CARBON, 1440 + fore.heat * 4);
  }
  fore_picture(b->x, fore.floor, b->state, b->timer, b->flash, 0);
  s5_machines_over();
  water_draw();
  for (int i = 0; i < WAVES; i++) wave_draw(&fore.waves[i]);
  if (b->state == FORE_ENDS || play.died) return;
  if (door_open(b) && !keeps_shut() && b->state != FORE_INSIDE) thing_mark(b->x, fore.floor - FORE_CENTRE * tall(fore.pressed), 30);
  for (int which = S5_PRESS; which <= S5_LADLE; which++){
    int strikes;
    int lever;
    if (s5_machine(which, &strikes, &lever) > 0 && s5_fore_under(which) && num_abs((wick.x >> S5_SHIFT) - lever) < LEVER_NEAR)
      thing_mark(b->x, fore.floor - (FORE_TOP - 26) * S5_CELL, 32);
  }
}

/* The quiet body remains visible after its name plate and health are gone. */
void s5_fore_after(void){
  if ((saved.lamps[play.stratum] & LIT_BOSS) && game_near(still_x, still_floor - 69 * S5_CELL, 115))
    fore_picture(still_x, still_floor, FORE_ENDS, 410, 0, 1);
}

/* Put one of them at the end of the list. */
static int dangers_listed;
static void danger(struct Danger5* d, int kind, int x, int half, int left, int age){
  d += dangers_listed++;
  d->kind = kind;
  d->x = x >> S5_SHIFT;
  d->half = half;
  d->way = 0;
  d->fast = 0;
  d->left = num_max(left, 0);
  d->age = age;
}
/* The same for what runs along the ground: it has a way (-1 or 1) and a speed besides. */
static void danger_runs(struct Danger5* d, int x, int half, int left, int age, int way, int fast){
  danger(d, S5_RUNS, x, half, left, age);
  d += dangers_listed - 1;
  d->way = way;
  d->fast = fast;
}

int s5_fore_dangers(struct Danger5* d){
  struct Beast* b = fore.boss;
  dangers_listed = 0;
  if (!stands()) return 0;
  int t = b->timer;
  /* First what runs along the floor, */
  for (int i = 0; i < WAVES; i++){
    struct Ripple* w = &fore.waves[i];
    if (!w->t) continue;
    int side = wick.x < w->x ? -1 : 1;
    danger_runs(d, w->x + side * w->t * WAVE_FAST, WAVE_WIDE, 0, w->t, side, WAVE_FAST);
  }
  if (b->state == FORE_SWEEPS && t < sweep_over()){
    int back = t > SWEEP_SETS + SWEEP_RUNS;
    danger_runs(d, sweep_at(b, t), HAND_WIDE, (back ? SWEEP_SETS + SWEEP_RUNS + SWEEP_TURN : SWEEP_SETS) - t, back ? t - SWEEP_SETS - SWEEP_RUNS : t,
                back ? fore.side : -fore.side, SWEEP_LONG * S5_CELL / SWEEP_RUNS);
  } else if (b->state == FORE_DRAGS && t < DRAG_SETS + DRAG_RUNS){
    danger_runs(d, drag_at(t), HAND_WIDE, DRAG_SETS - t, t, fore.side, (fore.drag + DRAG_BACK) * S5_CELL / DRAG_RUNS);
  /* and then what comes from above. */
  } else if (b->state == FORE_HAMMER && t <= FORE_HIT) danger(d, S5_FALLS, fore.mark_x, HAMMER_WIDE, FORE_HIT - t, t);
  else if (b->state == FORE_CLAW && t <= FORE_CATCH) danger(d, S5_FALLS, fore.mark_x, CLAW_WIDE, FORE_CATCH - t, t);
  else if (b->state == FORE_WORKS && t <= fore.lands){
    int age = t - fore.lands + num_min(work_beats[fore.beat], FORE_HIT);
    int both = fore.beat == WORK_BLOWS;
    if (age >= 0) for (int i = both ? -1 : 1; i <= 1; i += 2) danger(d, S5_FALLS, both ? b->x + i * WORK_BOTH * S5_CELL : fore.mark_x, HAMMER_WIDE, fore.lands - t, age);
  }
  if (fore.pour && fore.pour < FORE_WATER + FORE_POURS){
    if (closes()) danger(d, S5_STAYS, fore.pour_x, CLOSES_FROM + JET_WIDE, FORE_WATER + WATER_FALLS - fore.pour, fore.pour);
    else danger(d, S5_STAYS, fore.pours_on ? fore.pour_x : curtain_x(wick.x < fore.pour_x ? -1 : 1), JET_WIDE + (fore.pours_on ? 8 : 0), FORE_WATER - fore.pour, fore.pour);
  }
  return dangers_listed;
}

/* Embers and enough living warmth to walk from the last bath to the hearth. */
static void fore_dies(struct Beast* b){
  fore.boss = NULL;
  int x = b->x;
  int y = fore.floor - 12 * S5_CELL;
  spark_fire(SPARK_EMBER, x, b->y, 46, 990, 0, -390, HUE_CARBON);
  for (int i = 0; i < 12; i++)
    spark_carry(x + num_spread(6800), b->y + num_spread(5910), num_spread(450), -num_random(860), CELL(CINDER, FLAME_COL(HUE_CARBON, 6)));
  mote_add(MOTE_FLAME, x, y, 16);
  mote_embers(x, y, 180);
}

/* The Foreman's attacks and armour are tied to its body and the hall circuits. */
void s5_fore_init(void){
  struct Kind* k = beast_kind("foreman", FORE_LIFE, 13 * S5_CELL, 0, fore_think, fore_draw);
  k->flags = KIND_BOSS | KIND_WET;
  k->begin = fore_begin;
  k->touches = fore_touches;
  k->struck = fore_struck;
  k->dies = fore_dies;
  k->line = iron_hint;
}
