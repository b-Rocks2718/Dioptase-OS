/* The long walk behind the gate. Every night it was Marl's round: the watch lights
 * still burn there, until he has gone by. Below it live the little ones, who have
 * never been warm, and beside it stands the table of those who have gone. See
 * stratum7.h. Main process.
 *
 * Things of the map that this file knows:
 *
 *   beads x y id              a row of glass beads, one for every light of the round (the watch lights with
 *                             the word "round"): a bead glows while its light burns. Signal id is on, for
 *                             good, once all of them do at the same time
 *   huddle x y n id           a bowl on an island in the gloom. When there is fire in it, n little ones come
 *                             out and sit around it. The last of them does not dare: signal id is on, for
 *                             good, once it sits there too
 *   shy x y                   where that one is
 *   won x y id                signal id is on once the brawl in whose room this place lies is won
 *   sink x y id               the pool of gloom around this place falls dry once signal id is on
 *   plug x y w id word        masonry, w characters wide and two high, that falls out once signal id is on.
 *                             If the word is "sings", every now and then a spark of another colour rises
 *                             through the hole, and a note comes with it
 *   table x y w               hats at a table on the floor below, w characters long
 *   bay x y w                 a pointed opening in a wall of masonry, w characters wide, from the floor below
 *                             (x, y) up; one looks out of it into the distance
 */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "words.h"
#include "stratum7.h"
#include "stratum7_last.h"

/* ---- What comes for the lights ----
 *
 * An arm grows out of the ceiling above a light as soon as he is far enough away,
 * closes its fingers around the glass, and takes the flame up with it. Its place
 * is the hand; home is where it comes out. a: the light, b: how much of it has gone
 * over into the arm, c: in which hue */

#define SNATCH_COMES 0
#define SNATCH_HOLDS 1
#define SNATCH_LIFTS 2
#define SNATCH_FLEES 3
#define SNATCH_DOWN 70               /* ticks */
#define SNATCH_UP 74
#define SNATCH_LIFE 60
#define SNATCH_DRINKS 4              /* ticks' worth in a tick: it is stronger than a gloomling */

static void light_is_safe(int light);

/* Down to the light, there until it is empty, and up again with the flame, where it is gone. */
static void snatcher_think(struct Beast* b){
  int x;
  int y;
  int hue;
  int left = light_where(b->a, &x, &y, &hue);
  int sway = num_sin(b->age * 7) << 1;
  b->shown = 1;
  if (b->state == SNATCH_COMES){
    int k = num_min(b->timer * 256 / SNATCH_DOWN, 256);
    int e = k * k * (768 - 2 * k) >> 16;
    b->x = b->home_x + (x - b->home_x) / 256 * e + sway / 256 * (256 - e);
    b->y = b->home_y + (y - 1300 - b->home_y) / 256 * e;
    if (b->timer == 20) sound_play(SFX_SLURP, num_max(170 - b->far / 2, 40), 120);
    if (!left) beast_go(b, SNATCH_FLEES);
    else if (k == 256) beast_go(b, SNATCH_HOLDS);
  } else if (b->state == SNATCH_HOLDS){
    b->x = x;
    b->y = y - 1300;
    b->c = hue;
    b->b = num_min(b->b + SNATCH_DRINKS, WATCH_FULL);
    light_drink(b->a, SNATCH_DRINKS);
    if (light_where(b->a, &x, &y, &hue)) return;
    sound_play(SFX_CHOIR, num_max(150 - b->far / 3, 30), 128);
    beast_go(b, SNATCH_LIFTS);
  } else {
    int all = b->state == SNATCH_LIFTS ? SNATCH_UP : SNATCH_UP / 2;
    b->x += (b->home_x + sway / 3 - b->x) / 16;
    b->y += (b->home_y - 2000 - b->y) / num_max((all - b->timer) / 3, 2);
    if (b->timer >= all) b->kind = NULL;
  }
}

/* Everything that hits it helps, and white fire is the end of it. */
static int snatcher_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points < 1) return points;
  spark_burst(SPARK_DUST, x, y, 4, 500, 0, 60, 30, skin_mix(20, 34, 48, 0), 2);
  return hue == HUE_MAGNESIUM ? 99 : points;
}

/* What it has taken falls back into the glass. */
static void snatcher_dies(struct Beast* b){
  int x;
  int y;
  int hue;
  for (int i = 0; i < 9; i++){
    int px = b->home_x + (b->x - b->home_x) * i / 8;
    int py = b->home_y + (b->y - b->home_y) * i / 8;
    spark_burst(SPARK_DUST, px, py, 5, 500, 0, 120, 40, skin_mix(20, 34, 48, 0), 2);
    if (i & 1) scene_edit(EDIT_POUR, px >> 8, py >> 8, 1, GLOOM, 90);
  }
  sound_play(SFX_SQUISH, 200, 240);
  sound_play(SFX_BEAST_DIES, 150, 200);
  light_is_safe(b->a);
  light_where(b->a, &x, &y, &hue);
  if (b->b < 8) return;
  light_feed(b->a, b->c);
  spark_fire(SPARK_EMBER, x, y - 1500, 20, 500, 0, 100, b->c);
}

/* A place on the arm: 0 at the ceiling .. 16 at the hand. It hangs like something
 * wet, and bends more the longer it is. */
static int arm_x(struct Beast* b, int k){
  int bend = num_sin(b->age * 6 + k * 40) * k * (16 - k) >> 7;
  return b->home_x + (b->x - b->home_x) * k / 16 + bend;
}

/* See arm_x. */
static int arm_y(struct Beast* b, int k){ return b->home_y + (b->y - b->home_y) * k / 16; }

/* Is a circle in its hand, or anywhere in the arm? */
static int snatcher_touches(struct Beast* b, int x, int y, int r){
  int hand = b->kind->radius + r;
  if (num_abs(x - b->x) < hand && num_abs(y - b->y) < hand) return 1;
  for (int k = 1; k < 16; k += 2) if (num_abs(x - arm_x(b, k)) < 900 + r && num_abs(y - arm_y(b, k)) < 1100 + r) return 2;
  return 0;
}

