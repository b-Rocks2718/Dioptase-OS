/* Whoever has Wick's shape, in the great hall: at first only what a mirror would
 * show on the far wall. When all colours but violet are back it stops doing what
 * he does, and wants to be chased. See stratum7.h. Main process.
 *
 * Things of the map that this file knows:
 *
 *   mirror x y w h            the hall: upper left corner, and size. Its two sides are alike
 */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "draught.h"
#include "stratum7.h"

/* The great hall. What is on one side of its middle is on the other side too. */
struct Hall {
  int x;                             /* cells; w 0 if there is none */
  int y;
  int w;
  int h;
};
static struct Hall hall;
static struct Hero twin;
static int shown;                    /* of the mirror's picture: 0 .. 256 */

/* ---- What the mirror shows ---- */

#define APART 46                     /* cells between him and the middle below which it is not seen */

/* Is he in there, or not more than so many cells outside of it? */
static int in_hall(int more){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  return hall.w && x > hall.x - more && x < hall.x + hall.w + more && y > hall.y - more && y < hall.y + hall.h + more;
}

/* Cold glints and a little of the dark, where it appears or goes. */
static void puff(int x, int y, int count){
  spark_burst(SPARK_GLINT, x, y, count, 500, 0, -60, 36, fire_tone(HUE_DAMP, 6), 1 + SPARK_ADD);
  spark_burst(SPARK_DUST, x, y, count / 2, 400, 0, -40, 40, skin_mix(24, 36, 50, 0), 2);
}

/* On the other side of the hall it does what he does, unless he is too close to the middle, or rock is where it
 * would be. */
static void tick_mirror(void){
  int middle = hall.x + hall.w / 2;
  int x = 2 * middle - (wick.x >> 8);
  int there = in_hall(0) && num_abs((wick.x >> 8) - middle) > APART && !IS_FIRM(CELL_MAT(world_at(x, wick.y >> 8))) && !play.died && !home_is_on();
  if (!there){
    if (shown > 128) puff(twin.x, twin.y, 14);
    shown = 0;
    return;
  }
  if (!shown) puff(x << 8, wick.y, 14);
  shown = num_min(shown + 12, 256);
  hero_mirror_across(&twin, &wick, middle << 8);
  dark_dress(&twin);
}

/* ---- The chase ---- */

/* It runs up along the walls and around the ledges as he would, leaps across
 * when he is close, when a door lies in its way or when its feet lose hold, each
 * time to a higher place, and waits when he falls behind. It never flees for
 * long: then it sits there and lets him come. Touched, it slips away; the third
 * time, or right at the top, it has had what it wanted.
 *
 * a: how fast it runs; b: how often he has caught it; c, d: where it slips to */
#define RUNS 0
#define LEAPS 1
#define WAITS 2
#define SLIPS 3
#define YIELDS 4
#define RIDE 1500
#define FASTEST 540                  /* 1/256 cells a tick: he runs at 560 */
#define LOSES 170                    /* cells: it waits for him when he is farther behind than that */
#define FEARS 46                     /* and leaps when he is so close */
#define CATCH 17
#define CATCHES 3
#define SLIP 46                      /* ticks */
#define SLIP_HIGH 120                /* cells it slips upwards */
#define YIELD 64                     /* ticks */
#define TIRES 360                    /* ticks for which it runs and leaps before it lets him come */
#define COMES_AFTER 110              /* ticks for which he is far above or below it before it comes to where he is: */
#define FAR_BELOW 96                 /* so many cells */
#define LEAP_TIME 60                 /* ticks from one wall to the other, */
#define LEAP_HIGH 44                 /* cells that it is higher up afterwards; */
#define WEIGHT 46                    /* so much faster it falls with each tick (beast_fall) */
static int runner;                   /* its number among the beasts + 1, or 0 */
static int fled;                     /* ticks it has run and leapt since he touched it last */
static int lost;                     /* ticks for which he has been far away from it while it waits */
static int introduced;               /* has he been shown where it waits, since he came into this world? */

/* A place on the wall of that side where no door is: y or the next one above it, cells. */
static int hold_on(int right, int y){
  int wall = right ? hall.x + hall.w + 4 : hall.x - 4;
  for (int i = 0; i < 120 && !IS_FIRM(CELL_MAT(world_at(wall, y))); i++) y--;
  return y;
}

/* It keeps on going up, whatever it holds on to. */
static void face_up(struct Beast* b){
  int left = b->x >> 8 < hall.x + hall.w / 2;
  b->facing = left ? -1 : 1;
}

