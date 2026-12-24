/* Old Hundredweight, the train that runs without a driver: the fight in its hall, its
 * end, and the wreck that stays. Main process.
 *
 * An engine and three wagons run through the hall from tunnel to tunnel, along a
 * straight track. Two of the wagons carry powder and one lamp oil, and what is lit
 * there hurts the train more than anything Wick can spit. So does a lantern that is shot
 * down on it, and green fire that comes along the rails. What he spits at its boiler
 * glances off with a clang; its face, and all of it while it stands still with the fire box
 * open, takes full harm, and bits of its fire fly out for him.
 * The angrier it gets the less of the hall is left to hold on to. From two thirds of its
 * life on it takes the post in the middle along, and brakes under whoever hangs above the
 * track, to blow all its steam up at him. In its last third it runs into the bars at the
 * end of the hall as well, and the roof comes down. When its life is used up it rolls to
 * its last place and shakes there until the boiler bursts. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "teach.h"
#include "deep.h"
#include "stratum1.h"

/* Its measures, cells. */
#define ENGINE_HALF 64               /* from its middle to its front; the cow catcher is before that */
#define ENGINE_TALL 74
#define WAGONS 3
#define OIL_WAGON 1                  /* the one in the middle; the others carry powder */
#define WAGON_LONG 60                /* from one coupling to the next */
#define WAGON_TALL 44
#define CHIMNEY_AT 30                /* its chimney is so far before its middle */
#define CHIMNEY_TOP 76               /* and that high above the rails */
#define BARS_TALL 80
#define MOUTH_SHOWN 38               /* so much of a tunnel is to be seen behind its bars */
#define TUNNEL 120                   /* its middle is so far outside the hall when it sets out: just out of sight */
#define WRECK_AT 408                 /* from the left end of the hall: there it ends. With its wagons to either side it
                                      * fits between the bars, and both posts are out of its way */

/* What it is doing. */
#define TRAIN_AWAY 0                 /* out of sight, in one of the tunnels */
#define TRAIN_RUNS 1
#define TRAIN_STANDS 2               /* and lets off its steam */
#define TRAIN_STUNNED 3              /* after it has run into the bars */
#define TRAIN_BRAKES 4
#define TRAIN_BURSTS 5               /* its life is used up: the boiler is about to go */

#define WAGON_WHOLE 0
#define WAGON_FUSED 1
#define WAGON_GONE 2
#define POWDER_FUSE 46               /* ticks from the spark to the bang */
#define OIL_FUSE 14
#define POWDER_HARM 150              /* what its own wagons do to it, */
#define OIL_HARM 60
#define LANTERN_HARM 110             /* a lantern that falls on it, */
#define RAIL_HARM 24                 /* and green fire in the rails */
#define RAIL_RESTS 50                /* ticks until that gets at it again */
#define BIT_COSTS 20                 /* so much harm to its open fire, and a bit of that flies out */
#define LANTERNS_BACK 2              /* so many times it goes away until those that have fallen hang there again */
#define GLANCES 12                   /* spits that glance off its sides until somebody says so */

/* Out of the tunnel, ticks. */
#define WHISTLES 20
#define BARS_RISE 40
#define SETS_OUT 74
#define FIRST_WAIT -120              /* the first time it takes longer: its name has to be read */
#define STEP_UP 14                   /* how much faster it gets in a tick, */
#define BRAKE 22                     /* and how much slower with its wheels locked, 1/256 cells */
#define CHUFF 6400                   /* a quarter of a turn of its wheels, 1/256 cells: a stroke of one of its two pistons */
#define PLUME_RUNS 40                /* cells of steam above its chimney while it runs, */
#define PLUME_ANGRY 22               /* so many more each time it gets angrier, */
#define PLUME_STANDS 120             /* and when it lets off all it has; */
#define PLUME_MOST 160               /* in its last third that reaches the roof */
#define STANDS_FROM 100              /* it only stops so far inside the hall that all of the engine is in it, cells */

/* While it stands, ticks from when it has come to a halt. */
#define PUFFS 14                     /* it whistles, and puffs rise faster and faster */
#define BLOWS 58                     /* the column, and the whole hall jumps */
#define SPENT 90                     /* there is no steam left: its fire box hangs open */
#define HISSES 230                   /* and there is again: at the sides, along the ground */
#define JETS 254
#define LEAVES 330
#define COAL_FLIES 52                /* ticks that a coal thrown at him is on its way: whoever moves on is not hit */
#define SITS_STILL 45                /* so long in one place, and it throws coals at him from the run, too */
#define STUNNED_LONG 200
#define SPINS 56                     /* so long before it sets off its wheels are spinning on the spot */

/* The hall: three iron posts with a bridge on top of each, cells from its left end and
 * above the rails. They end POST_GAP above those: there Wick runs through below them. */
#define POSTS 3
#define MIDDLE_POST 1
static short post_at[POSTS] = {168, 328, 488};
static short post_high[POSTS];
#define POST_GAP 32
static short bridge_half[POSTS];
/* How high the three are, and half of how long their bridges are: as they stand on the map, and as somebody has hung them in
 * the deep shaft. Between them there is always room for the lanterns, which hang at 104, 232, 424 and 552. */
#define HUNG 4
static short hung[24] = {
  160, 112, 160, 40, 72, 40,
  112, 160, 112, 40, 56, 40,
  112, 144, 176, 40, 56, 40,
  176, 144, 112, 40, 56, 40
};
/* From now on the bridges and their posts are those of that set. */
static void hang(int which){
  for (int i = 0; i < POSTS; i++){
    post_high[i] = hung[which * POSTS * 2 + i];
    bridge_half[i] = hung[which * POSTS * 2 + POSTS + i];
  }
}
#define BRIDGE_THICK 6               /* as land.c makes a floor of metal */
#define POST_BREAKS 600              /* the force of the blasts that take one down: iron resists 150 (edit.h) */

/* saved.spare[1] keeps what the hall looks like after the train: a bit for each post
 * that is gone, and these. */
#define KEPT_LEFT 8                  /* the wreck faces left */

/* The ends of the hall, cells. play.arena says the same, but only while it is shut. */
static int hall_left;
static int hall_right;
static int hall_foot;                /* its rails; or 0 if there is no such hall here */
#define HALL_TALL 224                /* from them up to the roof */

/* What one has to know of it beside what every creature has (beast.h). */
struct Train {
  int v;                             /* its speed, 1/256 cells in a tick, the way it faces */
  int rolled;                        /* how far its wheels have turned, 1/256 cells: they do not while it brakes */
  int plan;                          /* RUN_ of stratum1.h */
  int runs;                          /* so many since it last got angrier */
  int cried;                         /* how angry it has said it is, 1..3 */
  int bars;                          /* how far the bars before the tunnels are down, 0..BARS_TALL */
  int shut;                          /* -1, 1: the end of the hall where they stay down although it comes; or 0 */
  int posts;                         /* a bit for each of those it has taken along */
  int nod;                           /* its nose goes down or up by this, 1/256 of an angle, */
  int nodding;                       /* and so fast */
  int again;                         /* it has already let off its steam once where it stands */
  int over;                          /* it dies now, and nothing holds up the last blow */
  int own;                           /* it is one of its own wagons that hurts it */
  int bent;                          /* how far it has pushed the bars out that it ran into, 1/256 cells */
  int gone;                          /* so many times it has gone away */
  int rail;                          /* ticks until green fire gets at it again */
  int told;                          /* it has been said when its fire box is open, */
  int glanced;                       /* so many spits have glanced off its sides, */
  int dripped;                       /* and what drips from it */
  int wagon[WAGONS];                 /* WAGON_ */
  int place[WAGONS];                 /* the first behind the engine is 0 */
  int fuse[WAGONS];                  /* ticks left */
};
static struct Train train;

/* Something that has been torn off, on its way or where it has come to lie. */
struct Scrap {
  int part;                          /* of the stratum's figures; -1 for a piece of an iron post */
  int long_;                         /* how far it reaches to both sides of its joint, cells; 0 for a wheel */
  int x;                             /* its joint, 1/256 cells */
  int y;
  int vx;
  int vy;
  int angle;                         /* 1/256 of an angle's step */
  int spin;
  int half;                          /* cells from its joint down to what it lies on, when it lies flat */
  int wheel;                         /* it rolls on when it has come down */
  int lies;                          /* ticks for which it has */
};
#define SCRAPS 14

/* What is left when it is over. */
struct Wreck {
  int on;
  int x;                             /* its middle, on the rails, 1/256 cells */
  int y;
  int facing;
  int age;                           /* ticks since the bang */
  int show;                          /* ticks for which the picture still stays with it, while Wick waits */
  int look_x;                        /* and where it is then, cells */
  int look_y;
  int wagon[WAGONS];                 /* those that were still whole go up one after the other */
  struct Scrap scrap[SCRAPS];
};
static struct Wreck wreck;
#define SHOW_AFTER 210               /* ticks of it after the bang, */
#define SHOW_BACK 70                 /* the last ones for the way back to Wick */
#define WRECK_LONG_AGO 4000          /* its age when the stratum is entered later on */
#define WRECK_HEARD 3                /* the bang first, then all that comes down (SFX_WRECK), */
#define WRECK_RINGS 240              /* and only after that each piece by itself */
#define LAMP_LASTS 700               /* ticks until the headlight, which lies about somewhere, has gone out */

/* Pieces of the posts and bridges that it has broken; one that has crumbled is not `on'. */
#define PIECES 12
#define PIECE_LASTS 170              /* ticks for which one lies there before it crumbles */
static struct Scrap piece[PIECES];
static int piece_on[PIECES];
static int next_piece;