/* More makes it larger all around, for its cold edge. */
static void snatcher_shape(struct Beast* b, int more, int colour){
  int grip = b->state == SNATCH_COMES ? num_max(b->timer - SNATCH_DOWN + 24, 0) * 256 / 24 : 256;
  for (int k = 0; k < 16; k += 2) skin_limb(arm_x(b, k), arm_y(b, k), 900 - k * 30 + more, arm_x(b, k + 2), arm_y(b, k + 2), 840 - k * 30 + more, colour);
  skin_ball(b->x, b->y, 1150 + more, colour);
  /* Five fingers, spread at first, then around the glass. */
  for (int i = 0; i < 5; i++){
    int side = i * 2 - 4;
    int a = 256 - side * (70 - grip * 22 / 256);
    int kx = b->x + num_cos(a) / 2;
    int ky = b->y + num_sin(a) / 2;
    int c = a + side * grip * 60 / 256;
    skin_limb(b->x, b->y, 560 + more, kx, ky, 420 + more, colour);
    skin_limb(kx, ky, 420 + more, kx + num_cos(c) * 5 / 8, ky + num_sin(c) * 5 / 8, 200 + more, colour);
  }
}

/* The dark arm, and in it the flame on its way up into the ceiling. */
static void snatcher_draw(struct Beast* b){
  drops_open();
  snatcher_shape(b, 180, C_INK + 2);
  skin_layer = 2;
  snatcher_shape(b, 0, C_INK);
  if (b->b){
    /* The flame on its way up: a lump of light in the arm. */
    int k = b->state == SNATCH_HOLDS ? 16 : 16 - num_min(b->timer * 16 / (SNATCH_UP * 2 / 3), 16);
    int x = arm_x(b, k);
    int y = arm_y(b, k);
    int r = 300 + b->b * 4;
    skin_layer = 3;
    skin_ball(x, y, r, SKIN_FIRE(b->c, 3));
    skin_layer = 4;
    skin_ball(x, y + 60, r * 5 / 8, SKIN_FIRE(b->c, 5));
    fire_lamp(x, y, 14, b->c, 200 + b->b * 3);
  }
  skin_close(b->flash);
}

/* ---- The round ---- */

#define ROUNDS 8
#define MEETS 100                    /* cells: he has seen it, */
#define SAME_FLOOR 56                /* if he is no more than so many above or below it, and not in the garden over the gallery */
#define LEAVES 62                    /* cells: he has gone on */
#define FORGETS 430                  /* so far away nothing happens to it */
#define SNATCHERS 3                  /* at the same time */
#define SAFE 1500                    /* ticks for which nothing comes for a light that was defended */

/* One light of the round, and whether something will come for it. */
struct Round {
  int light;                         /* its number */
  int met;                           /* he has been beside it */
  int away;                          /* ticks he has been gone */
  int safe;
};
static struct Round rounds[ROUNDS];
static int round_count;
static int round_burns;              /* how many burn, of those he has met, */
static int round_out;                /* and how many are out */
#define HARD_WON 3
static int robbed;                   /* how many arms he has driven off, or HARD_WON once a light was lost: only then it means something that all of them burn */
static int kept;                     /* nothing comes for them any more */

/* The beads that tell how many burn. */
static int beads_x;                  /* 1/256 cells, 0 if there are none */
static int beads_y;
static int beads_id;
static int beads_thing;

/* What is to be heard here: the stratum's music goes with the first light, and
 * another one comes when all the little ones are warm. */
#define MOOD_USUAL 0
#define MOOD_SILENT 1
#define MOOD_WARM 2
static int mood;

/* He has driven off what came for this light, and has some peace there now. */
static void light_is_safe(int light){
  robbed++;
  for (int i = 0; i < round_count; i++) if (rounds[i].light == light) rounds[i].safe = SAFE;
}

/* How many are out for this light, or for any if it is 0. */
static int snatchers(int light){
  int n = 0;
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && thing_same(beasts[i].kind->name, "snatcher") && (!light || beasts[i].a == light)) n++;
  return n;
}

/* An arm begins in the ceiling above a light. */
static void send_snatcher(int light, int x, int y){
  int top = y >> 8;
  while (top > (y >> 8) - 120 && !IS_FIRM(CELL_MAT(world_at(x >> 8, top)))) top--;
  struct Beast* b = beast_spawn("snatcher", x, top << 8);
  if (!b) return;
  b->home_x = x;
  b->home_y = top << 8;
  b->a = light;
}

char* walk_door_wants(void){
  if (round_burns == round_count) return "All seven of its beads are bright. It does not trust them yet.";
  return word_with("Shut. Bright beads: # of seven.", round_burns);
}

/* Whoever walks on leaves the lights behind him to the dark. The door opens once all burn at the same time, and
 * only after one of them had gone out or three had been defended. */
static void tick_rounds(void){
  int beside = 0;
  round_burns = 0;
  round_out = 0;
  if (!round_count || last.stage >= LAST_DAWN) return;
  for (int i = 0; i < round_count; i++){
    struct Round* r = &rounds[i];
    int x;
    int y;
    int hue;
    int left = light_where(r->light, &x, &y, &hue);
    int dx = num_abs(wick.x - x) >> 8;
    int dy = num_abs(wick.y - y) >> 8;
    int far = dx + dy > 2000 ? 2000 : num_length(dx, dy);
    if (far < MEETS && dy < SAME_FLOOR) beside = r->met = 1;
    if (r->met && left) round_burns++;
    if (r->met && !left) round_out++;
    if (r->safe) r->safe--;
    if (kept || !left || !r->met || r->safe || play.died) continue;
    r->away = far > LEAVES && far < FORGETS ? r->away + 1 : num_max(r->away - 3, 0);
    if (r->away < 24 || snatchers(r->light) || snatchers(0) >= SNATCHERS) continue;
    r->away = 0;
    send_snatcher(r->light, x, y);
  }
  if (beside && beads_id && !kept) damp_stays("goal-12");
  if (round_out) robbed = HARD_WON;
  if (beads_id && round_burns == round_count && robbed >= HARD_WON && !kept){
    kept = 1;
    game_do(beads_thing);
    game_save();                                               /* no lamp is near, and nobody wants to keep it twice */
    sound_sting(STING_FOUND);
    for (int i = 0; i < round_count; i++) spark_fire(SPARK_SPARK, beads_x + num_spread(7000), beads_y, 6, 700, 0, -60, HUE_CARBON);
    thing_show(beads_x >> 8, (beads_y >> 8) + 24, 90);         /* and the door below them */
  }
  if (kept) thing_send(beads_id, 1);
  if (round_out && mood == MOOD_USUAL && !kept){
    mood = MOOD_SILENT;
    sound_music(MUSIC_NONE);
  }
  /* Where a light has gone, somebody looks out of the dark. */
  if (round_out && play.time % 22 == 0){
    struct Round* r = &rounds[num_random(round_count)];
    int x;
    int y;
    int hue;
    if (r->met && !light_where(r->light, &x, &y, &hue)) dark_stare(x + num_spread(56 << 8), y + num_spread(26 << 8));
  }
}

#define BEAD_STEP 9                  /* cells */