/* It hangs on one of the walls all of a sudden, and as if it had just come up there: its body lies along the wall below
 * its head. */
#define BODY 40                      /* cells */
static void cling(struct Beast* b){
  b->nx = b->x >> 8 < hall.x + hall.w / 2 ? 256 : -256;
  b->ny = 0;
  face_up(b);
  hero_place(&twin, b->x, b->y + (BODY << 8));
  twin.facing = b->facing;
  for (int i = BODY; i >= 0; i--) hero_follow(&twin, b->x, b->y + (i << 8), b->nx, b->ny);
}

/* Over to the opposite wall, and higher up: in an arc that ends there after LEAP_TIME, if nothing is in its way. */
static void leap_across(struct Beast* b){
  int left = b->x >> 8 < hall.x + hall.w / 2;
  int x = hall.x + (left ? hall.w - 7 : 7);
  int y = hold_on(left, num_max((b->y >> 8) - LEAP_HIGH, hall.y + 20));
  b->vx = ((x << 8) - b->x) / LEAP_TIME;
  b->vy = ((y << 8) - b->y) / LEAP_TIME - WEIGHT * LEAP_TIME / 2;
  b->x += b->nx * 3;
  b->y += b->ny * 3;
  sound_play(SFX_LEAP, 150, 330);
  puff(b->x, b->y, 5);
  beast_go(b, LEAPS);
}

/* It goes out, and will be back on the wall of that side, at that height (cells). */
static void slip(struct Beast* b, int right, int y){
  b->c = hall.x + (right ? hall.w - 7 : 7);
  b->d = hold_on(right, num_clamp(y, hall.y + 30, hall.y + hall.h - 100));
  b->home_x = b->x;
  b->home_y = b->y;
  puff(b->x, b->y, 24);
  beast_go(b, SLIPS);
}

/* He has touched it. It laughs and slips away to a place higher up on the other side; or it gives in, if that was
 * often enough. */
static void caught(struct Beast* b){
  b->b++;
  fled = 0;
  puff(b->x, b->y, 40);
  game_flash(26);
  if (b->b >= CATCHES || (b->y >> 8) < hall.y + 40){
    sound_play(SFX_CHOIR, 220, 384);
    beast_go(b, YIELDS);
    return;
  }
  /* A laugh, if that is what it is. */
  for (int i = 0; i < 3; i++) sound_play(SFX_CHIRP, 170 - i * 30, 400 + i * 70);
  slip(b, b->x >> 8 < hall.x + hall.w / 2, (b->y >> 8) - SLIP_HIGH);
}

/* Over to where he is in the hall: to the wall on the other side of it, as he saw it first. */
static void come_over(struct Beast* b){
  sound_play(SFX_CHIRP, 180, 440);
  slip(b, wick.x >> 8 < hall.x + hall.w / 2, wick.y >> 8);
}

/* It wants to be looked for, not to be lost: whoever goes past it, far above or below, has it with him again soon. */
static int is_lost(struct Beast* b){
  return in_hall(0) && !play.died && num_abs(wick.y - b->y) >> 8 > FAR_BELOW;
}

/* As long as it sits and waits and he is not near it, it comes when he calls: to the wall on his own side, a leap above
 * him. */
#define CALLED_HIGH 80               /* cells */
#define CALLED_AFTER 600             /* ticks for which it has been waiting before: whoever only comes after it is not told */
char* twin_calls(int now, int* x, int* y){
  struct Beast* b = runner ? &beasts[runner - 1] : NULL;
  if (!b || !b->kind || b->state != WAITS || b->timer < CALLED_AFTER || b->far < LOSES - 50 || !in_hall(0)) return NULL;
  *x = wick.x;
  *y = wick.y - (26 << 8);
  if (now){
    sound_play(SFX_CHIRP, 160, 330);
    sound_play(SFX_CHIRP, 200, 440);
    slip(b, wick.x >> 8 > hall.x + hall.w / 2, (wick.y >> 8) - CALLED_HIGH);
  }
  return "E  call it";
}

/* Beside it he only has to reach for it. */
static char* runner_use(struct Beast* b, int now){
  if (b->state >= SLIPS || play.ember) return NULL;
  if (now) caught(b);
  return "E";
}

