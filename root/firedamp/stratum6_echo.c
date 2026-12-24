/* What answers in the Salt Cathedral: Wick's reflection in the floor of the white
 * nave, which comes later and later until it is one no longer, and then goes its
 * own way; stratum6.h. Main process.
 *
 * Everything Wick does is written down, tick by tick. The echo does what is
 * written there for `late` ticks before now. In the mirror it does so upside
 * down, on the other side of the pane; at the pane's edge, where both sides meet,
 * it steps out. It treads on plates, spits what he spat and carries the light he
 * had then; a line of glints shows where it is about to go. The two must not touch,
 * but only once it has been of use to him, and only when he runs into it: while he
 * stands it keeps away. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "flame.h"
#include "sound.h"
#include "thing.h"
#include "stratum6.h"

#define C_ECHO SKIN_BEASTS           /* 16, as hero.h wants them */

#define LATE 170                     /* ticks behind him, once it is out of the mirror */
#define LATE_MIRROR 96               /* and at the far end of the mirror */
#define LEAP_TOO_FAR 48              /* cells: nobody moves that far in a tick */

#define ECHO_BLOW 8                  /* points, when they touch, */
#define TOUCHES 10                   /* which is so many cells from middle to middle, */
#define SPARES 480                   /* 1/16 points: but not to somebody who has no more flame than this */
#define BROKEN 260                   /* ticks after that for which it does not listen */
#define STANDS 6                     /* ticks without a step: he stands */
#define WAITS_AT 26                  /* cells: so close does it come to him meanwhile */
#define GRACE 40                     /* ticks: and when it goes on he can pass through it for so long */
#define NEAR 90                      /* cells at which it is heard to come */

/* What Wick did in one tick. */
struct Past {
  int x;
  int y;
  int nx;
  int ny;
  int vx;
  int vy;
  int mode;
  int facing;
  int look;
  int mouth;
  int hue;
  int flame;
  int spat;                          /* angle of a spit + 1, or 0 */
};
#define PASTS 256
static struct Past* past;            /* PASTS of them, one after the other and round again; NULL without memory */
static int at;                       /* the newest */
static int known;                    /* how many of them are of now, without a gap */
static int late;
static int spits_seen;

#define HALLS 4
/* A hall where Wick has an echo: its corners in cells, the second one just outside. */
struct Hall {
  int x0;
  int y0;
  int x1;
  int y1;
};
static struct Hall halls[HALLS];
static int hall_count;

/* The mirror: x0..x1, `high` cells above its middle and below. */
static int mirror_x0;
static int mirror_x1;
static int mirror_y;
static int mirror_high;

struct Hero echo;
int echo_state;
static int echo_time;                /* ticks in this state */
static int broken;                   /* ticks for which there is none after a touch */
static int stands;                   /* ticks for which Wick has stood */
static int waits;                    /* it does as well, close to him */
static int grace;
static int lesson;                   /* the number of its hall on the map: done as soon as it has been of use */

static unsigned char strips[512];    /* a skin for each hue */

/* Room for what Wick did, and a skin for each hue that the echo can carry. */
void echo_init(void){
  /* Dark glass, with sparks of the fire he had where Wick has his spots. The
   * numbers are those of hero.c: under 8 the skin, 100 and more fire. */
  static unsigned char skin[64] = {
    4, 3, 2, 1, 1, 2, 3, 5,
    4, 3, 2, 101, 102, 2, 3, 5,
    4, 3, 2, 102, 104, 101, 3, 5,
    4, 3, 2, 101, 102, 2, 3, 5,
    4, 3, 2, 1, 1, 2, 101, 6,
    4, 3, 1, 1, 1, 101, 103, 6,
    4, 3, 2, 1, 1, 2, 101, 6,
    4, 3, 2, 1, 1, 2, 3, 5
  };
  past = (struct Past*)plat_shared_pages(PASTS * sizeof(struct Past));
  for (int h = 0; h < HUES; h++)
    for (int i = 0; i < 64; i++) strips[h * 64 + i] = skin[i] >= 100 ? SKIN_FIRE(h, skin[i] - 100) : C_ECHO + skin[i];
}

/* The sixteen colours of its body: violet glass with a light in it, for in his light dark glass looks like one more
 * creature that is after him; and eyes that shine. */