/* One for each light, in the same order, and it shines while that one burns. */
static void draw_beads(void){
  if (!beads_x || !game_near(beads_x, beads_y, 60)) return;
  skin_open();
  for (int i = 0; i < round_count; i++){
    int x;
    int y;
    int hue;
    int lit = light_where(rounds[i].light, &x, &y, &hue) && rounds[i].met;
    int bx = beads_x + ((2 * i - round_count + 1) * BEAD_STEP << 7);
    skin_layer = 1;
    skin_ball(bx, beads_y, 1050, SKIN_COAL);
    skin_layer = 2;
    skin_ball(bx, beads_y, 760, lit ? SKIN_FIRE(hue, 4) : C_PETAL + 1);
    skin_layer = 3;
    if (lit) skin_ball(bx - 100, beads_y - 140, 420, SKIN_FIRE(hue, 6));
    if (lit && i % 2 == 0) fire_lamp(bx, beads_y, 9, hue, 460);
  }
  skin_close(0);
}

/* ---- The little ones ---- */

/* They are drops of the dark like the gloomlings, but smaller and rounder, and all
 * they want is to sit by a fire. Nobody can hurt them: what flies past only sends
 * them back into the gloom for a while. */
#define LITTLES 9
#define LITTLE_AWAY 0                /* in the gloom */
#define LITTLE_LEAPS 1
#define LITTLE_SITS 2
#define LITTLE_DIVES 3
#define LITTLE_SHY 4                 /* the last one, at the edge of the light */
#define LITTLE_FOLLOWS 5             /* it goes where he goes */
#define LITTLE_FALLS 44              /* gravity, 1/256 cells a tick, for all that leap */
#define LITTLE_NEXT 40               /* ticks from one to the next */
#define TRUSTS 46                    /* ticks he has to stay beside the shy one */
#define BESIDE_IT 62                 /* cells, along and up together: this is beside it */
#define SHY_LEAPS 108                /* cells from the fire at which that one leaps to its place */
#define BOWL_NEAR 3000               /* 1/256 cells to each side: he touches the bowl, */
#define SHY_SEEN 140                 /* cells: from there on the shy one is afraid of him */

/* One of them: where it is, what it is up to, and how warm it has become. */
struct Little {
  int state;
  int timer;                         /* ticks in it */
  int x;                             /* 1/256 cells: the ground it stands on */
  int y;
  int vx;
  int vy;
  int land_x;                        /* a leap ends here */
  int land_y;
  int seat;                          /* cells: where it wants to sit */
  int size;                          /* 1/256 cells */
  int warm;                          /* 0 .. 256 */
  int look;                          /* -1 or 1 */
};
static struct Little littles[LITTLES];

/* The bowl they sit around, and how far things have come there. */
struct Huddle {
  int x;                             /* cells: the bowl, 0 if there is none */
  int y;
  int count;
  int id;
  int thing;
  int since;                         /* ticks since there is fire in it */
  int hue;
  int shy_x;                         /* 1/256 cells: where the last one is at home, on the ground */
  int shy_y;
  int shy_thing;
  int trust;                         /* ticks he has been beside it */
  int cold;                          /* ticks he has been here, and nothing burnt */
  int alone;                         /* ticks for which only that one has been missing */
  int full;                          /* they are all there; ticks since then */
};
static struct Huddle huddle;

/* Behind the door of the gallery is only the stokers' table, and there is a way on below it. Whoever has found that, and
 * come down to the level of the little ones, is not led back up to the door. */
#define ROOM_WIDE 300                /* cells to each side of the bowl: their room, and the foot of the shaft beside it, */
#define ROOM_HIGH 60                 /* and above and below it */
static int door_goal;                /* the draught's goal before the door, by its number on the map, or -1 */
static void pass_door(void){
  if (door_goal < 0 || !huddle.x || game_done(door_goal)) return;
  if (num_abs((wick.x >> 8) - huddle.x) < ROOM_WIDE && num_abs((wick.y >> 8) - huddle.y) < ROOM_HIGH) game_do(door_goal);
}

/* And its time begins again. */
static void little_go(struct Little* p, int state){
  p->state = state;
  p->timer = 0;
}

/* It leaps to a place (1/256 cells) and is there after so many ticks. */
static void little_leaps(struct Little* p, int x, int y, int ticks, int state){
  p->vx = (x - p->x) / ticks;
  p->vy = (y - p->y) / ticks - LITTLE_FALLS * ticks / 2;
  p->land_x = x;
  p->land_y = y;
  p->look = p->vx < 0 ? -1 : 1;
  little_go(p, state);
}

/* What it can stand on at x, from y - 60 cells downwards: ground, or gloom. */
static int little_ground(int x, int y){
  for (int i = 0; i < 170; i++){
    int mat = CELL_MAT(world_at(x, y - 60 + i));
    if (IS_FIRM(mat) || mat == GLOOM) return y - 60 + i;
  }
  return y;
}

/* Fire in the bowl, or nothing; and its colour. He need not spit into it: who touches it is fire himself. */
static int huddle_fire(void){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || !thing_same(b->kind->name, "bowl")) continue;
    if (num_abs((b->x >> 8) - huddle.x) > 24 || num_abs((b->y >> 8) - huddle.y) > 60) continue;
    if (!b->state && !play.died && num_abs(wick.x - b->x) < BOWL_NEAR && num_abs(wick.y - b->y) < BOWL_NEAR) b->kind->struck(b, 1, saved.hue, b->x, b->y);
    if (!b->state) continue;
    huddle.hue = b->a;
    return 1;
  }
  return 0;
}

/* Does something of his fly past close by? */
static int little_scared(struct Little* p){
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side && s->way != FLY_ORBIT && num_abs(s->x - p->x) < 24 << 8 && num_abs(s->y - p->y + 1500) < 22 << 8) return 1;
  }
  return 0;
}

/* Off its seat and into the gloom on its own side of the island. */
static void little_dives(struct Little* p){
  int side = p->x >> 8 < huddle.x ? -1 : 1;
  int x = huddle.x + side * (62 + num_random(40));
  sound_play(SFX_CHIRP, 110, 470 + num_random(40));
  little_leaps(p, x << 8, (huddle.y + 60) << 8, 34, LITTLE_DIVES);
}

/* One of those that come by themselves. */
static void little_comes(struct Little* p, int i){
  int side = p->seat < huddle.x ? -1 : 1;
  int x = huddle.x + side * (54 + num_random(46));
  int top = dark_surface(x, huddle.y - 20, 130);
  p->x = x << 8;
  p->y = (top < 0 ? huddle.y + 50 : top) << 8;
  little_leaps(p, p->seat << 8, land_floor(p->seat, huddle.y - 24) << 8, 46 + i % 3 * 3, LITTLE_LEAPS);
  sound_play(SFX_SPLASH, 60, 330);
  spark_burst(SPARK_DUST, p->x, p->y, 6, 500, 0, -160, 30, skin_mix(20, 34, 48, 0), 2);
}