/* It flees from him up the hall, but never so far that he would lose it. */
static void runner_think(struct Beast* b){
  int x = b->x >> 8;
  int near = b->far < CATCH && !play.died && !play.ember;
  b->shown = 0;
  if (b->state <= LEAPS) fled++;
  if (b->state == RUNS){
    b->a = num_toward(b->a, FASTEST, 16);
    int top = (b->y >> 8) < hall.y + 26;
    if (near) caught(b);
    else if (top || fled > TIRES || (b->far > LOSES && b->timer > 4)) beast_go(b, WAITS);
    else if (x < hall.x + 1 || x > hall.x + hall.w - 1) leap_across(b);
    else if (b->far < FEARS && b->timer > 50) leap_across(b);
    else if (!beast_crawl(b, RIDE, b->a)){
      if (b->timer > 8) leap_across(b);
      else beast_go(b, LEAPS);
    }
  } else if (b->state == LEAPS){
    if (near) caught(b);
    else if (beast_fall(b, RIDE, 1) && b->timer > 3){
      face_up(b);
      b->a = 300;
      beast_go(b, RUNS);
    } else {
      int l = num_max(num_length(b->vx, b->vy), 1);
      b->facing = b->vx > 0 ? 1 : -1;
      b->nx = b->vy * b->facing * 256 / l;
      b->ny = -b->vx * b->facing * 256 / l;
    }
  } else if (b->state == WAITS){
    /* It looks back, and calls. */
    b->a = 0;
    lost = is_lost(b) ? lost + 1 : 0;
    if (near) caught(b);
    else if (lost > COMES_AFTER) come_over(b);
    else if (fled <= TIRES && b->far < LOSES - 50 && (b->y >> 8) > hall.y + 30 && b->timer > 16) beast_go(b, RUNS);
    if (b->timer % 150 == 70 && in_hall(0)) sound_play(SFX_CHIRP, num_max(200 - b->far / 4, 60), 420 + num_random(60));
  } else if (b->state == SLIPS){
    int k = b->timer * 256 / SLIP;
    b->x = b->home_x + (b->c * 256 - b->home_x) / 256 * k;
    b->y = b->home_y + (b->d * 256 - b->home_y) / 256 * k;
    puff(b->x, b->y, 5);
    if (b->timer < SLIP) return;
    /* It has come to one of the walls, or is where it was before. */
    if (b->c != b->home_x >> 8 || b->d != b->home_y >> 8) cling(b);
    beast_go(b, WAITS);
  } else {
    /* It lies down beside him and looks at him. Then what it had is his, and without that there is nothing of it left. */
    if (b->timer > 20 && b->timer % 5 == 0) puff(b->x, b->y, 4);
    if (b->timer > YIELD){
      hue_give(HUE_POTASSIUM, b->x >> 8, b->y >> 8);
      puff(b->x, b->y, 40);
      b->kind = NULL;
      return;
    }
  }
  if (b->state == SLIPS) return;
  twin.facing = b->facing;
  hero_follow(&twin, b->x, b->y, b->nx, b->ny);
  dark_dress(&twin);
  twin.flame = 200;
  twin.hue = HUE_POTASSIUM;
  if (b->state != RUNS || b->timer < 20) dark_look(&twin, wick.x, wick.y);
  else dark_look(&twin, b->x - b->ny * b->facing * 20, b->y + b->nx * b->facing * 20);
}

/* It does not want to be hurt, only caught: struck, it goes out and comes back
 * where it was, or on the wall beside that if it was in the air. */
static int runner_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points < 2 || b->state == SLIPS || b->state == YIELDS) return 0;
  sound_play(SFX_BEAST_HURT, 90, 420);
  if (b->state == LEAPS) slip(b, b->x >> 8 > hall.x + hall.w / 2, b->y >> 8);
  else {
    b->c = b->x >> 8;
    b->d = b->y >> 8;
    b->home_x = b->x;
    b->home_y = b->y;
    puff(b->x, b->y, 20);
    beast_go(b, SLIPS);
  }
  return 0;
}

/* It carries on its back what he is after, a violet flame, and by that he sees it from afar. */
static void runner_draw(struct Beast* b){
  int pulse = b->state == WAITS ? num_sin(play.time * 14) >> 5 : 0;
  int x = b->x + b->nx * 11;
  int y = b->y + b->ny * 11;
  if (b->state != SLIPS){
    hero_draw(&twin);
    fire_lamp(twin.x, twin.y - 600, 24, HUE_DAMP, 900 + pulse);
  }
  if (b->state != YIELDS || b->timer < YIELD - 20) thing_flame(x, y - 500, 620 + (pulse >> 1), HUE_POTASSIUM, 3);
  fire_lamp(x, y - 900, 38, HUE_POTASSIUM, 1500 + pulse * 2);
}