void echo_dress(void){
  for (int i = 0; i < 8; i++) skin_tone[C_ECHO + i] = skin_mix(8 + i * 11, 8 + i * 10, 44 + i * 22, 1);
  skin_tone[C_ECHO + 8] = skin_mix(236, 240, 255, 1);
  skin_tone[C_ECHO + 9] = skin_mix(150, 160, 255, 1);
  for (int i = 0; i < 6; i++) skin_tone[C_ECHO + 10 + i] = skin_mix(50 + i * 22, 44 + i * 20, 96 + i * 24, 0);
}

/* No halls, no mirror and no echo. */
void echo_clear(void){
  hall_count = 0;
  mirror_x1 = 0;
  echo_state = ECHO_NONE;
}

/* A hall with an echo; or the mirror, of which only its place is of interest here. */
int echo_thing(struct Thing* t, int number){
  if (thing_same(t->kind, "echo")){
    if (hall_count >= HALLS) return 1;
    struct Hall* h = &halls[hall_count++];
    lesson = number;
    h->x0 = t->x;
    h->y0 = t->y;
    h->x1 = t->x + (t->value << TILE_SHIFT);
    h->y1 = t->y + (t->more << TILE_SHIFT);
    return 1;
  }
  /* The pane itself is laid by stratum6_salt.c. */
  if (thing_same(t->kind, "mirror")){
    mirror_x0 = t->x;
    mirror_x1 = t->x + (t->value << TILE_SHIFT);
    mirror_y = t->y + t->more;
    mirror_high = t->more;
  }
  return 0;
}

/* It begins to do something else. */
void echo_go(int state){
  echo_state = state;
  echo_time = 0;
}

/* What Wick did before he rested is not repeated. */
void echo_rest(void){
  known = 0;
  late = 0;
  broken = 0;
  echo_go(ECHO_NONE);
}

int echo_at(int* x, int* y){
  *x = echo.x;
  *y = echo.y;
  return echo_state != ECHO_NONE;
}

/* Is a place (1/256 cells) in front of the mirror, on either side? */
static int in_mirror(int x, int y){
  x >>= 8;
  y >>= 8;
  return mirror_x1 && x >= mirror_x0 && x < mirror_x1 && num_abs(y - mirror_y) < mirror_high;
}

/* Would it hurt to touch it? Not in a fight, where it is an ally. */
static int is_dangerous(void){
  return late > 60 && !waits && !grace && stands < STANDS && game_done(lesson) && !thing_signal(SIGNAL_FIGHT) && !play.ember && play.flame > SPARES;
}

/* What it costs to be at a place in so many ticks, because of the echo that comes by there. For test players. */
int echo_danger(int x, int y, int ticks){
  if (echo_state != ECHO_FOLLOWS || ticks > late || !is_dangerous()) return 0;
  struct Past* p = &past[(at - late + ticks) & (PASTS - 1)];
  return num_abs(p->x - x) < 3600 && num_abs(p->y - y) < 3600 && !in_mirror(p->x, p->y) ? ECHO_BLOW : 0;
}

void echo_helps(void){ if (!in_mirror(echo.x, echo.y)) game_do(lesson); }

/* Whether Wick has an echo at a place (1/256 cells). */
static int in_hall(int x, int y){
  for (int i = 0; i < hall_count; i++){
    struct Hall* h = &halls[i];
    if (x >> 8 >= h->x0 && x >> 8 < h->x1 && y >> 8 >= h->y0 && y >> 8 < h->y1) return 1;
  }
  return 0;
}

/* Add what Wick has done in this tick to what is still to be repeated. */
static void write_down(void){
  at = (at + 1) & (PASTS - 1);
  struct Past* p = &past[at];
  p->x = wick.x;
  p->y = wick.y;
  p->nx = wick.nx;
  p->ny = wick.ny;
  p->vx = wick.vx;
  p->vy = wick.vy;
  p->mode = wick.mode;
  p->facing = wick.facing;
  p->look = wick.look;
  p->mouth = wick.mouth;
  p->hue = saved.hue;
  p->flame = wick.flame;
  p->spat = play.spits != spits_seen ? (wick.aim & 1023) + 1 : 0;
  spits_seen = play.spits;
  if (known < PASTS - 1) known++;
}