/* Its parts, by name in the figures of the stratum. */
#define TORN_FUNNEL 0
#define TORN_DOME 1
#define TORN_ROOF 2
#define TORN_PLATE 3
#define TORN_LAMP 4
#define TORN_WHEEL 5
#define TORN_BOGIE 6
#define TORN_ROD 7
#define TORN_JAW 8
static int torn_part[9];
static int part_body;
static int part_wreck;
static int part_powder;
static int part_oil;

/* What flies off, SCRAPS times: which part, where it was (cells before the middle of
 * the engine and above the rails), how fast it goes (1/16 cells in a tick, the second
 * number upwards), and how far it reaches from its joint, cells: down and to the sides. */
#define TORN 7                       /* numbers for each */
static signed char torn[98] = {
  TORN_FUNNEL, 30, 64, 17, 126, 12, 6,    TORN_DOME, 0, 60, -34, 104, 11, 5,      TORN_ROOF, -46, 66, -62, 84, 7, 20,
  TORN_PLATE, 10, 44, 46, 92, 5, 10,      TORN_PLATE, -18, 46, -18, 118, 5, 10,   TORN_PLATE, 24, 32, 84, 58, 5, 10,
  TORN_PLATE, -8, 30, -92, 46, 5, 10,     TORN_LAMP, 54, 43, 66, 62, 8, 0,        TORN_WHEEL, 7, 18, 52, 34, 16, 0,
  TORN_BOGIE, 42, 14, 98, 22, 10, 0,      TORN_BOGIE, 38, 12, 38, 76, 10, 0,      TORN_ROD, -14, 20, 12, 96, 4, 22,
  TORN_JAW, 42, 24, 40, 60, 9, 8,         TORN_BOGIE, -60, 14, -70, 40, 10, 0
};

/* A block of the roof. */
struct Rock {
  int time;                          /* ticks until it lets go; 0 nothing, below 0 it falls */
  int x;                             /* 1/256 cells */
  int y;
  int vy;
  int angle;                         /* 1/256 of an angle's step */
  int spin;
};
#define ROCKS 8
#define ROCK_WARNS 38                /* ticks for which gravel trickles down there first */
#define ROCK_HARM 13
#define ROCK_HALF 10                 /* cells */
static struct Rock rock[ROCKS];
static int part_stone;

/* ---- Small things ---- */

static int train_touches(struct Beast* b, int x, int y, int r);

/* How angry it is, 1..3: by the thirds of its life. */
static int anger(struct Beast* b){
  int hurt = b->life * 100 / num_max(b->most, 1);
  return hurt < 34 ? 3 : hurt < 67 ? 2 : 1;
}

/* The middle of a wagon behind an engine at x that faces one way, 1/256 cells. */
static int wagon_x(int x, int facing, int i){ return x - facing * ((ENGINE_HALF + 31 + train.place[i] * WAGON_LONG) << 8); }

/* The wagons that are left close up behind the engine. That happens in the tunnel, where nobody sees it. */
static void train_closes_up(void){
  int place = 0;
  for (int i = 0; i < WAGONS; i++) if (train.wagon[i] != WAGON_GONE) train.place[i] = place++;
}

/* Where its steam comes out. */
static int chimney_x(struct Beast* b){ return b->x + b->facing * (CHIMNEY_AT << 8); }
static int chimney_y(struct Beast* b){ return b->y - (CHIMNEY_TOP << 8); }


/* How to beat it, one thing each time that somebody has to begin anew once more who has lost often enough to be told. */
static char* advice[3] = {
  "Its wagons carry powder. One spark on them is enough.",
  "The lanterns hang right over the rails.",
  "When it stands still its jaw hangs open. Spit into the fire behind it."
};

/* It waits in the tunnel on the left with three whole wagons. */
static void train_begin(struct Beast* b){
  for (int i = 0; i < WAGONS; i++) train.wagon[i] = WAGON_WHOLE;
  train_closes_up();
  hall_left = play.arena[0];
  hall_right = play.arena[2];
  play.rim = MOUTH_SHOWN;
  b->y = land_floor(b->x >> 8, b->y >> 8) << 8;
  b->facing = 1;
  b->x = (hall_left - TUNNEL) << 8;
  b->state = TRAIN_AWAY;
  b->timer = FIRST_WAIT;
  train.v = 0;
  train.plan = RUN_THROUGH;
  train.runs = 0;
  train.cried = 0;
  train.bars = 0;
  train.shut = 0;
  train.posts = 0;
  train.nod = 0;
  train.nodding = 0;
  train.again = 0;
  train.over = 0;
  train.own = 0;
  train.bent = 0;
  train.gone = 0;
  train.rail = 0;
  if (game_tries() >= TRIES_SILENT) game_teach(advice[(game_tries() - TRIES_SILENT) % 3]);
}

/* How far outside the hall the last of it is out of sight, cells. */
static int train_length(void){
  int n = 0;
  for (int i = 0; i < WAGONS; i++) if (train.wagon[i] != WAGON_GONE) n = train.place[i] + 1;
  return MOUTH_SHOWN + ENGINE_HALF + n * WAGON_LONG + 6;
}

/* The steam above its chimney throws whoever is in it, up to the first thing that is in its
 * way. Returns how high it gets, cells. */
static int train_scalds(struct Beast* b, int high){
  int x = chimney_x(b);
  for (int up = 0; up < high; up += 10){
    int y = chimney_y(b) - (up << 8);
    if (grip_firm(x, y)) return up;
    if (beast_strike(x, y, 9 << 8, 12)) flame_throw(x, y + 2000, 900);
  }
  return high;
}

/* The whole hall jumps, and nobody stays on a wall or under a bridge who does not hold on: whoever has lost his hold sees
 * the key for that. */
static void train_shakes(int strength){
  game_shake(strength);
  if (!flame_shaken()) return;
  sound_play(SFX_LAND, 200, 256);
  teach_keys(KEYS_HOLD, HOLD_SHOWN);
}

/* A burning coal out of the chimney, which comes down where he is now. */
static void coal_at_him(struct Beast* b){
  int x = chimney_x(b);
  int y = chimney_y(b);
  struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_CARBON, x, y, (wick.x - x) / COAL_FLIES, (wick.y - y) / COAL_FLIES - LOB_WEIGHT * COAL_FLIES / 2, 8, 200);
  s->mat = FLAME;
  s->size = 1000;
  s->glow = 13;
  spark_fire(SPARK_EMBER, x, y, 7, 600, 0, -500, HUE_CARBON);
  sound_play(SFX_SPAT, 200, 150);
}

/* ---- What it breaks ---- */

/* A piece of iron flies off. */
static void piece_throw(int x, int y, int vx, int vy, int angle, int long_, int thick){
  struct Scrap* s = &piece[next_piece];
  piece_on[next_piece] = 1;
  next_piece = (next_piece + 1) % PIECES;
  s->part = -1;
  s->long_ = long_;
  s->x = x;
  s->y = y;
  s->vx = vx;
  s->vy = vy;
  s->angle = angle << 8;
  s->spin = (vx > 0 ? 1 : -1) * (1200 + num_random(3600));
  s->half = thick;
  s->wheel = 0;
  s->lies = 0;
}

/* It runs into a post: iron flies, and the bridge comes down with whoever is on it. */
static void post_breaks(struct Beast* b, int i){
  int x = hall_left + post_at[i];
  int foot = b->y >> 8;
  int top = foot - post_high[i];
  train.posts |= 1 << i;
  for (int y = foot - POST_GAP; y > top; y -= 8) scene_edit(EDIT_BLAST, x, y, 11, POST_BREAKS, HUE_CARBON);
  for (int dx = -bridge_half[i]; dx <= bridge_half[i]; dx += 12) scene_edit(EDIT_BLAST, x + dx, top + 3, 10, POST_BREAKS, HUE_CARBON);
  /* And whatever has been put down on it. */
  scene_edit(EDIT_BLAST, x, top - 10, 13, POST_BREAKS, HUE_CARBON);
  scene_edit(EDIT_BLAST, x, top - 22, 11, POST_BREAKS, HUE_CARBON);
  for (int y = top + 22; y < foot - POST_GAP; y += 40) piece_throw(x << 8, y << 8, b->facing * (500 + num_random(900)), -300 - num_random(900), TURN / 4, 18, 7);
  for (int side = -1; side <= 1; side += 2) piece_throw((x + side * bridge_half[i] / 2) << 8, (top + 3) << 8, side * num_random(500) + b->facing * 260, -num_random(600), 0, bridge_half[i] / 2 - 3, 3);
  spark_fire(SPARK_SPARK, x << 8, b->y - 9000, 60, 1700, b->facing * 700, -400, HUE_SODIUM);
  spark_smoke(x << 8, (top + 6) << 8, 26);
  spark_smoke(x << 8, (foot - 40) << 8, 20);
  if (num_abs(wick.x - (x << 8)) < (bridge_half[i] + 12) << 8 && wick.y > (top - 44) << 8 && wick.y < b->y) flame_throw(x << 8, (top + 40) << 8, 1300);
  train.v = train.v * 5 / 8;
  train.nodding += 900;
  sound_play(SFX_BLAST_BIG, 230, 190);
  sound_play(SFX_CLANG, 256, 110);
  sound_play(SFX_CRUMBLE, 256, 160);
  game_stop(5);
  game_flash(60);
  train_shakes(2600);
}

/* The roof lets go in some places: over his head, and wherever else. */
static void roof_loosens(void){
  for (int i = 0; i < ROCKS; i++){
    struct Rock* r = &rock[i];
    int from = (play.arena[1] + 16) << 8;
    r->x = i == 0 ? wick.x : i == ROCKS / 2 ? wick.x + num_spread(40 << 8) : (hall_left + 40 + num_random(hall_right - hall_left - 80)) << 8;
    int up = grip_ray(r->x, from, 0, -256, 90);
    r->y = up < 0 ? from : from - up;
    r->time = ROCK_WARNS + 6 + i * 11;
    r->vy = 0;
    r->angle = 0;
    r->spin = num_spread(1100);
  }
}