/* The last one: he has to stay with it for a while, then it comes along behind
 * him, and when there is a fire in reach it takes the best place. It gets up and
 * begins to glow as long as he keeps still, and makes itself small again when he moves. */
static void shy_thinks(struct Little* p){
  struct Huddle* h = &huddle;
  int far = num_abs(wick.x - p->x) / 256 + num_abs(wick.y - p->y) / 256;
  p->look = wick.x < p->x ? -1 : 1;
  if (p->state == LITTLE_SHY){
    int still = num_abs(wick.vx) + num_abs(wick.vy) < 200 && num_abs(wick.run) < 200;
    if (far < BESIDE_IT && still && h->since) h->trust++;
    else if (h->trust) h->trust--;
    p->warm = h->trust * 2;
    if (h->trust == TRUSTS / 2) sound_play(SFX_CHIRP, 120, 440);
    if (h->trust < TRUSTS) return;
    sound_play(SFX_CHIRP, 160, 500);
    spark_fire(SPARK_EMBER, p->x, p->y - 2600, 6, 200, 0, -120, HUE_CARBON);
    little_go(p, LITTLE_FOLLOWS);
    return;
  }
  /* On the ground, between two hops. */
  int to_fire = num_abs((p->x >> 8) - h->x);
  if (to_fire < SHY_LEAPS && h->since){
    little_leaps(p, p->seat << 8, land_floor(p->seat, h->y - 24) << 8, 30 + to_fire / 5, LITTLE_LEAPS);
    sound_play(SFX_CHIRP, 170, 560);
    return;
  }
  if (far > 260){
    p->x = h->shy_x;
    p->y = h->shy_y;
    h->trust = 0;
    little_go(p, LITTLE_SHY);
    return;
  }
  int dx = (wick.x - p->x) / 256;
  if (p->timer < 12 || num_abs(dx) < 26) return;
  int hop = num_clamp(dx - (dx < 0 ? -18 : 18), -44, 44);
  int x = (p->x >> 8) + hop;
  int y = little_ground(x, p->y >> 8);
  little_leaps(p, x << 8, y << 8, 22, LITTLE_FOLLOWS);
  sound_play(SFX_STEP, 70, 500);
}

/* What he does not find out by himself here he hears when he has been about for a long time: */
#define HINT_SHY 34
#define HINT_COLD 33
#define COLD_TOLD 1800               /* ticks in which nothing has burnt, */
#define ALONE_TOLD 1800              /* and in which all but the last one have sat there */

/* What each of them does on its own: wait for its turn, leap, sit and grow warm, or flee. */
static void tick_little(struct Little* p, int i){
  int last_one = i == huddle.count - 1;
  p->timer++;
  if (p->state == LITTLE_AWAY){
    if (!huddle.since || p->timer < (last_one ? 1 : 60 + i * LITTLE_NEXT) || huddle.since < 60 + i * LITTLE_NEXT) return;
    little_comes(p, i);
    return;
  }
  if (p->state == LITTLE_SITS){
    p->warm = num_min(p->warm + 1, 256);
    if (!huddle.since && !game_done(huddle.thing)) little_dives(p);
    else if (little_scared(p)){
      little_dives(p);
      /* The others only duck. */
      for (int k = 0; k < huddle.count; k++) if (littles[k].state == LITTLE_SITS) littles[k].timer = 0;
    }
    return;
  }
  int flies = p->vx || p->vy;
  if (last_one && !flies && (p->state == LITTLE_SHY || p->state == LITTLE_FOLLOWS)){
    if (little_scared(p)){
      huddle.trust = 0;
      sound_play(SFX_CHIRP, 140, 520);
      little_leaps(p, huddle.shy_x, huddle.shy_y, 40, LITTLE_FOLLOWS);
      return;
    }
    shy_thinks(p);
    return;
  }
  if (!flies) return;
  p->vy += LITTLE_FALLS;
  p->x += p->vx;
  p->y += p->vy;
  if (p->vy < 0 || p->y < p->land_y) return;
  p->x = p->land_x;
  p->y = p->land_y;
  p->vx = 0;
  p->vy = 0;
  if (p->state == LITTLE_LEAPS){
    sound_play(SFX_SQUISH, 60, 420 + i * 12);
    p->look = p->seat < huddle.x ? 1 : -1;
    little_go(p, LITTLE_SITS);
    if (last_one) damp_learnt(HINT_SHY);
  } else if (p->state == LITTLE_DIVES){
    sound_play(SFX_SPLASH, 50, 360);
    p->warm = 0;
    if (last_one){
      p->x = huddle.shy_x;
      p->y = huddle.shy_y;
      huddle.trust = 0;
      little_go(p, LITTLE_SHY);
    } else little_go(p, LITTLE_AWAY);
    huddle.since = num_max(huddle.since, 1);
  } else if (p->x == huddle.shy_x) little_go(p, LITTLE_SHY);
  else p->timer = 0;
}

/* They come while there is fire. When all of them sit there and the last one is warm, the way is free, and the
 * music changes. */
static void tick_huddle(void){
  struct Huddle* h = &huddle;
  if (!h->x || !game_near(h->x << 8, h->y << 8, 330)) return;
  h->since = huddle_fire() ? h->since + 1 : 0;
  if (h->since) light_warms(h->x, h->y - 20, h->hue);
  int here = game_near(h->x << 8, h->y << 8, 0);           /* it is of the bowl that he sees that something is said */
  if (here && !h->since && !game_done(h->thing) && ++h->cold == COLD_TOLD) damp_hint(HINT_COLD);
  int sit = 0;
  for (int i = 0; i < h->count; i++){
    tick_little(&littles[i], i);
    sit += littles[i].state == LITTLE_SITS;
  }
  if (here && sit == h->count - 1 && littles[h->count - 1].state == LITTLE_SHY && ++h->alone == ALONE_TOLD) damp_hint(HINT_SHY);
  if (sit == h->count && littles[h->count - 1].warm > 60){
    h->full++;
    int k = h->full / 14 - 2;
    if (h->full % 14 == 0 && k >= 0 && k < 5 && !game_done(h->thing)) sound_play(SFX_BELL, 120, hue_note(k * 2 % 8));
    if (h->full == 110 && !game_done(h->thing)){
      game_do(h->thing);
      game_do(h->shy_thing);
      game_save();
      thing_show(h->shy_x >> 8, (h->shy_y >> 8) - 20, 70);     /* the door is where that one has been waiting */
      if (mood != MOOD_WARM) sound_music(MUSIC_HEARTH);
      mood = MOOD_WARM;
    }
  }
  if (game_done(h->thing)) thing_send(h->id, 1);
  /* All of them breathe out together, and it can be seen. */
  if (h->full > 110 && play.time % 90 == 0) for (int i = 0; i < h->count; i++) if (littles[i].state == LITTLE_SITS) spark_fire(SPARK_EMBER, littles[i].x, littles[i].y - 2200, 1, 60, 0, -90, h->hue);
}

