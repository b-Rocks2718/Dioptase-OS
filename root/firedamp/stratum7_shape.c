/* The last fight: what happens in which order, and whose turn it is. See
 * stratum7_last.h. Main process.
 *
 * All of it is one creature, "shape", in the states LAST_MIRROR .. LAST_BARE. How
 * much of its life each part of the fight is worth is up to this file; what it
 * does in each is in a file of its own. */
#include "plat.h"
#include "num.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "sound.h"
#include "script.h"
#include "thing.h"
#include "stratum7_last.h"

#define LIFE 3000
#define DUEL_ENDS 74                 /* percent of its life that is left */
#define SHAPES_END 32
#define SCRATCH 10                   /* points */

/* What has been won of this fight stays won: whoever has been put out in a later part finds it there again, except on
 * the hardest level. The part he has got to; it is forgotten with the stratum. */
static int reached;
#define KNOWS_HIM 34                 /* ticks for which it stands before him as his reflection all the same */
#define MERCILESS 2                  /* saved.level */

#define FLAGS (KIND_BOSS | KIND_DAMP | KIND_WET)

/* So many percent of all the life it began with. */
static int part_of(struct Beast* b, int percent){ return b->most * percent / 100; }

/* The fight goes on to its next part, and the hall with it. */
static void go(struct Beast* b, int stage){
  beast_go(b, stage);
  last_go(stage);
}

/* The reflection stops following him. */
static void begin(struct Beast* b){
  go(b, LAST_MIRROR);
  duel_begin(b);
}

/* It gives up what it has been so far, with a cry that is lower each time, and flows on to the shapes or to the heart.
 * No more of its life is left then than belongs to that part. */
static void becomes(struct Beast* b, int stage){
  int heart = stage == LAST_HEART;
  sound_play(ITS_CRY, 256, heart ? 170 : 215);
  b->life = num_min(b->life, part_of(b, heart ? SHAPES_END : DUEL_ENDS));
  if (b->state == LAST_DUEL) drops_from(&other);
  if (heart) heart_begin(b);
  else forms_begin(b);
  go(b, stage);
  reached = num_max(reached, stage);
}

/* The part that is on has its turn, and when it is over the next one begins. */
static void think(struct Beast* b){
  /* beast_spawn has only just made it. */
  if (b->state == LAST_NONE) begin(b);
  /* It is not over before there is nothing left of it. Whoever sits still beside what is bare does what he should,
   * and no sparks fly away from there to show him the door. */
  game_alarm();
  if (b->state <= LAST_DUEL){
    duel_think(b);
    if (b->state == LAST_DUEL && reached > LAST_DUEL && saved.level < MERCILESS){
      if (b->timer == 1) game_note("It remembers you.");
      if (b->timer > KNOWS_HIM) becomes(b, reached);
    } else if (b->state == LAST_DUEL && b->life <= part_of(b, DUEL_ENDS)) becomes(b, LAST_SHAPES);
  } else if (b->state == LAST_SHAPES){
    if (!forms_think(b)) becomes(b, LAST_HEART);
  } else heart_think(b);
  /* What is bare is no enemy any more, and fire that warms it does not glance off. */
  if (b->kind) b->kind->flags = FLAGS | (b->state > LAST_HEART ? KIND_CALM : 0);
}

/* As what it is seen just now. */
static void draw(struct Beast* b){
  if (b->state <= LAST_DUEL) duel_draw(b);
  else if (b->state == LAST_SHAPES) forms_draw(b);
  else heart_draw(b);
}

/* What a blow takes in a part of the fight that ends at so many percent. None is so strong that it leaves a part out,
 * and the last scratch of a part goes with the blow before it: nobody has to look for one more point. */
static int cut(struct Beast* b, int points, int end){
  int left = num_max(b->life - part_of(b, end), 0);
  return points > 0 && left - points < SCRATCH ? left : points;
}

/* What gets through of a blow is up to the part that is on. */
static int struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state <= LAST_DUEL) return cut(b, duel_struck(b, points, hue), DUEL_ENDS);
  if (b->state == LAST_SHAPES) return cut(b, forms_struck(b, points, hue, x, y), SHAPES_END);
  return heart_struck(b, points, hue, x, y);
}

#define DUEL_RADIUS 2300

/* Is a circle in it? The one who has come out of the mirror is as long as Wick: head and chest, and two places further
 * back along the way he has come. The others know for themselves. */
static int touches(struct Beast* b, int x, int y, int r){
  if (b->state == LAST_SHAPES) return forms_touch(x, y, r);
  if (b->state > LAST_SHAPES) return heart_touch(b, x, y, r);
  for (int i = 0; i < 3; i++){
    int at = other.trail_at - i * 9 & TRAIL - 1;
    int dx = i ? other.trail_x[at] - x : b->x - x;
    int dy = i ? other.trail_y[at] - y : b->y - y;
    int all = DUEL_RADIUS - i * 600 + r;
    if (num_abs(dx) > all || num_abs(dy) > all) continue;
    if ((dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4) < (all >> 4) * (all >> 4)) return i + 1;
  }
  return 0;
}

/* No fire puts an end to it. What is bare stays, without its life at the foot of the picture, until it is warm. */
static int stays(struct Beast* b){ return 1; }

/* ---- For stratum7.c ---- */

/* Registers the last great one. */
void shape_init(void){
  struct Kind* k = beast_kind("shape", LIFE, DUEL_RADIUS, 0, think, draw);
  k->flags = FLAGS;
  k->struck = struck;
  k->ends = stays;
  k->touches = touches;
}

/* A new world, before its things are read. */
void shape_begin(void){
  reached = LAST_NONE;
  hall_begin();
  forms_dress();
  heart_dress();
  dawn_dress();
}

/* These hand the stratum's hooks on to the hall, and to the dawn once it has begun. */
int shape_thing(struct Thing* t, int number){ return hall_thing(t, number); }
void shape_enter(void){ bright_hall_enter(); }
void shape_rest(void){ hall_rest(); }
void shape_tick(void){
  bright_hall_tick();
  if (last.stage >= LAST_DAWN) dawn_tick();
}
void shape_draw(void){
  bright_hall_draw();
  if (last.stage >= LAST_DAWN) dawn_draw();
}