/* It goes to pieces on what it has hit. */
static void rock_breaks(struct Rock* r){
  r->time = 0;
  scene_edit(EDIT_POUR, r->x >> 8, (r->y >> 8) + 2, 7, RUBBLE, 170);
  for (int side = -1; side <= 1; side += 2) spark_cloud(r->x + side * 1500, r->y + 1100, side * 520, -90, 2300, 44, SKIN_STONE);
  for (int i = 0; i < 9; i++) spark_carry(r->x + num_spread(1800), r->y, num_spread(800), -300 - num_random(800), CELL(RUBBLE, COL_RUBBLE));
  sound_play(SFX_CRUMBLE, 240, 190 + num_random(60));
  sound_play(SFX_LAND, 220, 150);
  if (game_near(r->x, r->y, 0)) game_shake(700);
}

/* Gravel trickles down where a block is loose, and then it comes. */
static void rocks_fall(void){
  for (int i = 0; i < ROCKS; i++){
    struct Rock* r = &rock[i];
    if (!r->time) continue;
    if (r->time > 1){
      r->time--;
      if (r->time >= ROCK_WARNS) continue;
      if (r->time % 3 == 0) spark_carry(r->x + num_spread(2000), r->y + 500, num_spread(50), 300 + num_random(500), CELL(RUBBLE, COL_RUBBLE));
      if (r->time % 9 == 0) spark_cloud(r->x + num_spread(1200), r->y + 900, 0, 420, 1500, 40, SKIN_STONE);
      if (r->time == ROCK_WARNS - 1) sound_play(SFX_CRUMBLE, 130, 330);
      continue;
    }
    if (r->time == 1){
      scene_edit(EDIT_BLAST, r->x >> 8, (r->y >> 8) - 1, 9, 170, HUE_CARBON);
      r->y += (ROCK_HALF + 2) << 8;
      r->time = -1;
      sound_play(SFX_CRUMBLE, 200, 230);
    }
    r->vy = num_min(r->vy + 40, 1700);
    r->y += r->vy;
    r->angle += r->spin;
    if (beast_strike(r->x, r->y, (ROCK_HALF + 1) << 8, ROCK_HARM) || grip_firm(r->x, r->y + (ROCK_HALF << 8))) rock_breaks(r);
  }
}

/* What comes down on the train bounces off it. */
static void rocks_hit(struct Beast* b){
  for (int i = 0; i < ROCKS; i++){
    if (rock[i].time >= 0 || !train_touches(b, rock[i].x, rock[i].y, ROCK_HALF << 7)) continue;
    rock_breaks(&rock[i]);
    sound_play(SFX_CLANG, 190, 190);
  }
}

/* What a wagon carries goes up: the powder at once, the oil runs out and burns. */
static void wagon_goes(int x, int rail, int i){
  int y = rail - (22 << 8);
  if (i == OIL_WAGON){
    for (int k = -2; k <= 2; k++) scene_edit(EDIT_POUR, (x >> 8) + k * 9, (y >> 8) - 3, 8, OIL, 230);
    for (int k = -2; k <= 2; k++) scene_edit(EDIT_FIRE, (x >> 8) + k * 9, (y >> 8) - 3, 6, HUE_CARBON, 60);
    sound_play(SFX_CRUMBLE, 256, 200);
    sound_play(SFX_WHOOSH, 256, 170);
    game_flash(50);
    game_shake(1400);
  } else {
    spit_blast(x, y, 24, 90, HUE_CARBON, 0);
    spit_blast(x - 4200, y - 3600, 15, 90, HUE_CARBON, 0);
    spit_blast(x + 3800, y - 5200, 13, 90, HUE_CARBON, 0);
    beast_strike(x, y, 36 << 8, 18);
    sound_play(SFX_BLAST_BIG, 256, 150);
    sound_play(SFX_CLANG, 230, 120);
    game_flash(150);
    game_shake(2800);
    game_stop(7);
  }
  for (int k = 0; k < 40; k++) spark_carry(x + num_spread(5000), y - num_random(3000), num_spread(1100), -num_random(1500), CELL(CINDER, FLAME_COL(HUE_CARBON, 7)));
}

/* What does not come from Wick's mouth hurts it wherever it hits. */
static void train_suffers(struct Beast* b, int points, int x, int y){
  train.own = 1;
  beast_harm(b, points, HUES, x, y, 0, 0);
  train.own = 0;
}

/* A wagon bursts while it runs: that hurts it, and throws it off its pace. */
static void wagon_bursts(struct Beast* b, int i){
  int x = wagon_x(b->x, b->facing, i);
  train.wagon[i] = WAGON_GONE;
  wagon_goes(x, b->y, i);
  if (b->state == TRAIN_RUNS) train.v = train.v * 2 / 5;
  train.nodding += i == OIL_WAGON ? 300 : 1000;
  train_suffers(b, i == OIL_WAGON ? OIL_HARM : POWDER_HARM, x, b->y - (22 << 8));
}

/* ---- What it does ---- */

/* The bars are down whenever no train is due. Where it means to run into them they stay
 * down, for all to see. */
static void tend_bars(struct Beast* b){
  int up = b->state != TRAIN_AWAY || b->timer > BARS_RISE;
  if (!up && train.bars == 0) sound_play(SFX_CLANG, 160, 200);
  train.bars = num_toward(train.bars, up ? 0 : BARS_TALL, up ? 3 : 5);
}

/* It is about to set out: what for? */
static void plan_run(struct Beast* b){
  int angry = anger(b);
  int side = b->x < (hall_left + hall_right) << 7 ? 1 : -1;
  if (angry > train.cried){
    train.cried = angry;
    train.runs = 0;
    sound_play(SFX_CRY, 256, 236 + angry * 20);
  } else sound_play(SFX_WHISTLE, 256, 256);
  train.runs++;
  train.plan = RUN_THROUGH;
  if (angry == 2 && train.runs % 2 == 0) train.plan = RUN_BRAKES;
  if (angry == 3) train.plan = train.runs % 3 == 1 ? RUN_RAMS : train.runs % 3 == 2 ? RUN_BRAKES : RUN_THROUGH;
  train.shut = train.plan == RUN_RAMS ? side : 0;
  if (train.shut){
    train.bent = 0;
    sound_play(SFX_CLANG, 256, 150);
  }
  game_shake(500);
}

/* Will it break this post when it gets there? The one in the middle from its second third
 * on, and those at the sides on its way into the bars. */
static int shall_break(struct Beast* b, int i){
  if (train.posts >> i & 1) return 0;
  if (i == MIDDLE_POST) return train.cried >= 2;
  return train.plan == RUN_RAMS && (i > MIDDLE_POST) == (b->facing > 0);
}

/* In the tunnel. Its light and its whistle come before it, and what it will break already
 * trembles. */
static void train_waits(struct Beast* b){
  sound_loop(LOOP_ENGINE, 70);
  if (b->timer == WHISTLES) plan_run(b);
  if (b->timer > SETS_OUT){
    b->facing = b->x < (hall_left + hall_right) << 7 ? 1 : -1;
    b->x = (b->facing > 0 ? hall_left - TUNNEL : hall_right + TUNNEL) << 8;
    train_closes_up();
    train.v = 560;
    beast_go(b, TRAIN_RUNS);
  }
}

/* Dust from the posts that it is coming for. */
static void posts_tremble(struct Beast* b){
  int runs = b->state == TRAIN_RUNS;
  if (!runs && (b->state != TRAIN_AWAY || b->timer <= WHISTLES)) return;
  if (b->timer % 40 == WHISTLES + 1) sound_play(SFX_CRUMBLE, 120, 330);
  for (int i = 0; i < POSTS; i++){
    if (!shall_break(b, i) || b->timer % 4) continue;
    int x = (hall_left + post_at[i]) << 8;
    int top = b->y - (post_high[i] << 8);
    spark_add(SPARK_DUST, x + num_spread(bridge_half[i] << 8), top + 1800, num_spread(60), 100 + num_random(260), 44, skin_mix(160, 146, 130, 0), 1);
  }
}

/* It is time to brake: its chimney would come to stand where he is, or already past him,
 * and it would still be in the hall. */
static int shall_brake(struct Beast* b){
  int f = b->facing;
  int from = (hall_left + STANDS_FROM) << 8;
  int to = (hall_right - STANDS_FROM) << 8;
  int there = b->x + f * (train.v * train.v / (2 * BRAKE));
  if (there < from || there > to) return 0;
  if ((there + f * (CHIMNEY_AT << 8) - wick.x) * f >= 0) return 1;
  /* He is farther on than it can stop: then at the last moment. */
  there += f * train.v;
  return there < from || there > to;
}

/* It has run into the bars: the whole hall feels that, and it needs a while. */
static void train_crashes(struct Beast* b){
  int nose = b->x + b->facing * (ENGINE_HALF << 8);
  train.v = 0;
  train.nodding += 1500;
  train.bent = 5200;
  sound_play(SFX_BLAST_BIG, 256, 150);
  sound_play(SFX_CLANG, 256, 90);
  spark_fire(SPARK_SPARK, nose, b->y - 8000, 70, 1900, -b->facing * 800, -500, HUE_SODIUM);
  for (int i = 0; i < 9; i++) spark_cloud(nose, b->y - i * 2100, -b->facing * (500 + num_random(900)), -num_random(300), 2600 + num_random(1500), 60 + num_random(30), i & 1 ? SKIN_STONE : SKIN_STEAM);
  game_stop(8);
  game_flash(110);
  train_shakes(2800);
  roof_loosens();
  beast_go(b, TRAIN_STUNNED);
}