/* It sits upright: a belly, a head on it, and ears that hang back when it leaps.
 * More makes it larger all around, for its cold edge; low is how far it ducks. */
static void little_shape(struct Little* p, int x, int y, int low, int more, int colour){
  int r = p->size;
  int ear = num_sin(play.time * 8 + p->seat * 50) >> 5;
  int back = num_clamp(-p->vx * 2, -900, 900);
  int hx = x + p->look * r / 6;
  int hy = y - r * 2 + low;
  skin_ball(x, y - r * 7 / 8, r + more, colour);
  skin_ball(x - p->look * r / 3, y - r * 5 / 8, r * 3 / 4 + more, colour);
  skin_ball(hx, hy, r * 7 / 8 + more, colour);
  for (int k = -1; k <= 1; k += 2)
    skin_limb(hx + k * r / 2, hy - r / 2, r / 3 + more, hx + k * r * 3 / 4 + ear + back, hy - r * 5 / 3 + low, r / 8 + more, colour);
}

/* The warmer it gets, the more it glows, the lower it sits, and the further its eyes fall shut. */
static void draw_little(struct Little* p){
  int sits = p->state == LITTLE_SITS;
  if (p->state == LITTLE_AWAY || !game_near(p->x, p->y, 16)) return;
  int r = p->size;
  int breath = num_sin(play.time * 6 + p->seat * 70) >> 6;                   /* -64 .. 64 */
  int fears = p->state == LITTLE_SHY && num_abs(wick.x - p->x) + num_abs(wick.y - p->y) < SHY_SEEN << 8 ? TRUSTS - huddle.trust : 0;
  int low = breath + (sits && p->timer < 40 && p->warm > 40 ? r * 2 / 3 : sits ? r * p->warm / 1200 : r * fears / TRUSTS);
  int x = p->x;
  int y = p->y + 200;
  drops_open();
  little_shape(p, x, y, low, 170, C_INK + 2);
  skin_layer = 2;
  little_shape(p, x, y, low, 0, C_INK);
  /* Warmth is seen from the outside. */
  if (p->warm > 20){
    skin_layer = 3;
    skin_ball(x + p->look * r / 5, y - r * 3 / 4, r * p->warm / 560, SKIN_FIRE(huddle.hue, 1));
    skin_ball(x + p->look * r / 5, y - r * 3 / 4, r * p->warm / 1000, SKIN_FIRE(huddle.hue, 1 + p->warm / 128));
  }
  /* Eyes: round, then heavy, then shut. */
  int shut = sits ? num_clamp(p->warm * 2 - 160, 0, 256) : 0;
  int ex = x + p->look * r * 2 / 5;
  int ey = y - r * 2 + low;
  for (int k = -1; k <= 1; k += 2){
    int at = ex + k * r * 2 / 5;
    skin_layer = 4;
    if (shut > 200 || (play.time + p->seat * 13) % 170 < 6){
      skin_limb(at - 210, ey + 60, 150, at + 210, ey + 60, 150, C_INK + 3);
      continue;
    }
    skin_ball(at, ey, r / 4 + 90, SKIN_FIRE(HUE_DAMP, 5));
    skin_layer = 5;
    skin_ball(at + p->look * 70, ey, r / 7 + 40, SKIN_FIRE(HUE_DAMP, 7));
    skin_layer = 6;
    if (shut) skin_limb(at - 260, ey - 560 + shut, 300, at + 260, ey - 560 + shut, 300, C_INK);
  }
  skin_close(0);
}

/* ---- The table ---- */

/* It is laid for those who have gone. Of each there is only a hat left, over a chair
 * and behind a cup. They turn to whoever comes in, and the nearest one is lifted. At
 * one place there is a cup and nothing else: that chair stands in the last hall now. */
#define SEATS 8
#define MARLS 3                      /* the number of that place */
#define HAT_HIGH 38                  /* cells above the floor: the brim */
#define BOARD_HIGH 18                /* the upper edge of the table */
static int table_x;                  /* cells, 0 if there is none */
static int table_y;                  /* its floor */
static int table_w;
static int hat_up[8];                /* 0 .. 256 */

/* The hats, every one of another kind: x, y is the middle of the brim, lean tips it
 * to one side, and what hangs down from it sways. */