/* Glints where it comes out of nothing or goes back to it. */
static void shimmer(int count){
  for (int i = 0; i < count; i++){
    int x;
    int y;
    int nx;
    int ny;
    hero_spine(&echo, num_random(30), &x, &y, &nx, &ny);
    spark_add(SPARK_GLINT, x + num_spread(900), y + num_spread(900), num_spread(90), num_spread(90) - 40, 20 + num_random(30), fire_tone(num_random(3) ? HUE_SULPHUR : HUE_MAGNESIUM, 4 + num_random(3)), 1 + SPARK_ADD);
  }
}

void echo_appear(int x, int y){
  hero_place(&echo, x, y);
  echo.strips = strips;
  echo.body = C_ECHO;
  echo.fire = SKIN_FIRE(saved.hue, 0);
  echo.flame = 200;
  echo.hue = saved.hue;
  shimmer(24);
}

void echo_vanish(void){
  if (echo_state != ECHO_NONE) shimmer(60);
  echo_go(ECHO_NONE);
}

/* It burns in this hue from now on, and is painted in its colours. */
void echo_wear(int hue){
  echo.hue = hue;
  echo.fire = SKIN_FIRE(hue, 0);
  echo.strips = strips + hue * 64;
}

/* How late it should be, seen from where Wick is: in the mirror it begins with
 * him, and falls behind the further he goes. */
static int late_goal(void){
  if (!in_mirror(wick.x, wick.y)) return LATE;
  int gone = mirror_x1 - (wick.x >> 8);
  int all = mirror_x1 - mirror_x0;
  return num_clamp((gone * 4 - all) * LATE_MIRROR / (all * 3), 0, LATE_MIRROR);
}

/* The distance between Wick and a place (1/256 cells), in cells. */
static int away(int x, int y){
  return num_length(num_clamp(x - wick.x, -90000, 90000), num_clamp(y - wick.y, -90000, 90000)) >> 8;
}

/* They have touched: one blow, and it is gone in splinters for a good while. */
static void burst(void){
  if (!flame_hurt(ECHO_BLOW, echo.x, echo.y)) return;
  game_flash(70);
  foes_shatter(echo.x, echo.y, 30, 900, 1);
  spark_fire(SPARK_GLINT, echo.x, echo.y, 40, 900, 0, 0, echo.hue);
  sound_play(SFX_GLASS, 240, 330);
  sound_play(SFX_CHOIR, 230, 150);
  echo_vanish();
  known = 0;
  broken = BROKEN;
}

/* One tick of repeating: it appears when Wick comes into one of its halls, and is gone
 * when he leaves. Once it is out of the mirror it spits when he did. */