/* Through the hall, and what it does on its way. */
static void train_runs(struct Beast* b){
  int f = b->facing;
  int past = f > 0 ? (b->x >> 8) - hall_right : hall_left - (b->x >> 8);
  int near = num_max(0, 256 - (num_abs(b->x - wick.x) >> 9));
  int inside = b->x > hall_left << 8 && b->x < hall_right << 8;
  int fastest = 580 + train.cried * 200 + (train.plan == RUN_RAMS ? 120 : 0);
  int nose = b->x + f * (ENGINE_HALF << 8);
  sound_loop(LOOP_ENGINE, 90 + near * 160 / 256);
  train.v = num_toward(train.v, fastest, STEP_UP);
  b->x += f * train.v;
  train.rolled += train.v;
  if (b->timer % 5 == 0) game_shake(near * 3);
  /* The cow catcher throws what lies on the track out of its way. */
  if (b->timer % 2 == 0) scene_edit(EDIT_SWEEP, (nose >> 8) + f * 8, (b->y >> 8) - 5, 7, f * 11, -6);
  for (int i = 0; i < POSTS; i++)
    if (shall_break(b, i) && (nose - ((hall_left + post_at[i]) << 8)) * f > 0) post_breaks(b, i);
  for (int i = 0; i < PIECES; i++){
    struct Scrap* s = &piece[i];
    if (!piece_on[i] || !s->lies || num_abs(s->x - nose) > 14 << 8) continue;
    s->lies = 0;
    s->vx = f * (train.v + num_random(500));
    s->vy = -600 - num_random(900);
    s->spin = f * (1500 + num_random(4000));
    sound_play(SFX_CLANG, 220, 200 + num_random(60));
  }
  if (inside){
    int plume = PLUME_RUNS + (train.cried - 1) * PLUME_ANGRY;
    train_scalds(b, plume);
    /* A cloud with every stroke of a piston. */
    if (train.rolled / CHUFF != (train.rolled - train.v) / CHUFF) spark_cloud(chimney_x(b), chimney_y(b) - 1200, f * 260, -plume * 12 - 200, 3700 + num_random(900), 62, SKIN_STEAM);
    /* Coals fly out of the chimney, and some at him if he makes himself at home. */
    if (b->timer % (train.cried > 1 ? 15 : 24) == 0){
      struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_CARBON, chimney_x(b), chimney_y(b), num_spread(600) + f * 200, -900 - num_random(700), 8, 200);
      s->mat = FLAME;
      s->size = 660;
      s->glow = 9;
    }
    if (b->timer % 34 == 0 && play.still > SITS_STILL) coal_at_him(b);
  }
  if (train.plan == RUN_BRAKES && shall_brake(b)){
    train.plan = RUN_THROUGH;
    train.again = 0;
    sound_play(SFX_BRAKES, 256, 256);
    beast_go(b, TRAIN_BRAKES);
  } else if (train.plan == RUN_RAMS && (f > 0 ? nose > (hall_right - 12) << 8 : nose < (hall_left + 12) << 8)){
    train.plan = RUN_THROUGH;
    train_crashes(b);
  } else if (past > train_length()){
    beast_go(b, TRAIN_AWAY);
    b->timer = train.cried > 2 ? 14 : 4;
    if (++train.gone % LANTERNS_BACK == 0 && thing_again("lantern", hall_left, hall_right)) sound_play(SFX_CLANG, 120, 380);
  }
}

/* Its wheels are locked, and it slides to a halt. */
static void train_brakes(struct Beast* b){
  sound_loop(LOOP_ENGINE, 90);
  train.v = num_max(train.v - BRAKE, 0);
  b->x += b->facing * train.v;
  for (int i = 0; i < 3; i++) spark_fire(SPARK_SPARK, b->x + b->facing * (i * 40 - 38) * 256, b->y - 200, 2, 700, b->facing * (300 + train.v / 2), -260, HUE_SODIUM);
  if (b->timer % 4 == 0) game_shake(700);
  if (train.v) return;
  sound_play(SFX_CLANG, 256, 130);
  train.nodding -= 700;
  train_shakes(1800);
  beast_go(b, TRAIN_STANDS);
}

/* What he is told when its door hangs open for the first time, for as long as it does. */
static char* jaw_hint = "Its steam is spent, and its jaw hangs open. Into the fire behind it. Now!";

/* For so many ticks its wheels have been spinning on the spot, because it is about to set off; -1 if they are not. */
static int spinning(struct Beast* b){
  int t = -1;
  if (b->state == TRAIN_STUNNED) t = b->timer - STUNNED_LONG + SPINS;
  if (b->state == TRAIN_STANDS && (train.cried <= 2 || train.again)) t = b->timer - LEAVES + SPINS;
  return num_max(t, -1);
}

/* They do so with a whistle and in jerks that come faster and faster. With each of them it ducks, a white puff goes up, and
 * a fan of sparks flies out behind its wheels: whoever stands in its way has been told. */
static void train_spins(struct Beast* b){
  int t = spinning(b);
  int f = b->facing;
  if (t < 0) return;
  if (t == 0) sound_play(SFX_WHISTLE, 220, 300);
  train.rolled += num_min(400 + t * 50, 2600);
  if (t != 2 && t != 18 && t != 31 && t != 41 && t != 49) return;
  for (int i = 0; i < 2; i++){
    /* Out of whatever lies on the rails. */
    int x = b->x + f * (i * 40 - 38) * 256;
    int y = b->y - 300;
    while (y > b->y - 6000 && IS_FIRM(CELL_MAT(world_at(x - f * 1100 >> 8, y - 700 >> 8)))) y -= 512;
    spark_burst(SPARK_SPARK, x - f * 600, y - 500, 14, 700, -f * (1000 + t * 12), -700 - t * 6, 20, fire_tone(HUE_SODIUM, 7), 3 + SPARK_ADD);
  }
  spark_cloud(chimney_x(b), chimney_y(b) - 900, -f * 60, -460 - t * 9, 3000 + t * 40, 44, SKIN_STEAM);
  sound_play(SFX_CLANG, 90 + t * 2, 120 + t);
  train.nodding -= 260 + t * 6;
  game_shake(400 + t * 12);
}

/* It stands: all its steam goes up at whoever is above it, which makes the hall jump; then
 * its door hangs open for a while; and at last it has enough again for two jets along
 * the ground, and leaves. In its last third it does all that twice. */
static void train_stands(struct Beast* b){
  int t = b->timer;
  int f = b->facing;
  int most = train.cried > 2 ? PLUME_MOST : PLUME_STANDS;
  sound_loop(LOOP_ENGINE, 60);
  if (t == PUFFS) sound_play(SFX_WHISTLE, 220, 340);
  if (t > PUFFS && t < BLOWS && t % (t > BLOWS - 20 ? 5 : 9) == 0) spark_cloud(chimney_x(b), chimney_y(b) - 700, 0, -200 - t * 9, 1500 + t * 30, 34, SKIN_STEAM);
  if (t == BLOWS){
    sound_play(SFX_BLAST, 256, 330);
    train.nodding -= 500;
    train_shakes(2300);
  }
  if (t >= BLOWS && t < SPENT){
    sound_loop(LOOP_HISS, 256);
    int high = train_scalds(b, num_min((t - BLOWS + 1) * 16, most));
    if (t % 2 == 0) spark_cloud(chimney_x(b) + num_spread(300), chimney_y(b) - 1000, num_spread(130), -num_min(high * 24 + 400, 3000), 2900 + high * 10, 30, SKIN_STEAM);
  }
  if (t == SPENT){
    sound_play(SFX_CLANG, 220, 190);
    if (!train.told) game_warn(jaw_hint);
    train.told = 1;
  }
  if (t > SPENT && t < HISSES && (t - SPENT) % (train.cried > 2 ? 24 : 40) == 12) coal_at_him(b);
  if (t > SPENT && t < HISSES && t % 4 == 0) spark_fire(SPARK_EMBER, b->x + f * (58 << 8), b->y - (30 << 8) + num_spread(1500), 2, 500, f * 420, -160, HUE_CARBON);
  if (t == HISSES){
    sound_play(SFX_WARN, 230, 180);
    game_past(jaw_hint);
  }
  if (t > HISSES && t < JETS && t % 5 == 0)
    for (int s = -1; s <= 1; s += 2) spark_cloud(b->x + s * 15800, b->y - 1000, s * 300, -60, 1100, 22, SKIN_STEAM);
  if (t >= JETS && t < JETS + 40){
    sound_loop(LOOP_HISS, 256);
    for (int s = -1; s <= 1; s += 2){
      if (t % 2 == 0) spark_cloud(b->x + s * 15800, b->y - 1300 - num_random(500), s * (700 + num_random(1500)), -num_random(120), 1700 + num_random(1700), 20 + num_random(16), SKIN_STEAM);
      beast_strike(b->x + s * (15500 + (t - JETS) * 260), b->y - 2000, 3600, 13);
      if (t % 6 == 0) scene_edit(EDIT_POUR, (b->x >> 8) + s * (64 + t - JETS), (b->y >> 8) - 6, 6, STEAM, 90);
    }
  }
  train_spins(b);
  if (t < LEAVES) return;
  if (train.cried > 2 && !train.again){
    train.again = 1;
    beast_go(b, TRAIN_STANDS);
    return;
  }
  sound_play(SFX_CLANG, 230, 170);
  train.v = 100;
  train.nodding -= 500;
  beast_go(b, TRAIN_RUNS);
}