static void draw_hat(int kind, int x, int y, int lean, int sway){
  int tip = lean / 2;                /* how far its upper end is shifted */
  skin_open();
  if (kind == 0){
    /* A top hat. */
    skin_limb(x - 2300, y - lean, 330, x + 2300, y + lean, 330, C_PETAL + 3);
    skin_limb(x, y - 700, 1080, x + tip, y - 3300, 1240, C_PETAL + 3);
    skin_layer = 2;
    skin_limb(x - 850, y - 700 - lean / 3, 330, x + 850, y - 700 + lean / 3, 330, C_CLOTH + 2);
  } else if (kind == 1){
    /* One for a lady, with a feather. */
    skin_limb(x - 2300, y + 500 - lean, 260, x - 500, y - 300, 420, C_CLOTH + 1);
    skin_limb(x + 500, y - 300, 420, x + 2300, y + 500 + lean, 260, C_CLOTH + 1);
    skin_ball(x + tip / 2, y - 1100, 1420, C_CLOTH + 1);
    skin_layer = 2;
    skin_limb(x - 1100, y - 500 - lean / 3, 260, x + 1100, y - 500 + lean / 3, 260, SKIN_BONE);
    skin_limb(x + 900, y - 900, 230, x + 1900 + tip, y - 2500, 420, C_PETAL + 6);
    skin_limb(x + 1900 + tip, y - 2500, 420, x + 1500 + tip + sway, y - 4100, 120, C_PETAL + 6);
  } else if (kind == 2){
    /* The cap of a miner; its lamp has a little left. */
    skin_ball(x + tip / 2, y - 700, 1560, SKIN_LEATHER);
    skin_limb(x - 1500, y, 330, x + 2300, y + 100 + lean, 260, SKIN_LEATHER);
    skin_layer = 2;
    skin_ball(x + 1100, y - 900, 640, SKIN_BRASS);
    skin_layer = 3;
    skin_ball(x + 1300, y - 900, 380, SKIN_FIRE(HUE_CARBON, 5));
  } else if (kind == 3){
    /* A bowler. */
    skin_limb(x - 2300, y - 300 - lean, 260, x - 1100, y, 330, C_PETAL + 3);
    skin_limb(x - 1100, y, 330, x + 1100, y, 330, C_PETAL + 3);
    skin_limb(x + 1100, y, 330, x + 2300, y - 300 + lean, 260, C_PETAL + 3);
    skin_limb(x, y - 900, 1330, x + tip / 2, y - 1300, 1400, C_PETAL + 3);
    skin_layer = 2;
    skin_limb(x - 1150, y - 550 - lean / 3, 260, x + 1150, y - 550 + lean / 3, 260, SKIN_BONE);
  } else if (kind == 4){
    /* A cap of wool that is too long. */
    skin_limb(x, y - 500, 1300, x + 500 + tip, y - 2500, 900, C_CLOTH + 2);
    skin_limb(x + 500 + tip, y - 2500, 900, x + 2300 + tip, y - 2300 + sway, 420, C_CLOTH + 2);
    skin_layer = 2;
    skin_limb(x - 1250, y - 100 - lean / 3, 480, x + 1250, y - 100 + lean / 3, 480, SKIN_BONE);
    skin_ball(x + 2500 + tip, y - 1800 + sway, 620, SKIN_BONE);
  } else if (kind == 5){
    /* A bonnet with its ribbons open. */
    skin_ball(x + tip / 2, y - 1300, 1700, C_PETAL + 5);
    skin_limb(x - 1200, y - 100, 200, x - 900 + sway, y + 2300, 150, C_CLOTH + 3);
    skin_limb(x + 1200, y - 100, 200, x + 900 + sway, y + 2000, 150, C_CLOTH + 3);
    skin_layer = 2;
    for (int i = -3; i <= 3; i++) skin_ball(x + i * 620, y - 60 - i * i * 110 + i * lean / 4, 480, SKIN_BONE);
  } else {
    /* The straw hat of a child. */
    skin_limb(x - 1900, y - lean, 260, x + 1900, y + lean, 260, C_CLOTH + 3);
    skin_limb(x, y - 500, 800, x + tip / 2, y - 1100, 820, C_CLOTH + 3);
    skin_layer = 2;
    skin_limb(x - 760, y - 520, 230, x + 760, y - 520, 230, SKIN_FIRE(HUE_STRONTIUM, 1));
    skin_limb(x + 700, y - 420, 200, x + 1500 + sway, y + 900, 130, SKIN_FIRE(HUE_STRONTIUM, 1));
  }
  skin_close(0);
}

/* Chairs, the board with its cloth, the hats of those who are not there, and a cup for each. */
static void draw_table(void){
  if (!table_x || !game_near(table_x + table_w / 2 << 8, table_y << 8, table_w / 2 + 40)) return;
  int here = num_abs((wick.y >> 8) - table_y + 30) < 60;
  int y = table_y << 8;
  /* The chairs, and the trestles under the board. */
  skin_open();
  for (int i = 0; i < SEATS; i++){
    int x = table_x + (2 * i + 1) * table_w / (2 * SEATS) << 8;
    if (i == MARLS || !game_near(x, y, 24)) continue;
    for (int k = -1; k <= 1; k += 2) skin_limb(x + k * 2100, y - (BOARD_HIGH << 8), 300, x + k * 2200, y - (32 << 8), 260, C_CLOTH);
    skin_limb(x - 2200, y - (31 << 8), 460, x + 2200, y - (31 << 8), 460, C_CLOTH);
    skin_limb(x - 2100, y - (25 << 8), 260, x + 2100, y - (25 << 8), 260, C_CLOTH);
  }
  for (int x = table_x + 10; x < table_x + table_w; x += 57){
    skin_limb(x - 5 << 8, y, 330, x << 8, y - (16 << 8), 330, C_CLOTH);
    skin_limb(x + 5 << 8, y, 330, x << 8, y - (16 << 8), 330, C_CLOTH);
  }
  /* A cloth lies on it, with a scalloped edge. */
  skin_layer = 2;
  for (int x = table_x + 3; x < table_x + table_w - 2; x += 7) skin_ball(x << 8, y - (14 << 8) - 90, 560, C_PETAL + 4);
  skin_layer = 3;
  skin_limb(table_x + 1 << 8, y - (16 << 8), 460, table_x + table_w - 1 << 8, y - (16 << 8), 460, C_PETAL + 5);
  skin_close(0);
  for (int i = 0; i < SEATS; i++){
    int x = table_x + (2 * i + 1) * table_w / (2 * SEATS) << 8;
    if (!game_near(x, y, 24)) continue;
    int far = num_abs(wick.x - x) >> 8;
    int up = here && far < 14 && i != MARLS ? 256 : 0;
    if (up && !hat_up[i]) sound_play(SFX_CHIRP, 40, 190 + i * 12);
    hat_up[i] = num_toward(hat_up[i], up, 14);
    int lean = here ? num_clamp(wick.x - x >> 5, -420, 420) : 0;
    if (i != MARLS)
      draw_hat(i - (i > MARLS), x, y - (HAT_HIGH << 8) + (num_sin(play.time * 5 + i * 150) >> 5) - hat_up[i] * 7, lean, num_sin(play.time * 7 + i * 210) >> 2);
    /* A cup, and in it what they have left of warmth. */
    int cx = x + (i & 1 ? 900 : -700);
    int cy = y - (BOARD_HIGH + 1 << 8);
    skin_open();
    skin_limb(cx, cy - 200, 380, cx, cy - 900, 440, i % 3 ? SKIN_BONE : SKIN_BRASS);
    skin_ball(cx + 560, cy - 560, 200, SKIN_BONE);
    skin_layer = 2;
    skin_ball(cx, cy - 1080, 300, SKIN_FIRE(HUE_CARBON, 3 + (num_sin(play.time * 9 + i * 300) >> 11)));
    skin_close(0);
    if (i % 2 == 0) fire_lamp(cx, cy - 1800, 11, HUE_CARBON, 420 + hat_up[i]);
  }
}

/* ---- Openings ---- */

#define BAY_RING 5                   /* cells: the stones around it */
#define BAY_SPRINGS 20               /* cells above the floor where the arch begins */
#define BAY_JOINT 9                  /* cells from one joint between two stones to the next */