#define LEANS (48 << 8)              /* so far the picture goes up or down to it */
#define SEEN_FOR 60                  /* ticks for which the picture is with it when it has just come */
/* Whoever has been after it for so long and has never laid a hand on it is told that it wants him to. */
#define HINT_TWIN 31
#define CHASED 2700                  /* ticks */
static int chased;

/* Whenever he comes into the hall and it is not about, it takes its place on the side where he is not. */
static void tick_chase(void){
  struct Beast* b = runner ? &beasts[runner - 1] : NULL;
  if (b && (!b->kind || !thing_same(b->kind->name, "twin"))){
    runner = 0;
    b = NULL;
  }
  if (b) draught_moves(SIGNAL_HUE + HUE_POTASSIUM, b->x >> 8, b->y >> 8);
  if (b && in_hall(0)){
    game_points(runner - 1, HUE_POTASSIUM);
    /* Both of them in one picture, as far as that goes; he must not fall out of it. */
    game_watch((hall.x + hall.w / 2) << 8, wick.y + num_clamp((b->y - wick.y) / 2, -LEANS, LEANS));
    if (b->b) damp_learnt(HINT_TWIN);
    else if (++chased == CHASED) damp_warn(HINT_TWIN);
  }
  if (b || !in_hall(20) || play.died || home_is_on()) return;
  /* It has been waiting at the foot of the hall, on the other side. */
  int left = wick.x >> 8 > hall.x + hall.w / 2;
  int x = left ? hall.x + 7 : hall.x + hall.w - 7;
  b = beast_spawn("twin", x << 8, hold_on(!left, num_min(wick.y >> 8, hall.y + hall.h - 100)) << 8);
  if (!b) return;
  runner = beast_number(b) + 1;
  fled = 0;
  cling(b);
  puff(b->x, b->y, 30);
  sound_play(SFX_CHOIR, 150, 420);
  beast_go(b, WAITS);
  lost = 0;
  /* Once is enough: whoever comes back from a lamp has the arrow, and wants to run. */
  if (!introduced && !game_near(b->x, b->y, -16)) thing_show(b->x >> 8, b->y >> 8, SEEN_FOR);
  introduced = 1;
}

/* ---- All of it ---- */

/* A new world, which has no hall of mirrors until its map says so. */
void twin_begin(void){
  hall.w = 0;
  shown = 0;
  runner = 0;
  introduced = 0;
  chased = 0;
}

/* Reads the size of that hall from its line of the map; returns 1 if that is what the thing is. */
int twin_thing(struct Thing* t, int number){
  if (!thing_same(t->kind, "mirror")) return 0;
  hall.x = t->x;
  hall.y = t->y;
  hall.w = t->value << TILE_SHIFT;
  hall.h = t->more << TILE_SHIFT;
  return 1;
}

/* After a rest nobody is in the mirror, and nobody runs. */
void twin_rest(void){
  shown = 0;
  runner = 0;
}

/* First it only does what he does, on the other side; when all other colours are back, it runs off with the last one. */
void twin_tick(void){
  if (!hall.w || hue_is_back(HUE_POTASSIUM)){
    shown = 0;
    return;
  }
  if (hues_back() < HUES - 1) tick_mirror();
  else tick_chase();
}

/* As long as he has not come into the hall it is said to be at its foot, on the middle line. */
int twin_where(int* x, int* y){
  if (!hall.w || hues_back() != HUES - 1 || hue_is_back(HUE_POTASSIUM)) return 0;
  struct Beast* b = runner ? &beasts[runner - 1] : NULL;
  *x = b ? b->x >> 8 : hall.x + hall.w / 2;
  *y = b ? b->y >> 8 : hall.y + hall.h - 100;
  return 1;
}

/* It fades in, drawn like Wick and lit by itself. */
void twin_draw(void){
  if (shown < 60) return;
  hero_draw(&twin);
  fire_lamp(twin.x, twin.y - 600, 20, HUE_DAMP, 3 * shown);
}

/* The one that runs is a creature, because it has to be hit. The hall is so high that he can lose it out of sight far above
 * him: there, too, it has to hear him call. */
void twin_init(void){
  struct Kind* k = beast_kind("twin", 9999, 2200, 0, runner_think, runner_draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_WET | KIND_DAMP | KIND_AWAKE;
  k->struck = runner_struck;
  k->use = runner_use;
}