/* It has hurt itself, and everything in it hangs open. */
static void train_rests(struct Beast* b){
  if (b->timer % 9 == 0) spark_cloud(chimney_x(b), chimney_y(b), -b->facing * num_random(700), -260 - num_random(300), 1700 + num_random(1300), 60 + num_random(50), SKIN_SMOKE);
  if (b->timer % 13 == 0) spark_cloud(b->x + num_spread(12000), b->y - 6000 - num_random(9000), num_spread(300), -500, 1300, 34, SKIN_STEAM);
  train.bent = num_toward(train.bent, 1900, 160);
  if (b->timer == STUNNED_LONG - 50) sound_play(SFX_GATE, 200, 330);
  train_spins(b);
  if (b->timer < STUNNED_LONG) return;
  train.shut = 0;
  sound_play(SFX_CLANG, 230, 170);
  train.v = 60;
  beast_go(b, TRAIN_RUNS);
}

/* Nobody stands in its way: neither before the engine nor before a wagon. */
static void train_runs_over(struct Beast* b){
  int f = b->facing;
  for (int i = 0; i < WAGONS; i++)
    if (train.wagon[i] != WAGON_GONE) beast_strike(wagon_x(b->x, f, i), b->y - (20 << 8), 25 << 8, 16);
  if (beast_strike(b->x + f * 11500, b->y - (24 << 8), 28 << 8, 20) || beast_strike(b->x - f * 6000, b->y - (36 << 8), 37 << 8, 20))
    flame_throw(b->x - f * 9000, b->y + 5000, 1500);
}

/* Its blasts tear holes in the track. Whoever lies low in one is out of reach of its wheels, but not of what drips from
 * it: boiling water. */
#define LOW 6                        /* cells below the rails, from */
#define LOWEST 40                    /* and to which that reaches him */
#define DRIP_HARM 5
static void train_drips(struct Beast* b){
  int low = wick.y - b->y >> 8;
  if (low < LOW || low > LOWEST || !train_touches(b, wick.x, b->y - 2000, 0)) return;
  sound_loop(LOOP_HISS, 160);
  if (b->timer % 3 == 0) spark_cloud(wick.x + num_spread(2600), b->y - 500, num_spread(120), 460 + num_random(400), 1300 + num_random(500), 18, SKIN_STEAM);
  if (!flame_hurt(DRIP_HARM, wick.x, b->y) || train.dripped) return;
  train.dripped = 1;
  game_teach("Down there its wheels do not reach you. Its boiling water does.");
}

/* The fuses burn down. Everybody shall see what comes of it: a wagon that is about to
 * leave the hall bursts there and then. */
static void tend_wagons(struct Beast* b){
  for (int i = 0; i < WAGONS && b->kind && b->state != TRAIN_BURSTS; i++){
    if (train.wagon[i] != WAGON_FUSED) continue;
    int x = wagon_x(b->x, b->facing, i);
    int ahead = b->facing > 0 ? hall_right - (x >> 8) : (x >> 8) - hall_left;
    spark_fire(SPARK_SPARK, x, b->y - (44 << 8), 2, 700, 0, -300, HUE_CARBON);
    if (train.fuse[i] % 16 == 0) sound_play(SFX_WARN, 170, 300);
    if (--train.fuse[i] <= 0 || ahead < WAGON_LONG / 2) wagon_bursts(b, i);
  }
}

/* Fire gets at what a wagon carries. */
static void wagon_lights(int i){
  if (train.wagon[i] != WAGON_WHOLE) return;
  train.wagon[i] = WAGON_FUSED;
  train.fuse[i] = i == OIL_WAGON ? OIL_FUSE : POWDER_FUSE;
  sound_play(SFX_WHOOSH, 220, 300);
}

/* A lantern that falls on it breaks there, and its oil runs into the engine or onto what a
 * wagon carries. */
static void lanterns_hit(struct Beast* b){
  for (int i = 0; i < BEASTS && b->state != TRAIN_BURSTS; i++){
    struct Beast* l = &beasts[i];
    if (!l->kind || l->state != 1 || !thing_same(l->kind->name, "lantern")) continue;
    int x = l->x;
    int y = l->y;
    int part = train_touches(b, x, y, 1500);
    if (!part) continue;
    beast_harm(l, 999, HUES, x, y, 0, 0);
    if (part > 2){
      wagon_lights(part - 3);
      continue;
    }
    if (b->state == TRAIN_RUNS) train.v /= 2;
    train.nodding += 900;
    b->burning = 110;
    b->burn_hue = HUE_CARBON;
    spark_blast(x, y, 16, HUE_CARBON);
    for (int k = 0; k < 24; k++) spark_carry(x + num_spread(3000), y, b->facing * train.v / 2 + num_spread(900), -200 - num_random(1100), CELL(CINDER, FLAME_COL(HUE_CARBON, 7)));
    sound_play(SFX_CLANG, 256, 120);
    game_flash(70);
    game_shake(1700);
    game_stop(5);
    train_suffers(b, LANTERN_HARM, x, y);
  }
}

/* It is iron on iron: green fire that runs along the rails goes up into its wheels. */
static void rails_bite(struct Beast* b){
  if (train.rail && train.rail--) return;
  for (int k = -1; k <= 1; k++){
    int x = b->x + k * 40 * 256;
    int c = world_at(x >> 8, (b->y >> 8) + 2);
    if (CELL_MAT(c) != HOTMETAL || FIRE_HUE(CELL_COL(c)) != HUE_COPPER) continue;
    train.rail = RAIL_RESTS;
    if (b->state == TRAIN_RUNS) train.v = train.v * 3 / 4;
    spark_fire(SPARK_SPARK, x, b->y - 1500, 26, 1500, 0, -500, HUE_COPPER);
    spark_fire(SPARK_SPARK, b->x, b->y - 12000, 14, 1100, 0, -300, HUE_COPPER);
    sound_play(SFX_CLANG, 230, 230);
    game_shake(900);
    train_suffers(b, RAIL_HARM, x, b->y);
    return;
  }
}

/* Its nose hangs on a spring: down while it brakes, up when it pulls. */
static void train_nods(struct Beast* b){
  int goal = b->state == TRAIN_BRAKES ? 2300 : b->state == TRAIN_RUNS && train.v < 500 ? -900 : 0;
  train.nodding += (goal - train.nod) / 14 - train.nodding / 7;
  train.nod = num_clamp(train.nod + train.nodding, -4000, 4000);
}

/* ---- Its end ---- */

#define BURST_LONG 214               /* ticks from the last blow to the bang: */
#define BURST_HEARD 9                /* when what is to be heard of it begins, which lasts until the bang (SFX_BOILER), */
#define BURST_ARRIVES 160            /* when it has to be where it ends, */
#define BURST_STILL 18               /* and at last a moment in which nothing moves or sounds */
#define SEAMS 8
/* Where steam comes out of its seams, one after the other: cells before the middle and
 * above the rails, and which way, 1/4 cells in a tick, the second number upwards. */
static signed char seam[32] = {
  -16, 66, -3, 12,   18, 62, 5, 11,   46, 56, 9, 8,   -30, 30, -13, 2,
  2, 20, 2, -9,      58, 34, 15, 1,   -4, 70, -1, 15,  30, 26, 8, -7
};

/* Its life is used up. That is not the end yet: it comes, or rolls, to the place where it
 * will lie, and everybody has to see that. */
static int train_ends(struct Beast* b){
  if (train.over) return 0;
  beast_go(b, TRAIN_BURSTS);
  b->burning = 0;
  train.shut = 0;
  train.v = num_min(train.v, 500);
  if (play.ember) flame_gain(12);
  for (int i = 0; i < SPITS; i++) if (spits[i].side == SPIT_THEIRS) spits[i].side = 0;
  for (int i = 0; i < ROCKS; i++) if (rock[i].time > 0) rock[i].time = 0;
  game_taught();
  sound_music(MUSIC_NONE);
  sound_play(SFX_BOSS_HURT, 256, 180);
  game_stop(10);
  game_flash(120);
  game_shake(2400);
  return 1;
}

/* The pressure climbs, from every seam comes steam, rivets fly off; then it is quiet for a
 * moment; then the boiler goes. */
static void train_bursts(struct Beast* b){
  int t = b->timer;
  int off = ((hall_left + WRECK_AT) << 8) - b->x;
  int far = num_abs(off);
  int step = off < 0 ? -1 : 1;
  int lives = t < BURST_LONG - BURST_STILL;
  if (t >= BURST_ARRIVES && far > 600) b->timer--;
  train.v = num_toward(train.v, num_clamp(far / 18, 40, 960), 40);
  step *= num_min(train.v, far);
  b->x += step;
  train.rolled += step * b->facing;
  wreck.show = SHOW_AFTER;
  /* Its wagons shall be seen, too. */
  wreck.look_x = num_clamp((b->x >> 8) - b->facing * 44, hall_left + 160, hall_right - 160);
  wreck.look_y = (b->y >> 8) - 84;
  if (lives){
    int jets = num_min(1 + t / 20, SEAMS);
    for (int i = 0; i < jets; i++){
      signed char* s = seam + i * 4;
      if ((t + i * 3) % 7 == 0) spark_cloud(b->x + b->facing * s[0] * 256, b->y - s[1] * 256, b->facing * s[2] * 90, -s[3] * 90, 1500 + t * 9, 26, SKIN_STEAM);
    }
    if (t % num_max(24 - t / 9, 3) == 0){
      spark_fire(SPARK_SPARK, b->x + num_spread(12000), b->y - 6000 - num_random(9000), 4, 1500, 0, -500, HUE_SODIUM);
    }
    if (t == BURST_HEARD) sound_play(SFX_BOILER, 256, 256);
    sound_loop(LOOP_HISS, num_min(60 + t / 2, 150));
    sound_loop(LOOP_ENGINE, num_max(140 - t, 0));
    if (t % 3 == 0) game_shake(200 + t * 7);
  }
  if (t < BURST_LONG) return;
  train.over = 1;
  beast_harm(b, b->life + 100, HUES, b->x, b->y, 0, 0);
}