/* Each side of the arch is part of a circle around the foot of the other one. */
static void cut_bay(int x, int floor, int w){
  int half = w / 2;
  for (int up = 0; up < BAY_SPRINGS + w + BAY_RING; up++){
    for (int i = -half - BAY_RING; i <= half + BAY_RING; i++){
      int side = num_abs(i);
      int rise = num_max(up - BAY_SPRINGS, 0);
      int far = rise ? num_length(side + half, rise) - w : side - half;
      if (far > BAY_RING) continue;
      int at = (floor - 1 - up << WORLD_SHIFT) + x + i;
      int along = rise ? num_angle(side + half, rise) * w * 6 / TURN : up;
      if (far <= 0) world_wall[at] = 0;
      else if (far > 1 && along % BAY_JOINT) world_wall[at] = CELL_COL(land_cell(BRICK, x + side, floor - up));
    }
  }
}

/* ---- Who looks in ---- */

/* When the first lights are out something very large walks along with him outside,
 * from one opening to the next, and looks in. It does nothing else. */
#define BAYS 8
#define PEEPS_AFTER 2                /* lights that have to be out before it comes */
#define PEEP_NEAR 44                 /* cells from him to the opening it looks in at */
#define PEEP_OPENS 50                /* ticks, as painted in watch-opens */
struct Bay {
  int x;                             /* cells: its middle */
  int y;                             /* and its floor */
};
static struct Bay bays[BAYS];
static int bay_count;
static int peep_bay;                 /* where it is */
static int peep_open;                /* 0 .. PEEP_OPENS */
static int peep_shy;                 /* ticks it stays away after something was thrown at it */
static int watch_opens;              /* moves */
static int watch_stares;

/* It comes to the opening he stands at, and flinches if he throws something at it. */
static void tick_peep(void){
  int want = -1;
  if (peep_shy) peep_shy--;
  if (round_out >= PEEPS_AFTER && !kept && !peep_shy && last.stage < LAST_DAWN)
    for (int i = 0; i < bay_count; i++) if (num_abs((wick.x >> 8) - bays[i].x) < PEEP_NEAR && num_abs((wick.y >> 8) - bays[i].y + 34) < 60) want = i;
  if (peep_open && num_abs((wick.x >> 8) - bays[peep_bay].x) < 200)
    for (int i = 0; i < SPITS; i++)
      if (spits[i].side == SPIT_OURS && spits[i].way != FLY_ORBIT && num_abs((spits[i].x >> 8) - bays[peep_bay].x) < 26 && num_abs((spits[i].y >> 8) - bays[peep_bay].y + 30) < 30) peep_shy = 150;
  if (want >= 0 && want != peep_bay && !peep_open) peep_bay = want;
  int goes_on = want == peep_bay && !peep_shy;
  if (goes_on && !peep_open) sound_play(SFX_CHOIR, 110, 100);
  peep_open = num_clamp(peep_open + (goes_on ? 1 : peep_shy ? -6 : -2), 0, PEEP_OPENS);
}

/* The eye is as large as the opening, and tilts towards him. */
static void draw_peep(void){
  if (!peep_open) return;
  int x = bays[peep_bay].x << 8;
  int y = bays[peep_bay].y - 29 << 8;
  if (!game_near(x, y, 40)) return;
  int mirror = wick.x < x;
  int tilt = num_clamp((wick.y - y) / 256, -40, 40);
  skin_open();
  if (peep_open < PEEP_OPENS) act_draw(watch_opens, peep_open, x, y, 0, mirror, 214);
  else act_draw(watch_stares, play.time, x + (mirror ? -500 : 500), y, mirror ? -tilt : tilt, mirror, 214);
  skin_close(0);
  fire_lamp(x, y, 22, HUE_DAMP, peep_open * 14);
}

/* ---- What falls out, and falls dry ---- */

#define PLUGS 6

/* A piece of masonry over a hole. */
struct Plug {
  int x;                             /* cells */
  int y;
  int w;
  int id;
  int thing;
  int open;
  int wait;                          /* ticks until it falls, once its signal has come */
  int sings;
};
static struct Plug plugs[PLUGS];
static int plug_count;

#define PLUG_H 32                    /* cells */
#define PLUG_SINGS 104               /* ticks from one note to the next */
#define PLUG_WAITS 74                /* ticks in which the picture gets to where it falls, */
#define PLUG_LOOK 60                 /* and stays there */

/* It falls out when its signal comes, or is gone already if that was in another game. If it is out of sight the picture
 * goes there first. What sings below is heard and seen through the hole. */
static void tick_plug(struct Plug* p){
  if (p->open && p->sings && play.time % PLUG_SINGS == 0){
    int hue = play.time / PLUG_SINGS * 3 & 7;
    int x = p->x + p->w / 2 << 8;
    int y = p->y << 8;
    if (!game_near(x, y, 220)) return;
    sound_play(SFX_BELL, 50, hue_note(hue));
    for (int i = 0; i < 9; i++) spark_add(SPARK_EMBER, x + num_spread(3600), y + num_random(4000), 0, -200 - i * 30, 200, fire_tone(hue, 4 + (i & 1)), 1 + (i & 1) + SPARK_ADD);
  }
  if (p->open || !(thing_signal(p->id) || game_done(p->thing))) return;
  if (!game_done(p->thing)){
    int x = p->x + p->w / 2;
    if (!p->wait) p->wait = !game_near(x << 8, p->y << 8, -20) && thing_show(x, p->y, PLUG_LOOK) ? PLUG_WAITS : 1;
    if (--p->wait) return;
  }
  p->open = 1;
  scene_edit(EDIT_BOX, p->x, p->y, p->w, PLUG_H, 0);
  if (game_done(p->thing)) return;
  game_do(p->thing);
  game_save();
  sound_play(SFX_CRUMBLE, 230, 200);
  sound_play(SFX_BLAST_SMALL, 160, 150);
  game_shake(1200);
  for (int i = 0; i < 40; i++){
    int x = p->x + num_random(p->w);
    int y = p->y + num_random(PLUG_H);
    spark_carry(x << 8, y << 8, num_spread(300), num_random(300), land_cell(RUBBLE, x, y));
  }
}

/* The light of whatever sings below. */
static void draw_plug(struct Plug* p){
  int x = p->x + p->w / 2 << 8;
  int y = p->y + PLUG_H << 8;
  int left = 90 - play.time % PLUG_SINGS;
  if (p->open && p->sings && left > 0 && game_near(x, y, 200)) fire_lamp(x, y - (left << 7), 26, play.time / PLUG_SINGS * 3 & 7, left * 14);
}

/* Small things with a place and a number. */
struct Link {
  int x;
  int y;
  int id;
  int brawl;                         /* the thing it asks, or -1 */
};
#define LINKS_MOST 6
static struct Link wins[6];
static int win_count;
static struct Link sinks[6];
static int sink_count;