static void follow(void){
  int answers = organ_echo_free() ? in_mirror(wick.x, wick.y) : in_hall(wick.x, wick.y);
  int inside = past && answers && !play.died && !play.held;
  if (broken) broken--;
  if (!inside || broken){
    if (known) echo_vanish();
    known = 0;
    return;
  }
  stands++;
  if (known){
    struct Past* p = &past[at];
    if (num_abs(p->x - wick.x) + num_abs(p->y - wick.y) > 64) stands = 0;
    if (num_abs(p->x - wick.x) > LEAP_TOO_FAR << 8 || num_abs(p->y - wick.y) > LEAP_TOO_FAR << 8){
      echo_vanish();
      known = 0;
    }
  }
  if (!known) late = in_mirror(wick.x, wick.y) ? 0 : LATE;
  /* While he stands it waits beside him, on something firm; what he does meanwhile is still written down, as
   * long as there is room for it. */
  struct Past* p = &past[at - late & PASTS - 1];
  waits = known > late && echo_state == ECHO_FOLLOWS && stands >= STANDS && p->mode == HERO_HOLDS && !in_mirror(p->x, p->y) && away(p->x, p->y) < WAITS_AT;
  if (waits) grace = GRACE;
  else if (grace) grace--;
  if (!waits || late < PASTS - 2) write_down();
  /* It falls behind by walking slower, and catches up by hurrying. */
  int goal = late_goal();
  if (waits) late = num_min(late + 1, PASTS - 2);
  else if (goal > late && echo_time % 3 == 0) late++;
  else if (goal < late && echo_time % 4 == 0) late--;
  echo_time++;
  if (known <= late) return;
  p = &past[at - late & PASTS - 1];
  int y = p->y;
  int turned = in_mirror(p->x, p->y);
  if (turned) y = (mirror_y << 9) - y;
  int there = echo_state == ECHO_FOLLOWS && num_abs(echo.x - p->x) < LEAP_TOO_FAR << 8 && num_abs(echo.y - y) < LEAP_TOO_FAR << 8;
  if (!there){
    echo_appear(p->x, y);
    if (!turned) sound_play(SFX_CHOIR, 120, 170);
    echo_state = ECHO_FOLLOWS;
  }
  echo_wear(p->hue);
  echo.mode = p->mode;
  echo.mouth = p->mouth;
  echo.flame = num_max(p->flame, 60);
  echo.vx = waits ? 0 : p->vx;
  echo.vy = waits ? 0 : turned ? -p->vy : p->vy;
  echo.facing = turned ? -p->facing : p->facing;
  echo.look = turned ? -p->look & 1023 : p->look;
  if (waits) echo.look = num_angle(num_clamp(wick.x - echo.x, -9000, 9000), num_clamp(wick.y - echo.y, -9000, 9000));
  hero_follow(&echo, p->x, y, p->nx, turned ? -p->ny : p->ny);
  if (turned || waits) return;
  if (p->spat){
    int mx;
    int my;
    echo.aim_time = 0;
    hero_mouth(&echo, &mx, &my);
    flame_shoot(p->hue, mx, my, p->spat - 1, 0, 0, flame_power(p->hue) * 3 / 4, 0);
    sound_play(SFX_SPIT + p->hue, 110, 170);
  }
  if (!is_dangerous()) return;
  int far = away(echo.x, echo.y);
  if (far < TOUCHES) burst();
  else if (far < NEAR && echo_time % 44 == 0) sound_play(SFX_CHOIR, 150 - far, 200);
}

/* From ECHO_ACTS on somebody else moves it (stratum6_organ.c). */
void echo_tick(void){
  if (echo_state <= ECHO_FOLLOWS) follow();
  else echo_time++;
}

/* Glints along the way that it is about to go, which run ahead of it, and a star in the hue of his fire wherever
 * Wick has spat. */
static void draw_way(void){
  int x = 0;
  int y = 0;
  for (int k = 4; k < late; k += 3){
    struct Past* p = &past[at - k & PASTS - 1];
    if (k >= known || in_mirror(p->x, p->y)) return;
    if (p->spat) scene_speck(p->x, p->y - 1200, 259, fire_tone(p->hue, 5));
    if (num_abs(p->x - x) + num_abs(p->y - y) < 900) continue;
    x = p->x;
    y = p->y;
    int runs = (k + play.time) % 36 < 12;
    scene_speck(x, y, runs ? 258 : 257, fire_tone(HUE_SULPHUR, runs ? 4 : 2));
  }
}

/* Wick's body in its own colours, with the light it carries. */
void echo_draw(void){
  if (echo_state == ECHO_NONE) return;
  if (echo_state == ECHO_FOLLOWS && !thing_signal(SIGNAL_FIGHT)) draw_way();
  if (!game_near(echo.x, echo.y, 60)) return;
  hero_draw(&echo);
  fire_lamp(echo.x + echo.nx * 3, echo.y + echo.ny * 3, 24, echo.hue, 640 + (num_sin(play.time * 21) >> 6));
  /* On ways of its own the old light is about it, so that it is not taken for something that belongs to the hall. */
  if (echo_state == ECHO_ACTS) fire_lamp(echo.x, echo.y - 2000, 40, HUE_SULPHUR, 1100 + (num_sin(play.time * 13) >> 4));
  if (late > 40 || echo_state > ECHO_FOLLOWS){
    /* It leaves something behind that is neither smoke nor light. */
    int x;
    int y;
    int nx;
    int ny;
    hero_spine(&echo, 8 + num_random(22), &x, &y, &nx, &ny);
    if (play.time % 3 == 0) spark_add(SPARK_FLAKE, x, y, num_spread(50), -30 - num_random(50), 40, skin_mix(60, 50, 130, 0), 1);
  }
}