/* It flies off, a little differently each time. */
static void scrap_throw(struct Scrap* s, signed char* from){
  int f = wreck.facing;
  s->part = torn_part[from[0]];
  s->long_ = from[6];
  s->x = wreck.x + f * from[1] * 256;
  s->y = wreck.y - from[2] * 256;
  s->vx = f * from[3] * 16 + num_spread(180);
  s->vy = -from[4] * 16 - num_random(200);
  s->angle = 0;
  s->spin = (s->vx > 0 ? 1 : -1) * (1500 + num_random(4500));
  s->half = from[5];
  s->wheel = from[0] == TORN_WHEEL || from[0] == TORN_BOGIE;
  s->lies = 0;
}

#define SCRAP_WEIGHT 46
#define SCRAP_RESTS 330              /* it does not bounce any more when it comes down more slowly */

/* How far it reaches down from its joint as it is turned now, 1/256 cells. */
static int scrap_reach(struct Scrap* s){ return (s->half << 8) + (s->long_ * num_abs(num_sin(s->angle >> 8)) >> 4); }

/* One tick of its way. It bounces off what is firm, a wheel rolls on, and what is flat ends
 * up on one of its sides. */
static void scrap_flies(struct Scrap* s, int heard){
  int down = scrap_reach(s);
  if (s->lies){
    s->lies++;
    if (s->lies > 60 && s->part >= 0) return;
    if (!s->wheel) s->angle += num_turn(s->angle >> 8, (s->angle >> 8) + TURN / 4 & TURN / 2) << 5;
    down = scrap_reach(s);
    for (int k = 0; k < 4 && !grip_firm(s->x, s->y + down + 256); k++) s->y += 256;
    return;
  }
  s->vy = num_min(s->vy + SCRAP_WEIGHT, 2300);
  int x = s->x + s->vx;
  int y = s->y + s->vy;
  if (grip_firm(x + (s->vx > 0 ? s->half << 8 : -(s->half << 8)), s->y - 512)){
    s->vx = -s->vx / 2;
    s->spin = -s->spin / 2;
    x = s->x;
  }
  if (s->vy < 0 && grip_firm(x, y - (s->half << 8))){
    s->vy = -s->vy / 3;
    y = s->y;
  }
  if (s->vy > 0 && grip_firm(x, y + down)){
    int hard = s->vy;
    for (int k = 0; k < 14 && grip_firm(x, y + down); k++) y -= 256;
    s->vy = hard > SCRAP_RESTS ? -hard * 3 / 8 : 0;
    if (hard > SCRAP_RESTS){
      s->vx = s->vx * 3 / 4;
      s->spin = s->spin * 5 / 8;
      if (heard){
        sound_play(SFX_CLANG, num_clamp(hard / 7, 40, 220), 120 + (18 - s->half) * 16 + num_random(40));
        spark_burst(SPARK_DUST, x, y + down, 5, 320, 0, -160, 34, skin_mix(130, 116, 104, 0), 1);
      }
    } else if (s->wheel){
      s->vx -= s->vx / 90 + (s->vx > 0 ? 1 : -1);
      /* As far as it goes it turns: once around in 25/4 of its half height. */
      s->spin = s->vx * 164 / s->half;
      if (num_abs(s->vx) < 24) s->lies = 1;
    } else s->lies = 1;
  }
  s->angle += s->spin;
  s->x = x;
  s->y = y;
}

/* The pieces of the posts lie about for a while, and then there is only rubble. */
static void tend_pieces(void){
  for (int i = 0; i < PIECES; i++){
    struct Scrap* s = &piece[i];
    if (!piece_on[i]) continue;
    scrap_flies(s, 1);
    if (s->lies < PIECE_LASTS) continue;
    piece_on[i] = 0;
    for (int dx = -s->long_; dx <= s->long_; dx += 9) scene_edit(EDIT_POUR, (s->x >> 8) + dx, s->y >> 8, s->half, RUBBLE, 150);
    spark_burst(SPARK_DUST, s->x, s->y, 8, 300, 0, -120, 40, skin_mix(130, 116, 104, 0), 2);
  }
}

/* The boiler bursts. What is left of it, and what flies about, stays in the hall. */
static void train_dies(struct Beast* b){
  int x = b->x;
  int y = b->y - (30 << 8);
  for (int i = 0; i < 6; i++) spit_blast(x + (i * 2 - 5) * 3000, y + num_spread(3000), 14 + i, 90, HUE_CARBON, 0);
  spark_blast(x, y - 5000, 40, HUE_CARBON);
  spit_ring(x, y, 120, HUE_CARBON, 0);
  for (int k = 0; k < 110; k++) spark_carry(x + num_spread(14000), y - num_random(7000), num_spread(1500), -num_random(1800), CELL(k & 1 ? CINDER : COALDUST, k & 1 ? FLAME_COL(HUE_CARBON, 7) : COL_COALDUST));
  mote_embers(x, y, 160);
  mote_add(MOTE_FLAME, x, y, 14);
  wreck.on = 1;
  wreck.x = x;
  wreck.y = b->y;
  wreck.facing = b->facing;
  wreck.age = 0;
  for (int i = 0; i < WAGONS; i++) wreck.wagon[i] = train.wagon[i];
  for (int i = 0; i < SCRAPS; i++) scrap_throw(&wreck.scrap[i], torn + i * TORN);
  if (!deep_boss) saved.spare[1] = train.posts | (b->facing < 0 ? KEPT_LEFT : 0);
}

/* The hall lies there as in the story: where it begins, and where its rails are. Returns 0
 * if there is none. */
static int find_hall(int* foot){
  int y;
  hall_foot = 0;
  if (thing_find("arena", -1, &hall_left, &y) < 0) return 0;
  hall_foot = land_floor(hall_left + WRECK_AT, y + 100);
  *foot = hall_foot;
  return 1;
}

/* Has it been beaten where that counts, so that its wreck lies here? */
static int is_beaten(void){ return !deep_boss && saved.lamps[play.stratum] & LIT_BOSS; }

void s1_train_rest(void){
  int foot;
  for (int i = 0; i < ROCKS; i++) rock[i].time = 0;
  for (int i = 0; i < PIECES; i++) piece_on[i] = 0;
  if (is_beaten() || !find_hall(&foot)) return;
  for (int i = 0; i < POSTS; i++){
    int x = hall_left + post_at[i];
    int top = foot - post_high[i];
    if (CELL_MAT(world_at(x, foot - POST_GAP - 8)) == METAL && CELL_MAT(world_at(x + bridge_half[i] - 8, top + 2)) == METAL) continue;
    scene_edit(EDIT_BUILD, x - bridge_half[i], top, bridge_half[i] * 2, BRIDGE_THICK, METAL);
    scene_edit(EDIT_BUILD, x - TILE / 2, top, TILE, post_high[i] - POST_GAP, METAL);
  }
}

void s1_train_enter(void){
  int foot;
  unsigned seed = num_seed;
  wreck.on = 0;
  wreck.show = 0;
  train.bars = 0;
  if (!find_hall(&foot) || !is_beaten()) return;
  wreck.on = 1;
  wreck.x = (hall_left + WRECK_AT) << 8;
  wreck.y = foot << 8;
  wreck.facing = saved.spare[1] & KEPT_LEFT ? -1 : 1;
  wreck.age = WRECK_LONG_AGO;
  for (int i = 0; i < WAGONS; i++) wreck.wagon[i] = WAGON_GONE;
  /* The parts lie where they would have come down; that is the same each time. */
  num_seed = 77;
  for (int i = 0; i < SCRAPS; i++){
    struct Scrap* s = &wreck.scrap[i];
    scrap_throw(s, torn + i * TORN);
    for (int t = 0; t < 900 && s->lies < 40; t++) scrap_flies(s, 0);
  }
  num_seed = seed;
}

/* Posts that do not stand there any more, a bit for each. */
static void clear_posts(int gone){
  for (int i = 0; i < POSTS; i++){
    int x = hall_left + post_at[i];
    int top = hall_foot - post_high[i];
    if (!(gone >> i & 1)) continue;
    scene_edit(EDIT_BOX, x - bridge_half[i], top, bridge_half[i] * 2, BRIDGE_THICK, 0);
    scene_edit(EDIT_BOX, x - TILE / 2, top, TILE, post_high[i] - POST_GAP, 0);
  }
}

/* The world has just been built from the map. What the train has taken along is not there again; and down the shaft the
 * hall is not always the same. */
static void dress_hall(void){
  if (wreck.on) clear_posts(saved.spare[1]);
  if (!deep_boss) return;
  int which = descent.here.halls % HUNG;
  if (which) clear_posts((1 << POSTS) - 1);
  hang(which);
  if (which) s1_train_rest();
}

/* The picture stays with the wreck for a while, and then goes back to Wick. */
static void tick_show(void){
  if (!wreck.show) return;
  wreck.show--;
  play.held = wreck.show > 0;
  play.safe = num_max(play.safe, 60);
  play.look[0] = wreck.show > SHOW_BACK ? wreck.look_x : 0;
  play.look[1] = wreck.look_y;
  if (wreck.show < SHOW_BACK - 10 && game_near(wick.x, wick.y, -80)) wreck.show = num_min(wreck.show, 1);
}