/* The fight in whose room a place lies, or -1. */
static int brawl_around(int x, int y){
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (thing_same(t->kind, "brawl") && x >= t->x && y >= t->y && x < t->x + (t->value << TILE_SHIFT) && y < t->y + (t->more << TILE_SHIFT)) return i;
  }
  return -1;
}

/* A list that is full gives its first one again: the map has never so many. */
static struct Link* add_link(struct Link* list, int* count, struct Thing* t){
  if (*count >= LINKS_MOST) return &list[0];
  struct Link* l = &list[(*count)++];
  l->x = t->x;
  l->y = t->y;
  l->id = t->value;
  l->brawl = -1;
  return l;
}

/* ---- All of it ---- */

void walk_begin(void){
  round_count = 0;
  round_out = 0;
  kept = 0;
  robbed = 0;
  beads_x = 0;
  beads_id = 0;
  mood = MOOD_USUAL;
  huddle.x = 0;
  huddle.count = 0;
  huddle.shy_x = 0;
  table_x = 0;
  plug_count = 0;
  win_count = 0;
  sink_count = 0;
  bay_count = 0;
  peep_bay = 0;
  peep_open = 0;
  peep_shy = 0;
  watch_opens = act_find("watch-opens");
  watch_stares = act_find("watch-stares");
}

int walk_thing(struct Thing* t, int number){
  if (thing_same(t->kind, "beads")){
    beads_x = t->x << 8;
    beads_y = t->y << 8;
    beads_id = t->value;
    beads_thing = number;
    return 1;
  }
  if (thing_same(t->kind, "huddle")){
    huddle.x = t->x;
    huddle.y = t->y;
    huddle.count = num_min(t->value, LITTLES);
    huddle.id = t->more;
    huddle.thing = number;
    return 1;
  }
  if (thing_same(t->kind, "shy")){
    huddle.shy_x = t->x << 8;
    huddle.shy_thing = number;
    huddle.shy_y = land_floor(t->x, t->y - 16) << 8;
    return 1;
  }
  if (thing_same(t->kind, "table")){
    table_x = t->x;
    table_y = land_floor(t->x, t->y - 16);
    table_w = t->value << TILE_SHIFT;
    for (int x = table_x; x < table_x + table_w; x++) for (int j = 0; j < 3; j++) if (!CELL_MAT(world_at(x, table_y - 18 + j))) world_put(x, table_y - 18 + j, land_cell(WOOD, x, table_y + j));
    return 1;
  }
  if (thing_same(t->kind, "bay")){
    int floor = land_floor(t->x, t->y - 16);
    cut_bay(t->x, floor, t->value << TILE_SHIFT);
    if (bay_count >= BAYS) return 1;
    bays[bay_count].x = t->x;
    bays[bay_count++].y = floor;
    return 1;
  }
  if (thing_same(t->kind, "won")){
    add_link(wins, &win_count, t)->brawl = brawl_around(t->x, t->y);
    return 1;
  }
  if (thing_same(t->kind, "sink")){
    add_link(sinks, &sink_count, t);
    return 1;
  }
  if (thing_same(t->kind, "plug")){
    if (plug_count >= PLUGS) return 1;
    struct Plug* p = &plugs[plug_count++];
    p->x = t->x;
    p->y = t->y;
    p->w = t->value << TILE_SHIFT;
    p->id = t->more;
    p->thing = number;
    p->open = 0;
    p->wait = 0;
    p->sings = thing_same(t->word, "sings");
    return 1;
  }
  return 0;
}

/* Everybody to where they belong at the beginning, or, if that has been done
 * already, to the fire. */
static void place_littles(void){
  struct Huddle* h = &huddle;
  if (!h->x) return;
  int warm = game_done(h->thing);
  h->since = 0;
  h->hue = HUE_CARBON;
  h->trust = 0;
  h->cold = 0;
  h->alone = 0;
  h->full = warm ? 200 : 0;
  for (int i = 0; i < h->count; i++){
    struct Little* p = &littles[i];
    int far = 28 + i / 2 * 11;
    if (i == h->count - 1) far = 19;                       /* the best place is kept for the last */
    p->seat = h->x + (i & 1 ? far : -far);
    p->size = 1050 + i * 7 % 5 * 110;
    if (i == h->count - 1) p->size = 860;
    p->warm = warm ? 256 : 0;
    p->look = i & 1 ? -1 : 1;
    p->vx = 0;
    p->vy = 0;
    p->x = p->seat << 8;
    p->y = land_floor(p->seat, h->y - 24) << 8;
    little_go(p, warm ? LITTLE_SITS : LITTLE_AWAY);
    if (warm) p->timer = 99;
    if (warm || i < h->count - 1) continue;
    p->x = h->shy_x;
    p->y = h->shy_y;
    p->state = LITTLE_SHY;
  }
}

void walk_enter(void){
  for (int i = 0; i < ROUNDS; i++){
    int light = light_round(i);
    if (!light) break;
    rounds[round_count++].light = light;
  }
  kept = beads_id && game_done(beads_thing);
  int x;
  int y;
  door_goal = beads_id ? thing_find("goal", beads_id, &x, &y) : -1;
}

void walk_rest(void){
  mood = MOOD_USUAL;
  peep_open = 0;
  for (int i = 0; i < ROUNDS; i++){
    rounds[i].met = 0;
    rounds[i].away = 0;
    rounds[i].safe = 0;
  }
  place_littles();
}

void walk_tick(void){
  tick_rounds();
  tick_peep();
  pass_door();
  tick_huddle();
  for (int i = 0; i < win_count; i++) if (wins[i].brawl >= 0 && game_done(wins[i].brawl)) thing_send(wins[i].id, 1);
  for (int i = 0; i < sink_count; i++) if (thing_signal(sinks[i].id)) dark_dry(sinks[i].x, sinks[i].y);
  for (int i = 0; i < plug_count; i++) tick_plug(&plugs[i]);
}

void walk_draw(void){
  draw_peep();
  draw_beads();
  draw_table();
  for (int i = 0; i < plug_count; i++) draw_plug(&plugs[i]);
  if (huddle.x && game_near(huddle.x << 8, huddle.y << 8, 330)) for (int i = 0; i < huddle.count; i++) draw_little(&littles[i]);
}

void walk_init(void){
  struct Kind* k = beast_kind("snatcher", SNATCH_LIFE, 1700, 0, snatcher_think, snatcher_draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_WET | KIND_DAMP | KIND_FLIES;
  k->struck = snatcher_struck;
  k->touches = snatcher_touches;
  k->dies = snatcher_dies;
  k->line = "A snatcher. It takes the lights that you leave alone. Hit it before it is back in the ceiling, and it lets go.";
}