void s1_train_tick(void){
  rocks_fall();
  tend_pieces();
  tick_show();
  if (play.time == 2 && hall_foot) dress_hall();
  if (!wreck.on) return;
  wreck.age++;
  if (wreck.age == WRECK_HEARD) sound_play(SFX_WRECK, 256, 256);
  if (wreck.age < WRECK_LONG_AGO) train.bars = num_toward(train.bars, 0, 3);
  for (int i = 0; i < WAGONS; i++){
    if (wreck.wagon[i] == WAGON_GONE || wreck.age < 34 + i * 20) continue;
    wreck.wagon[i] = WAGON_GONE;
    wagon_goes(wagon_x(wreck.x, wreck.facing, i), wreck.y, i);
  }
  for (int i = 0; i < SCRAPS; i++) scrap_flies(&wreck.scrap[i], wreck.age > WRECK_RINGS);
  if (!game_near(wreck.x, wreck.y, 80)) return;
  if (wreck.age % (wreck.age < 900 ? 9 : 24) == 0) spark_cloud(wreck.x + num_spread(4000), wreck.y - 8000, 0, -260, 2700, 120, SKIN_SMOKE);
  if (wreck.age % 23 == 0) spark_fire(SPARK_EMBER, wreck.x + num_spread(4000), wreck.y - 7000, 1, 200, 0, -120, HUE_CARBON);
}

/* ---- What can be hit ---- */

/* Which part a circle touches: 1 the engine's front, 2 its body, 3.. wagons. */
static int train_touches(struct Beast* b, int x, int y, int r){
  if (y < b->y - (ENGINE_TALL << 8) - r || y > b->y + r) return 0;
  int dx = (x - b->x) * b->facing;
  if (dx > -(ENGINE_HALF << 8) - r && dx < ((ENGINE_HALF + 8) << 8) + r) return dx > 34 << 8 ? 1 : 2;
  for (int i = 0; i < WAGONS; i++)
    if (train.wagon[i] != WAGON_GONE && num_abs(x - wagon_x(b->x, b->facing, i)) < (29 << 8) + r && y > b->y - (WAGON_TALL << 8) - r) return 3 + i;
  return 0;
}

/* Does its fire box hang open, so that all of it can be hurt? */
static int is_open(struct Beast* b){
  return b->state == TRAIN_STUNNED || (b->state == TRAIN_STANDS && b->timer > SPENT && b->timer < HISSES);
}

/* Fire on a wagon lights its fuse; on its face it hurts, most of all while the door of the
 * fire box hangs open, and then all over. Else its boiler takes little of a blast, and next
 * to nothing of a spit, which is to be heard and seen: no flash, and iron sparks. */
#define CLANGS 7                     /* ticks from one clang to the next at least */
static int train_struck(struct Beast* b, int points, int hue, int x, int y){
  static int bits;                   /* harm for which no bit of its fire has flown out yet */
  static int clang;                  /* when one was last heard */
  if (train.over || train.own) return points;
  if (b->state == TRAIN_BURSTS) return 0;
  int part = train_touches(b, x, y, 900);
  int open = is_open(b);
  if (part >= 3){
    if (hue != HUE_CRYOLITE) wagon_lights(part - 3);
    return 0;
  }
  if (open || part == 1){
    if (open && part == 1) points += points / 2;
    bits += points;
    if (bits >= BIT_COSTS){
      bits = 0;
      mote_add(MOTE_FLAME, x, y, 1);
    }
    return points;
  }
  spark_burst(SPARK_SPARK, x, y, 4, 900, 0, -200, 14, skin_mix(150, 150, 160, 0), 1);
  if (play.time - clang >= CLANGS || play.time < clang){
    clang = play.time;
    sound_play(SFX_CLANG, 130, 340 + num_random(80));
  }
  if (++train.glanced == GLANCES) game_teach("Iron: what you spit glances off its sides. Its face is not as hard.");
  /* A third, also of what is only one point. */
  points = (points + num_random(3)) / 3;
  return points > 6 ? points : num_min(points, 2);
}

/* ---- What it looks like ---- */

/* Where the engine is whose parts are being drawn, and which way it faces. */
static int spot_x;
static int spot_y;
static int spot_facing;

/* The next parts belong to an engine or a wagon there. */
static void draw_at(int x, int y, int facing){
  spot_x = x;
  spot_y = y;
  spot_facing = facing;
}

/* A part of the train `dx` cells before that place and `dy` above the rail, as it is when
 * it goes to the right. */
static void fit(int part, int dx, int dy, int angle, int size){
  skin_part(part, spot_x + spot_facing * dx * 256, spot_y - dy * 256, spot_facing * angle, spot_facing < 0, size, size);
}

/* One wagon with its red lantern and its wheels; a fuse that burns makes it flash. */
static void draw_wagon(int x, int y, int facing, int i, int turn, int flash, int lit){
  if (!game_near(x, y, 40)) return;
  fire_lamp(x, y - 30 * 256, 20, HUE_STRONTIUM, 420);
  draw_at(x, y, facing);
  skin_open();
  fit(i == OIL_WAGON ? part_oil : part_powder, 0, 0, 0, 256);
  fit(torn_part[TORN_BOGIE], -18, 10, turn, 256);
  fit(torn_part[TORN_BOGIE], 17, 10, turn, 256);
  if (lit) skin_tint = TONE(10, 4, 0) << 3;
  skin_close(flash);
}

/* What keeps Wick out of a tunnel; x is its mouth, and they are down by so many cells.
 * Where the train has run into them they are bent. */
static void draw_bars(int x, int rail, int down, int bent){
  int foot = rail - ((BARS_TALL - down) << 8);
  int top = rail - (BARS_TALL << 8);
  int belly = rail - (BARS_TALL << 7);
  if (down == 0 || !game_near(x, rail, 40)) return;
  skin_open();
  for (int i = -1; i <= 1; i++){
    int at = x + i * 1100;
    if (bent){
      skin_limb(at, top, 230, at + bent, belly, 200, SKIN_IRON);
      skin_limb(at + bent, belly, 200, at, foot - 200, 150, SKIN_IRON);
    } else skin_limb(at, top, 230, at, foot - 200, 150, SKIN_IRON);
  }
  for (int y = foot - 1200; y > top; y -= 3000){
    int at = x + bent - bent * (num_abs(y - belly) >> 8) / (BARS_TALL / 2);
    skin_limb(at - 1500, y, 200, at + 1500, y, 200, SKIN_STONE);
  }
  skin_close(0);
}

/* The fire behind its jaw while that hangs open, which is never still, and the mark on it. */
#define MAW_X 51                     /* cells before its middle, */
#define MAW_Y 28                     /* above the rails, */
#define MAW 2100                     /* and the radius of the hole it burns in, 1/256 cells */
static void draw_maw(int x, int y){
  int t = play.time;
  int beat = num_sin(t * 34) >> 4;
  skin_open();
  skin_ball(x, y, MAW + 300, SKIN_GLOOM);
  skin_layer = 2;
  skin_ball(x, y, MAW - 100 + beat, SKIN_HEARTH);
  for (int i = 0; i < 3; i++){
    /* Three flames that go round in each other. */
    int a = t * (17 + i * 5) + i * TURN / 3;
    skin_layer = 3;
    skin_ball(x + (num_cos(a) >> 3), y + (num_sin(a) >> 3), MAW / 2 + beat, SKIN_HEARTH + 1);
    skin_layer = 4;
    skin_ball(x + (num_cos(a) >> 4), y + (num_sin(a) >> 4), MAW / 3 + beat, SKIN_HEARTH + 2);
  }
  skin_close(0);
  thing_mark(x, y, MAW + 1100 >> 8);
}

/* Its lamp is seen long before it comes: at the mouth of the tunnel first. */
static void draw_headlight(struct Beast* b){
  int f = b->facing;
  int x = b->x + f * 58 * 256;
  int y = b->y - 43 * 256;
  /* Where it is just passing in front of a post, the light is before that. */
  if (IS_FIRM(CELL_MAT(world_at(x >> 8, y >> 8)))) x += f * 15 * 256;
  if (b->state == TRAIN_AWAY && b->timer > 0) x = (b->x < (hall_left + hall_right) << 7 ? hall_left + 4 : hall_right - 4) << 8;
  /* While its fire box hangs open that shines, and its lamp has nothing to burn. */
  if (is_open(b)) fire_lamp(x, y, 14, HUE_SODIUM, 380);
  else fire_lamp(x, y, b->state == TRAIN_AWAY ? num_clamp(b->timer / 2, 0, 40) : 46, HUE_SODIUM, 1300);
}

/* Bars, wagons, engine, rods and wheels, the lamp in front and the steam. */
static void train_draw(struct Beast* b){
  int f = b->facing;
  int x = b->x;
  int y = b->y;
  int turn = train.rolled / 25 & 1023;                     /* its wheels go round once in 100 cells */
  int hot = is_open(b) || b->state == TRAIN_BURSTS;
  int spins = spinning(b);
  int jolt = b->state == TRAIN_RUNS || spins > 0 ? num_sin(b->age * 90) > 2048 : 0;
  int nod = train.nod >> 8;
  int size = 256;
  int glow = b->state == TRAIN_BURSTS ? num_min(b->timer, BURST_LONG) : 0;
  draw_bars((hall_left + 1) << 8, y, train.shut < 0 ? BARS_TALL : train.bars, train.shut < 0 ? -train.bent : 0);
  draw_bars((hall_right - 1) << 8, y, train.shut > 0 ? BARS_TALL : train.bars, train.shut > 0 ? train.bent : 0);
  for (int i = 0; i < WAGONS; i++)
    if (train.wagon[i] != WAGON_GONE) draw_wagon(wagon_x(x, f, i), y, f, i, train.rolled >> 4 & 1023, b->flash / 2, train.wagon[i] == WAGON_FUSED && train.fuse[i] & 4);
  draw_headlight(b);
  if (spins > 0) fire_lamp(chimney_x(b), chimney_y(b) - 4000, 18, HUE_CARBON, 500 + spins * 10);      /* the puffs over it */
  if (hot) fire_lamp(x + f * 58 * 256, y - 30 * 256, 40, HUE_CARBON, 1700 + (num_sin(b->age * 30) >> 4) + num_random(200));
  if (game_near(x, y, 60)) fire_lamp(x - f * 36 * 256, y - 50 * 256, 26, HUE_CARBON, 760 + num_random(90));      /* the fire in the cab */
  if (glow) fire_lamp(x, y - 40 * 256, 14 + glow / 6, glow > 150 ? HUE_SODIUM : HUE_CARBON, 300 + glow * 7 + num_random(200));
  if (!game_near(x, y, 90)) return;
  /* Its jaw drops when the fire box opens, and chatters while it runs. */
  int jaw = hot ? 30 + (num_sin(b->age * 60) >> 8) : num_sin(b->age * 110) >> 8;
  int swell = hot ? 280 + (num_sin(b->age * 40) >> 7) : 256;
  int rx = num_cos(turn) * 8 / 4096;
  int ry = num_sin(turn) * 8 / 4096;
  if (glow && glow < BURST_LONG - BURST_STILL){
    x += num_spread(glow * 3);
    y -= num_random(glow * 2 + 1);
    size += glow / 14 + (num_sin(b->age * (20 + glow / 6)) >> 9);
  } else if (glow) size += 24;
  draw_at(x, y, f);
  skin_open();
  if (glow) skin_tint = TONE(glow, glow / 2, glow > 170 ? (glow - 170) * 3 : 0);
  fit(part_body, 0, jolt, nod, size);
  fit(torn_part[TORN_BOGIE], 42, 10, turn * 8 / 5, 256);
  fit(torn_part[TORN_WHEEL], -37, 16, turn, 256);
  fit(torn_part[TORN_WHEEL], 7, 16, turn, 256);
  fit(torn_part[TORN_ROD], -37 + rx, 16 - ry, 0, 256);
  /* What sits on its front goes along with that. */
  fit(torn_part[TORN_JAW], 42, 23 + jolt - 42 * nod / 163, jaw - 30 + nod, 256);
  fit(torn_part[TORN_LAMP], 54, 43 + jolt - 54 * nod / 163, 0, swell);
  skin_close(b->flash);
  if (is_open(b)) draw_maw(x + f * (MAW_X << 8), y - (MAW_Y << 8));
}

/* What has been torn off. The lamp still flickers for a while, and is dark after that. The rest is dull as soon as it has
 * cooled: a red wheel that shines on the ground looks like something to take. */
#define SCRAP_COOLS 160              /* ticks until it begins to, */
#define SCRAP_DULL 52                /* and how little light falls on it in the end: see skin_most */
static void draw_scraps(void){
  for (int i = 0; i < SCRAPS; i++){
    struct Scrap* s = &wreck.scrap[i];
    int left = s->part == torn_part[TORN_LAMP] ? num_max(LAMP_LASTS - wreck.age, 0) : -1;
    if (!game_near(s->x, s->y, 40)) continue;
    skin_open();
    skin_most = num_clamp(120 - (wreck.age - SCRAP_COOLS) / 4, SCRAP_DULL, 120);
    skin_part(s->part, s->x, s->y, s->angle >> 8, wreck.facing < 0, 256, 256);
    if (left > 0 && num_random(LAMP_LASTS) < left + 200) fire_lamp(s->x, s->y, 12 + left * 30 / LAMP_LASTS, HUE_SODIUM, 300 + left * 2);
    else if (left >= 0){
      skin_layer = 1;
      skin_ball(s->x, s->y, 1500, SKIN_COAL);
    }
    skin_close(0);
  }
}

/* The bridges hang from the roof, each on two chains, until the train takes one along. */
#define LINK 9                       /* cells from one ring to the next */
static void draw_chains(void){
  int gone = is_beaten() ? saved.spare[1] : train.posts;
  int top = (hall_foot - HALL_TALL) << 8;
  for (int i = 0; i < POSTS; i++){
    int foot = (hall_foot - post_high[i]) << 8;
    if (gone >> i & 1 || !game_near((hall_left + post_at[i]) << 8, foot, bridge_half[i] + 50)) continue;
    skin_open();
    for (int side = -1; side <= 1; side += 2){
      int x = (hall_left + post_at[i] + side * (bridge_half[i] - 8)) << 8;
      skin_limb(x, top, 150, x, foot, 150, SKIN_COAL);
      skin_ball(x, foot, 480, SKIN_IRON);
      for (int y = top + (LINK << 7); y < foot; y += LINK << 8) skin_ball(x, y, 330, SKIN_IRON);
    }
    skin_close(0);
  }
}

void s1_train_draw(void){
  if (hall_foot) draw_chains();
  for (int i = 0; i < ROCKS; i++){
    if (rock[i].time >= 0 || !game_near(rock[i].x, rock[i].y, 20)) continue;
    skin_open();
    skin_part(part_stone, rock[i].x, rock[i].y, rock[i].angle >> 8, i & 1, 230 + i * 9, 230 + i * 9);
    skin_close(0);
  }
  for (int i = 0; i < PIECES; i++){
    struct Scrap* s = &piece[i];
    int dx = s->long_ * num_cos(s->angle >> 8) >> 4;
    int dy = s->long_ * num_sin(s->angle >> 8) >> 4;
    if (!piece_on[i] || !game_near(s->x, s->y, 50)) continue;
    skin_open();
    skin_most = 58;
    skin_limb(s->x - dx, s->y - dy, s->half << 8, s->x + dx, s->y + dy, s->half << 8, SKIN_COAL);
    /* Rings around it, so that one can see it turn. */
    skin_layer = 1;
    for (int k = -1; k <= 1; k++) skin_ball(s->x + dx * k, s->y + dy * k, (s->half << 8) + 260, SKIN_IRON);
    skin_close(0);
  }
  if (!wreck.on) return;
  if (train.bars){
    draw_bars((hall_left + 1) << 8, wreck.y, train.bars, 0);
    draw_bars((hall_right - 1) << 8, wreck.y, train.bars, 0);
  }
  for (int i = 0; i < WAGONS; i++) if (wreck.wagon[i] != WAGON_GONE) draw_wagon(wagon_x(wreck.x, wreck.facing, i), wreck.y, wreck.facing, i, 0, 0, wreck.age & 4);
  if (game_near(wreck.x, wreck.y, 90)){
    int heat = num_max(900 - wreck.age, 0);
    fire_lamp(wreck.x + wreck.facing * 6 * 256, wreck.y - 26 * 256, 20 + heat / 40, HUE_CARBON, 480 + heat + num_random(90));
    draw_at(wreck.x, wreck.y, wreck.facing);
    skin_open();
    /* Its front wheels are gone: it lies on its nose. */
    fit(part_wreck, 0, -6, 20, 256);
    fit(torn_part[TORN_WHEEL], -37, 16, 90, 256);
    skin_close(0);
  }
  draw_scraps();
}

/* ---- */

void s1_train_dress(void){
  hang(0);                           /* as the map has them, which is about to be built */
  part_body = skin_figure("train-body");
  part_wreck = skin_figure("train-wreck");
  part_powder = skin_figure("train-powder");
  part_oil = skin_figure("train-oil");
  part_stone = skin_figure("train-stone");
  torn_part[TORN_FUNNEL] = skin_figure("train-funnel");
  torn_part[TORN_DOME] = skin_figure("train-dome");
  torn_part[TORN_ROOF] = skin_figure("train-roof");
  torn_part[TORN_PLATE] = skin_figure("train-plate");
  torn_part[TORN_LAMP] = skin_figure("train-lamp");
  torn_part[TORN_WHEEL] = skin_figure("train-wheel");
  torn_part[TORN_BOGIE] = skin_figure("train-bogie");
  torn_part[TORN_ROD] = skin_figure("train-rod");
  torn_part[TORN_JAW] = skin_figure("train-jaw");
}

int s1_train_plan(void){ return train.plan; }

/* One tick of all that. */
static void train_think(struct Beast* b){
  b->shown = b->state != TRAIN_AWAY || b->timer >= WHISTLES;
  tend_bars(b);
  posts_tremble(b);
  if (b->state == TRAIN_AWAY){
    train_waits(b);
    return;
  }
  if (b->state == TRAIN_RUNS) train_runs(b);
  else if (b->state == TRAIN_BRAKES) train_brakes(b);
  else if (b->state == TRAIN_STANDS) train_stands(b);
  else if (b->state == TRAIN_STUNNED) train_rests(b);
  else train_bursts(b);
  if (!b->kind) return;
  train_nods(b);
  rocks_hit(b);
  if (b->state == TRAIN_RUNS || b->state == TRAIN_BRAKES) train_runs_over(b);
  if (b->state != TRAIN_STUNNED && b->state != TRAIN_BURSTS) train_drips(b);
  tend_wagons(b);
  if (b->kind) lanterns_hit(b);
  if (b->kind && b->state != TRAIN_BURSTS) rails_bite(b);
}

void s1_train_init(void){
  struct Kind* k = beast_kind("hundredweight", 1080, 4000, 0, train_think, train_draw);
  k->flags = KIND_BOSS | KIND_HIDDEN;
  k->begin = train_begin;
  k->touches = train_touches;
  k->struck = train_struck;
  k->ends = train_ends;
  k->dies = train_dies;
}
