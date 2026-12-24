/* What the Damp remembers of those Wick has met on his way down: a train, wings,
 * an eel, a giant's hands, a claw, a face that sings. Each comes for some
 * seconds, put together from the same drops (stratum7_drops.c) and whatever
 * parts are at hand, and falls apart when it has taken enough or when it has
 * had its turn. See stratum7_last.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "flame.h"
#include "mote.h"
#include "game.h"
#include "sound.h"
#include "stratum7_last.h"

#define TRAIN 0
#define WINGS 1
#define EEL 2
#define HANDS 3
#define CLAW 4
#define FACE 5
#define ALL 6
/* Percent of its whole life that each of them is worth: all together as much as this
 * part of the fight. */
#define SHARE 7

/* The shape it is trying on now, and how far it has got with it. */
struct Form {
  int kind;
  int time;                          /* ticks since it began to come together */
  int x;                             /* its place, 1/256 cells */
  int y;
  int vx;
  int vy;
  int way;                           /* -1 left, 1 right */
  int step;                          /* what it is doing, */
  int since;                         /* for how many ticks, */
  int count;                         /* and how often it has */
  int until;                         /* what is left of its life when this shape has taken enough */
  int apart;                         /* ticks since it began to fall apart, 0 while it holds */
};
static struct Form form;
#define HINT_FORMS 30
static int broken;                   /* he has made one of them fall apart, and needs no words about that any more */

static int part_shape_mask;
static int part_shape_hand;
static int part_reach_hand;
static int part_reach_fist;
static int part_calm;
static int part_glad;
static int part_lost;
static int part_eye;
static int part_tooth;

/* On to the next thing that this shape does. */
static void step(int what){
  form.step = what;
  form.since = 0;
}

/* Where drop i belongs: cells from the shape's place, and its radius in quarters of
 * a cell. */
static void want(int i, int x, int y, int r){
  struct Drop* d = &drops[i];
  d->to_x = form.x + x * 256;
  d->to_y = form.y + y * 256;
  d->to_r = r * 64;
}

/* It hurts him wherever he touches it. */
static void hurts(int points){
  int k = drops_touch(wick.x, wick.y, 500);
  if (k) flame_hurt(points, drops[k - 1].x, drops[k - 1].y);
}

/* A bolt of cold that falls or flies. */
static struct Spit* bolt(int x, int y, int vx, int vy, int power, int life){
  struct Spit* s = spit_add(SPIT_THEIRS, FLY_STRAIGHT, HUE_DAMP, x, y, vx, vy, power, life);
  s->colour = SKIN_FIRE(HUE_DAMP, 6);
  s->size = 520;
  s->glow = 7;
  return s;
}

/* ---- The train ----
 *
 * It comes along rails of light from one end of the hall to the other, three
 * times. Nobody can stand in its way; above it there are ledges. */

#define TRAIN_LONG 166               /* cells */
#define TRAIN_COMES 96               /* ticks from the first light to the first wheel, */
#define TRAIN_AGAIN 50               /* and when it turns round */
#define TRAIN_WHISTLE 46             /* so many ticks before it comes it whistles, and its light can be seen */
#define TRAIN_FAST 2250
#define TRAIN_TIMES 3

#define BOILS 40                     /* ticks for which it is only a heap where his reflection stood, before it thinks of
                                      * a train and flows off to where that comes from */
static int heap_x;                   /* 1/256 cells */

/* It has given up his shape, and swells and bubbles on the glass, more and more of it. */
static void boil(void){
  int grown = 90 + form.time * 6;
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    int aside = i * 37 % DROPS - DROPS / 2;
    int high = (DROPS / 2 - num_abs(aside)) * (i % 5 + 1) * 40;
    d->to_x = heap_x + aside * grown;
    d->to_y = (last.floor << 8) - 300 - high * grown / 256 - num_max(num_sin(form.time * 46 + i * 310), 0) / 3;
    d->to_r = 500 + (i * 53 & 511) + form.time * 24;
  }
}

/* Eyes open all over it, of all sizes, and one after the other they blink. */
static void draw_heap(void){
  int open = num_clamp(form.time * 14 - 110, 0, 256);
  skin_open();
  for (int i = 0; i < 10; i++){
    struct Drop* d = &drops[i * 5 + 3];
    int wide = (330 + (i * 171 & 255)) * open >> 8;
    if ((form.time + i * 17) % 29 < 4) continue;
    skin_layer = 1;
    skin_ball(d->x, d->y, wide, SKIN_FIRE(HUE_DAMP, 6));
    skin_layer = 2;
    skin_ball(d->x + (wick.x > d->x ? 90 : -90), d->y + 40, wide * 2 / 5, C_INK);
  }
  skin_close(0);
  fire_lamp(heap_x, (last.floor << 8) - 9000, 36, HUE_DAMP, open * 4);
}

/* Boiler, cab, chimney and wheels, a coach behind them, and smoke: all of it hangs behind form.x, which is its
 * front. */
static void train_goals(void){
  int w = form.way;
  int rock = form.step ? num_sin(form.time * 50) >> 11 : 0;
  for (int i = 0; i < 14; i++) want(i, -w * (8 + (i >> 1) * 8), rock - (i & 1 ? 18 : 31), 43);
  for (int i = 0; i < 6; i++) want(14 + i, -w * (66 + (i >> 1) * 8), rock - (i & 1 ? 20 : 38), 41);
  for (int i = 0; i < 3; i++) want(20 + i, -w * 16, rock - (46 + i * 7), i == 2 ? 35 : 22);
  for (int i = 0; i < 6; i++) want(23 + i, -w * (8 + i * 13), -8 - (num_sin(form.time * 40 + i * 300) >> 11), 30 + (i & 1) * 6);
  for (int i = 0; i < 5; i++) want(29 + i, -w * (10 + i * 15), -13, 24);
  for (int i = 0; i < 14; i++) want(34 + i, -w * (98 + (i >> 1) * 9), rock - (i & 1 ? 17 : 33), 40);
  for (int i = 0; i < 4; i++) want(48 + i, -w * (100 + i * 17), -7, 26);
  for (int i = 0; i < 4; i++) want(52 + i, -w * (26 + i * 21), -(68 + i * 6) - (num_sin(form.time * 9 + i * 200) >> 10), 26 + i * 7);
}

/* Ticks from when it sets out for one end of the hall until it comes from there. */
static int train_comes(void){ return form.count ? TRAIN_AGAIN : TRAIN_COMES; }

/* The ground trembles, it whistles, and it runs through the whole hall; then once more from the other side. */
static void train_act(void){
  int comes = train_comes();
  form.y = last.floor << 8;
  if (form.step == 0){
    form.vx = 0;
    form.x = (form.way > 0 ? last.x0 - 14 : last.x1 + 14) << 8;
    if (form.since == comes - TRAIN_WHISTLE) sound_play(SFX_WHISTLE, 230, 200);
    if (form.since % 10 == 0) game_shake(120 + form.since * 5);
    sound_loop(LOOP_ENGINE, num_min(form.since * 4, 230));
    if (form.since < comes) return;
    hall_jumps(1400);
    step(1);
    return;
  }
  form.vx = form.way * (TRAIN_FAST + form.count * 160);
  form.x += form.vx;
  game_shake(500);
  sound_loop(LOOP_ENGINE, 256);
  if (form.since % 7 == 0) sound_play(SFX_CLANG, 120, 130);
  hurts(16);
  for (int i = 0; i < 2; i++) spark_add(SPARK_GLINT, form.x - form.way * num_random(TRAIN_LONG << 8), (last.floor << 8) - num_random(700), -form.vx / 5, -num_random(300), 18, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
  if (form.way > 0 ? form.x >> 8 < last.x1 + TRAIN_LONG : form.x >> 8 > last.x0 - TRAIN_LONG) return;
  form.way = -form.way;
  form.count++;
  step(0);
}

/* What its lamp at (x, y), cells, throws ahead: five rays of dust. part: 0 .. 256. */
static void train_rays(int x, int y, int part){
  for (int ray = -2; ray <= 2; ray++) for (int k = 6; k < 90; k += 3){
    int at = (k * 7 + form.time * 5 + ray * 31) % 3;
    int bx = x + form.way * (k + at);
    int by = y + ray * k / 7;
    if (by < last.floor && game_near(bx << 8, by << 8, 0)) dark_dot(bx, by, shade_dimmed(fire_tone(HUE_DAMP, 6), 18 + k / 2 + (256 - part >> 2)));
  }
}

/* The hall is wide, and it is fast: as long as it is still outside of the picture its light shines in from the side
 * from which it comes. */
static void train_shines(void){
  int part = form.step ? 256 : num_clamp((form.since - train_comes() + TRAIN_WHISTLE) * 7, 0, 256);
  int edge = num_clamp(scene->view.x + (form.way > 0 ? 0 : SCREEN_W), last.x0, last.x1);
  if (!part || (edge - (form.x >> 8)) * form.way < 0) return;
  int y = last.floor - 30;
  train_rays(edge - form.way * 8, y, part);
  fire_lamp(edge + form.way * 4 << 8, y << 8, 40, HUE_DAMP, part * 5);
}

/* The rails, those who sit in the coach, the spokes, and the mask that is its front. */
static void train_draw(void){
  /* Two rails of light, brighter towards where it will come from. */
  int far = form.way > 0 ? last.x0 : last.x1;
  int bright = form.step ? 256 : num_min(form.since * 5, 256);
  for (int x = last.x0 + (form.time * form.way & 7); x < last.x1; x += 8){
    if (!game_near(x << 8, last.floor << 8, 0)) continue;
    int faint = 10 + num_abs(x - far) / 12 + (256 - bright) / 5;
    unsigned tone = shade_dimmed(fire_tone(HUE_DAMP, 7), faint);
    for (int k = 0; k < 4; k++) dark_dot(x + k, last.floor - 1, tone);
    dark_dot(x, last.floor + 3, shade_dimmed(tone, 10));
  }
  train_shines();
  int x = form.x + form.way * 700;
  int y = form.y - (27 << 8);
  if (!form.count && form.time < BOILS){
    draw_heap();
    return;
  }
  if (form.step == 0 && form.since < 20) return;
  skin_open();
  /* Windows in the coach; somebody sits at each of them, and has left his hat on. */
  for (int i = 0; i < 4; i++){
    int wx = form.x - form.way * (100 + i * 17 << 8);
    int wy = form.y - (30 << 8) + (form.step ? num_sin(form.time * 50 + i * 300) >> 5 : 0);
    skin_layer = 1;
    skin_limb(wx - 600, wy - 500, 1150, wx + 600, wy - 500, 1150, SKIN_FIRE(HUE_DAMP, 3));
    skin_limb(wx - 600, wy + 500, 1150, wx + 600, wy + 500, 1150, SKIN_FIRE(HUE_DAMP, 3));
    if (i == 2) continue;
    skin_layer = 2;
    skin_ball(wx, wy + 500, 620, C_INK);
    skin_limb(wx - 900, wy + 1500, 700, wx + 900, wy + 1500, 700, C_INK);
    skin_limb(wx - 850, wy - 100, 200, wx + 850, wy - 100, 200, C_INK);
    skin_limb(wx, wy - 300, 480, wx, wy - 900, 520, C_INK);
  }
  /* Spokes. */
  for (int i = 0; i < 10; i++){
    struct Drop* d = &drops[i < 6 ? 23 + i : 42 + i];
    int a = -form.way * form.time * 46 + i * 90;
    skin_layer = 1;
    skin_limb(d->x + (num_cos(a) * 3 >> 3), d->y + (num_sin(a) * 3 >> 3), 200, d->x - (num_cos(a) * 3 >> 3), d->y - (num_sin(a) * 3 >> 3), 200, SKIN_FIRE(HUE_DAMP, 3));
  }
  skin_layer = 3;
  skin_part(part_shape_mask, x, y, form.way * 40 + num_spread(form.step ? 8 : 2), form.way > 0, 220, 200);
  /* The round eye is its lamp. */
  int lx = x + form.way * 2300;
  skin_layer = 4;
  skin_ball(lx, y - 900, 1700, SKIN_FIRE(HUE_DAMP, 6));
  skin_layer = 5;
  skin_ball(lx, y - 900, 1000, SKIN_FIRE(HUE_DAMP, 7));
  skin_close(0);
  train_rays(lx >> 8, y - 900 >> 8, 256);
  fire_lamp(x + form.way * 5000, y, 38, HUE_DAMP, 600 + bright * 6);
  fire_lamp(x + form.way * (90 << 8), y, 30, HUE_DAMP, bright * 3);
}

/* ---- The wings ----
 *
 * They hang in the middle of the hall. With every beat the air carries him off, and
 * what falls from them falls slowly. Then they fold, and come down where he is,
 * or, rather, where something of his burns. */

#define BEAT 76                      /* ticks */
#define WINGS_HIGH 108               /* cells above the floor */
#define FOLDS 38
#define SWOOPS 54
#define FEEDS 110
static int flap;                     /* angle of the wings, upwards */
static int prey_x;                   /* 1/256 cells: where it comes down */
static int prey_y;
static int from_x;
static int from_y;
static int feeds_on;                 /* a light, or 0 */
/* A wing is a fan of 20 drops in five rows, 2 .. 6 of them; these are how far out
 * each is, cells, and where between the front edge (0) and the rear one (256). */
static short fan_far[20] = {20, 20, 38, 38, 38, 57, 57, 57, 57, 78, 78, 76, 72, 66, 99, 101, 97, 90, 80, 70};
static short fan_at[20] = {60, 200, 30, 128, 226, 14, 90, 166, 242, 4, 66, 128, 190, 250, 0, 51, 102, 153, 204, 252};

/* Two fans of drops that turn around the shoulders with flap, a body between them, and two feelers. */
static void wings_goals(void){
  for (int i = 0; i < 40; i++){
    int side = i < 20 ? -1 : 1;
    int k = i % 20;
    int at = fan_at[k];
    int a = 110 - at * 5 / 4 + flap * (320 - at) / 256;
    want(i, side * (5 + (num_cos(a) * fan_far[k] >> 12)), -8 - (num_sin(a) * fan_far[k] >> 12), k < 14 ? 54 : 46 - (k - 14) * 2);
  }
  for (int i = 0; i < 10; i++) want(40 + i, num_sin(form.time * 11 + i * 60) >> 11, -16 + i * 5, 38 - i * 3);
  for (int i = 0; i < 6; i++) want(50 + i, (i < 3 ? -1 : 1) * (5 + i % 3 * 6), -30 - i % 3 * 8, 11 - i % 3 * 2);
}

/* Two beats that blow him away, then a swoop: at a light if one burns down there, and it stays there and drinks, or
 * else at him. */
static void wings_act(void){
  int middle = num_clamp(wick.x, last.x0 + 120 << 8, last.x1 - 120 << 8);
  int beat = form.since % BEAT;
  if (form.step == 0){
    /* Up on the first half of a beat, down on the second. */
    flap = num_cos(beat * TURN / BEAT) * 150 >> 12;
    form.vx = num_clamp((middle - form.x) / 40, -300, 300);
    form.x += form.vx;
    int y = (last.floor - WINGS_HIGH << 8) - flap * 14;
    form.vy = (y - form.y) / 10;
    form.y += form.vy;
    if (beat == BEAT / 4) sound_play(SFX_FLUTTER, 230, 130);
    if (beat > BEAT / 4 && beat < BEAT / 4 + 16 && !play.died){
      int push = wick.x > form.x ? 1 : -1;
      sound_loop(LOOP_WIND, 256);
      if (wick.mode == HERO_FLIES) wick.vx = num_clamp(wick.vx + push * 90, -1200, 1200);
      else if (wick.mode == HERO_HOLDS && wick.ny < -150) wick.run = num_clamp(wick.run + push * 150, -900, 900);
      for (int i = 0; i < 3; i++) spark_add(SPARK_DUST, form.x + push * num_random(20000), (last.floor << 8) - num_random(24000), push * 1100, 60, 26, skin_mix(60, 80, 96, 0), 1);
    }
    if (beat == BEAT / 2 - 4){
      /* Scales, side by side, with gaps to stand in. */
      int off = num_random(30 << 8);
      for (int i = -3; i <= 3; i++){
        if (i == 0) continue;
        struct Spit* s = bolt(form.x + i * (33 << 8) + off - (15 << 8), form.y + 2000, i * 26, 380 + num_random(90), 8, 420);
        s->size = 640;
      }
    }
    if (form.since == BEAT * 2){
      int hue;
      feeds_on = light_near(form.x, last.floor << 8, 300);
      if (!feeds_on || !light_where(feeds_on, &prey_x, &prey_y, &hue)) feeds_on = 0;
      sound_play(SFX_WARN, 240, 240);
      sound_play(SFX_CROAK, 200, 420);
      step(1);
    }
  } else if (form.step == 1){
    flap = num_toward(flap, 200, 12);
    form.vx = 0;
    form.vy = -110;
    form.y += form.vy;
    if (!feeds_on && form.since < FOLDS - 12){
      prey_x = wick.x;
      prey_y = wick.y;
    }
    if (form.since < FOLDS) return;
    from_x = form.x;
    from_y = form.y;
    sound_play(SFX_WHOOSH, 240, 160);
    step(2);
  } else if (form.step == 2){
    /* Down to there, and up again on the other side. */
    int t = form.since;
    flap = 200 - num_sin(t * TURN / 2 / SWOOPS) * 230 / 4096;
    int to_x = num_clamp(prey_x * 2 - from_x, last.x0 + 70 << 8, last.x1 - 70 << 8);
    int low = num_min(prey_y - 2200, last.floor - 26 << 8);
    int x = t * 2 < SWOOPS ? from_x + (prey_x - from_x) / SWOOPS * 2 * t : prey_x + (to_x - prey_x) / SWOOPS * (2 * t - SWOOPS);
    int y = from_y + (low - from_y >> 8) * (num_sin(t * TURN / 2 / SWOOPS) >> 4);
    form.vx = num_clamp(x - form.x, -3000, 3000);
    form.vy = num_clamp(y - form.y, -3000, 3000);
    form.x = x;
    form.y = y;
    hurts(14);
    if (feeds_on && t * 2 >= SWOOPS) step(3);
    else if (t >= SWOOPS) step(0);
  } else {
    /* As long as it feeds, it sees nothing else. */
    int hue;
    flap = 60 + (num_sin(form.time * 30) >> 6);
    form.vx = 0;
    form.vy = 0;
    if (!feeds_on || !light_where(feeds_on, &prey_x, &prey_y, &hue) || form.since > FEEDS){
      step(0);
      return;
    }
    light_drink(feeds_on, 2);
    if (form.since % 20 == 0) sound_play(SFX_SLURP, 160, 220);
    if (form.since % 3 == 0) spark_add(SPARK_GLINT, prey_x + num_spread(2600), prey_y + num_spread(2600), (form.x - prey_x) / 16, (form.y - prey_y) / 16, 14, fire_tone(hue, 5), 2 + SPARK_ADD);
  }
}

/* What is more than drops: the eyes on the wings, which grow when it has chosen its prey, and the face. */
static void wings_draw(void){
  int stare = form.step == 1 || form.step == 2;
  skin_open();
  /* Eyes on the wings that look at him. */
  for (int i = 0; i < 4; i++){
    struct Drop* d = &drops[i < 2 ? i * 20 + 10 : (i - 2) * 20 + 7];
    int size = (i < 2 ? 270 : 170) + (stare ? 60 : 0);
    int dx = num_clamp(wick.x - d->x >> 7, -100, 100);
    if (d->r > 500) skin_part(part_eye, d->x + dx, d->y, i & 1 ? 40 : TURN - 40, 0, size, stare ? size : size * (150 + (num_sin(form.time * 9) >> 6)) / 256);
  }
  skin_layer = 2;
  skin_part(form.step == 3 ? part_glad : part_calm, form.x, form.y - (14 << 8), num_sin(form.time * 8) >> 6, 0, 290, 290);
  skin_close(0);
  fire_lamp(form.x, form.y, 34, HUE_DAMP, stare ? 1600 : 1100);
}

/* ---- The eel ----
 *
 * A flood of gloom rises up to stepping stones, and it leaps out of that and back.
 * It boils where it is going to come out, which is right below him; behind that
 * place nothing can happen to him. */

#define EEL_STEP 8                   /* cells from one drop to the next */
#define EEL_LINKS 44
#define EEL_WARNS 52                 /* ticks */
#define EEL_LOCKS 26                 /* before that it still follows him */
#define EEL_FAST 7                   /* cells a tick */
#define EEL_TIMES 4
#define EEL_TIDE 26                  /* cells of gloom */
#define ARCH_WIDE 190
#define ARCH_HIGH 152
#define ARCH_LONG 390                /* cells along it from the surface to the surface */
static int arch_from;                /* cells: where it comes out */
static int arch_to;
static int eel_head;                 /* cells along its way */

/* A place on the arch, cells along; returns 0 where it is below the surface. */
static int on_arch(int along, int* x, int* y){
  int k = along * 256 / ARCH_LONG;
  *x = (arch_from << 8) + (arch_to - arch_from) * k;
  *y = (last.floor << 8) - (k * (256 - k) >> 6) * ARCH_HIGH;
  if (k >= 0 && k <= 256) return 1;
  *y = last.floor + 20 << 8;
  return 0;
}

/* The body follows its head along the arch, link by link. What of it is below the surface has no size. */
static void eel_goals(void){
  int x;
  int y;
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    int fin = i >= EEL_LINKS;
    int link = fin ? (i - EEL_LINKS) * 3 + 4 : i;
    int out = on_arch(eel_head - link * EEL_STEP, &x, &y);
    if (fin){
      /* Fins along its back, on the outer side of the arch. */
      int mid = arch_from + arch_to << 7;
      int dx = x - mid >> 6;
      int dy = y - (last.floor << 8) >> 6;
      int l = num_length(dx, dy) + 1;
      x += dx * 11 * 256 / l;
      y += dy * 11 * 256 / l;
    }
    d->to_x = x;
    d->to_y = y;
    d->to_r = !out || form.step != 1 ? 0 : fin ? 900 : link < 3 ? 2500 : 2500 - link * 38;
    if (form.step == 1){
      d->x = x;
      d->y = y;
      if (!out) d->r = 0;
      else if (d->r < 600) d->r = 600;
    }
  }
}

/* It boils where it will come out, first below him and then where he was; then all of it goes along the arch, and
 * the stones beside both ends of that break. */
static void eel_act(void){
  form.vx = 0;
  form.vy = 0;
  form.x = wick.x;
  form.y = last.floor << 8;
  sound_loop(LOOP_WATER, 200);
  if (form.step == 0){
    if (form.since < EEL_LOCKS){
      arch_from = num_clamp(wick.x >> 8, last.x0 + 16, last.x1 - 16);
      arch_to = arch_from + (arch_from > last.middle ? -ARCH_WIDE : ARCH_WIDE);
      eel_head = 0;
    }
    if (form.since == 6) sound_play(SFX_WARN, 220, 180);
    if (form.since % 6 == 0) hall_ring((arch_from << 8) + num_spread(1500), 120 + form.since * 3);
    if (form.since > EEL_LOCKS && form.since % 9 == 0) hall_ring((arch_to << 8) + num_spread(1200), 60);
    for (int i = 0; i < 2 + (form.since > EEL_LOCKS); i++) spark_add(SPARK_GLINT, (arch_from << 8) + num_spread(3600), (last.floor - EEL_TIDE << 8) + num_random(3000), num_spread(80), -100 - num_random(260 + form.since * 6), 22, fire_tone(HUE_DAMP, 5), 1 + (i & 1) + SPARK_ADD);
    if (form.since < EEL_WARNS) return;
    sound_play(SFX_ROAR, 230, 200);
    sound_play(SFX_SPLASH, 240, 160);
    game_shake(1100);
    drops_bleed(arch_from << 8, last.floor - 10 << 8, 24, 1300);
    rooms_break(arch_from + (arch_to > arch_from ? 14 : -14), 22);
    step(1);
    return;
  }
  eel_head += EEL_FAST;
  hurts(13);
  if (num_abs(eel_head - ARCH_LONG) < 4){
    sound_play(SFX_SPLASH, 230, 180);
    drops_bleed(arch_to << 8, last.floor - 10 << 8, 20, 1100);
    hall_ring(arch_to << 8, 256);
    rooms_break(arch_to - (arch_to > arch_from ? 14 : -14), 22);
  }
  if (eel_head > ARCH_LONG + EEL_LINKS * EEL_STEP){
    form.count++;
    step(0);
  }
}

/* The glow before it comes; then the spots on its side, and the head with its teeth, turned the way it flies. */
static void eel_draw(void){
  int x;
  int y;
  int nx;
  int ny;
  if (form.step == 0){
    fire_lamp(arch_from << 8, last.floor - EEL_TIDE << 8, 20, HUE_DAMP, 300 + form.since * 26);
    return;
  }
  /* Cold spots down its side. */
  skin_open();
  for (int i = 4; i < EEL_LINKS - 4; i += 3) if (drops[i].r > 700) skin_ball(drops[i].x, drops[i].y, 420, SKIN_FIRE(HUE_DAMP, 4 + (i + form.time / 6) % 3));
  skin_close(0);
  for (int i = 8; i < EEL_LINKS; i += 14) if (drops[i].r > 700) fire_lamp(drops[i].x, drops[i].y, 16, HUE_DAMP, 600);
  if (!on_arch(eel_head + 4, &x, &y)) return;
  on_arch(eel_head + 10, &nx, &ny);
  int a = num_angle(nx - x, ny - y);
  int left = nx < x;
  skin_open();
  for (int k = -1; k <= 1; k++) skin_part(part_tooth, x + (num_cos(a) >> 4) * 14, y + (num_sin(a) >> 4) * 14 + k * 1500, a - 256 + k * 60, k < 0, 220, 220);
  skin_layer = 2;
  skin_part(part_lost, x, y, left ? a - TURN / 2 + 60 : a - 60, left, 330, 330);
  skin_close(0);
  fire_lamp(x, y, 30, HUE_DAMP, 1500);
}

/* ---- The hands ----
 *
 * One after the other they come down from the ceiling. What they strike runs along
 * the floor in waves, and for a moment they lie there. */

#define HAND_HOVERS 0
#define HAND_AIMS 1
#define HAND_FALLS 2
#define HAND_LIES 3
#define HAND_RISES 4
#define HAND_HIGH 126                /* cells above the floor */
#define HAND_LOW 30                  /* and when it lies there */
#define HAND_AIM 56                  /* ticks */
#define HAND_LOCKS 20                /* so many before it falls it no longer follows him */
#define HAND_LIE 60
#define HAND_WIDE 46                 /* cells to each side of its middle */
#define HAND_TIMES 6
#define BROW 148                     /* cells above the floor */

/* One of its two hands. */
struct Hand {
  int x;                             /* its middle */
  int y;
  int state;
  int since;
};
static struct Hand hands[2];

/* How flat it lies: 0 with the fingers down .. 256 on the floor. */
static int hand_flat(struct Hand* a){
  if (a->state == HAND_LIES) return 256;
  if (a->state == HAND_FALLS) return num_min(a->since * 40, 256);
  if (a->state == HAND_RISES) return num_max(256 - a->since * 9, 0);
  return 0;
}

/* Its wrist: above its middle, or beside it. */
static void hand_wrist(struct Hand* a, int h, int* x, int* y){
  int flat = hand_flat(a);
  *x = a->x + (h ? 1 : -1) * flat * 50;
  *y = a->y - (256 - flat) * 50;
}

/* Two arms from shoulders outside of the picture to the wrists, and the brow between them. */
static void hands_goals(void){
  for (int h = 0; h < 2; h++){
    int x;
    int y;
    hand_wrist(&hands[h], h, &x, &y);
    int root = x + (h ? 40 << 8 : -(40 << 8));
    int from = last.floor - BROW - 40 << 8;
    for (int i = 0; i < 21; i++){
      struct Drop* d = &drops[h * 21 + i];
      int k = i * 256 / 20;
      int bow = k * (256 - k) >> 8;                         /* 0 .. 64 .. 0 */
      d->to_x = root + (x - root >> 8) * k + (h ? 1 : -1) * bow * 80;
      d->to_y = from + (y - from >> 8) * k - bow * 30;
      d->to_r = 3300 - i * 62;
    }
  }
  /* A brow in the dark above. */
  for (int i = 0; i < 14; i++){
    int k = i - 7;
    int out = k < 0 ? -k : k + 1;
    drops[42 + i].to_x = form.x + k * (10 << 8) + 1280;
    drops[42 + i].to_y = (last.floor - BROW << 8) - (out == 1 ? 0 : out * 900) + (num_sin(form.time * 7 + i * 100) >> 4);
    drops[42 + i].to_r = 3200 - out * 120;
  }
}

/* This hand begins with something else. */
static void hand_goes(struct Hand* a, int state){
  a->state = state;
  a->since = 0;
}

/* One hand: it keeps beside him, takes aim when it is its turn, falls, lies there for a while, which is when it can
 * be struck best, and rises. */
static void hand_act(struct Hand* a, struct Hand* other_one, int h){
  int high = last.floor - HAND_HIGH << 8;
  a->since++;
  if (a->state == HAND_HOVERS){
    int x = wick.x + (h ? 104 << 8 : -(104 << 8));
    a->x += num_clamp((x - a->x) / 24, -600, 600);
    a->y += (high + (num_sin(form.time * 9 + h * 500) >> 1) - a->y) / 16;
    int turn = (form.count + h) & 1;
    if (turn && a->since > 20 && (other_one->state == HAND_HOVERS || other_one->state == HAND_RISES) && form.count < HAND_TIMES){
      form.count++;
      sound_play(SFX_WARN, 220, 200);
      hand_goes(a, HAND_AIMS);
    }
  } else if (a->state == HAND_AIMS){
    if (a->since < HAND_AIM - HAND_LOCKS) a->x += num_clamp((wick.x + wick.vx * 5 - a->x) / 7, -1500, 1500);
    a->y += (high - (num_min(a->since, 30) << 8) - a->y) / 8;
    if (a->since < HAND_AIM) return;
    sound_play(SFX_WHOOSH, 240, 140);
    hand_goes(a, HAND_FALLS);
  } else if (a->state == HAND_FALLS){
    a->y += 1500 + a->since * 520;
    if (num_abs(wick.x - a->x) < HAND_WIDE << 8 && num_abs(wick.y - a->y) < HAND_LOW << 8) flame_hurt(17, a->x, a->y);
    if (a->y < last.floor - HAND_LOW << 8) return;
    a->y = last.floor - HAND_LOW << 8;
    hall_jumps(2400);
    game_stop(3);
    sound_play(SFX_BLAST, 230, 150);
    sound_play(SFX_GLASS, 200, 130);
    hall_ring(a->x, 256);
    hall_wave(a->x, -1, 200, 9);
    hall_wave(a->x, 1, 200, 9);
    drops_bleed(a->x, last.floor - 4 << 8, 24, 1500);
    hand_goes(a, HAND_LIES);
  } else if (a->state == HAND_LIES){
    if (a->since > HAND_LIE) hand_goes(a, HAND_RISES);
  } else {
    a->y += (high - a->y) / 14;
    if (a->since > 44) hand_goes(a, HAND_HOVERS);
  }
}

/* Both of them, and the eyes above, which drift after him. */
static void hands_act(void){
  form.vx = 0;
  form.vy = 0;
  form.x += num_clamp((wick.x - form.x) / 40, -300, 300);
  form.y = last.top << 8;
  for (int h = 0; h < 2; h++) hand_act(&hands[h], &hands[1 - h], h);
}

/* The eyes, the hands, and on the glass the place where one of them is going to strike. */
static void hands_draw(void){
  /* Two eyes under the brow. */
  int y = last.floor - BROW + 14 << 8;
  int squint = num_sin(form.time * 5) >> 7;
  skin_open();
  for (int s = -1; s <= 1; s += 2) skin_part(part_eye, form.x + s * (25 << 8) + num_clamp(wick.x - form.x >> 5, -500, 500), y, s * 34 & (TURN - 1), 0, 300, 160 + squint);
  skin_close(0);
  fire_lamp(form.x, y + 3000, 28, HUE_DAMP, 950);
  for (int h = 0; h < 2; h++){
    struct Hand* a = &hands[h];
    int flat = hand_flat(a);
    int locked = a->state == HAND_AIMS && a->since > HAND_AIM - HAND_LOCKS;
    int x;
    int wy;
    hand_wrist(a, h, &x, &wy);
    /* The fingers point down, and lie flat on the glass when it has struck. */
    int angle = 256 - flat * 232 / 256 + (locked ? num_spread(8) : num_sin(form.time * 7 + h * 300) >> 8);
    skin_open();
    skin_part(part_shape_hand, x, wy, h ? TURN - angle : angle, h, 360, 340 - flat / 3);
    skin_close(locked ? 3 : 0);
    fire_lamp(a->x, a->y, 22, HUE_DAMP, a->state == HAND_AIMS ? 1400 : 850);
    if (a->state != HAND_AIMS) continue;
    /* Where it will strike. */
    int wide = HAND_WIDE + 12 - num_min(a->since / 2, 12);
    for (int k = -wide; k <= wide; k += 2) dark_dot((a->x >> 8) + k, last.floor - 1, shade_dimmed(fire_tone(HUE_DAMP, 7), locked ? 4 : 26));
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 12; k += 2) dark_dot((a->x >> 8) + s * wide, last.floor - 2 - k, shade_dimmed(fire_tone(HUE_DAMP, 7), (locked ? 4 : 26) + k * 2));
  }
}

/* ---- The claw ----
 *
 * It hangs from a beam below the ceiling, runs along it until it is above him, and
 * snaps. In between, black pistons come down side by side; two of them do not. */

#define PISTONS 9
#define PISTON_WARNS 50
#define PISTON_FALLS 12
#define PISTON_STAYS 24
#define PISTON_SHOWS 62              /* cells below the ceiling: so far they come down as a warning */
#define CLAW_HIGH 128
#define CLAW_FOLLOWS 74
#define CLAW_OPENS 26
#define CLAW_HOLDS 60
#define CLAW_TIMES 6
static int claw_x;
static int claw_y;
static int claw_state;               /* 0 follows, 1 opens, 2 falls, 3 shut on the floor, 4 rises, 5 holds him */
static int claw_since;
static int piston_since;             /* ticks since they were announced, or 0 */
static int piston_gap;               /* the first of two that stay up */

/* How wide each is, cells: side by side they fill the hall from wall to wall. */
static int piston_wide(void){ return (last.x1 - last.x0) / PISTONS; }

/* How far they are down, cells from the ceiling. */
static int piston_down(void){
  int t = piston_since - PISTON_WARNS;
  int all = last.floor - last.top - 6;
  if (piston_since == 0) return 0;
  if (t < 0) return num_min(piston_since * 4, PISTON_SHOWS) + (t > -20 ? num_spread(2) : 0);
  if (t < PISTON_FALLS) return PISTON_SHOWS + (all - PISTON_SHOWS) * t * t / (PISTON_FALLS * PISTON_FALLS);
  if (t < PISTON_FALLS + PISTON_STAYS) return all;
  return num_max(all - (t - PISTON_FALLS - PISTON_STAYS) * 6, 0);
}

/* Is it one of the two that stay up, so that there is a place to stand? */
static int piston_is_up(int n){ return n == piston_gap || n == piston_gap + 1; }

/* They show themselves below the ceiling, then they come down. Whoever is below one is struck, and pushed out to
 * where there is room. */
static void pistons_act(void){
  if (!piston_since) return;
  int t = ++piston_since - PISTON_WARNS;
  int wide = piston_wide();
  int n = num_clamp(((wick.x >> 8) - last.x0) / wide, 0, PISTONS - 1);
  int down = piston_down();
  if (piston_since == 2) sound_play(SFX_LEVER, 230, 150);
  if (t < 0 && t % 12 == 0) sound_play(SFX_LEVER, 130, 200);
  if (t >= 0 && t < PISTON_FALLS + PISTON_STAYS && !piston_is_up(n) && (wick.y >> 8) < last.top + down + 5){
    if (t < PISTON_FALLS || t > 30) flame_hurt(15, last.x0 + n * wide + wide / 2 << 8, wick.y - 2000);
    /* Out towards the nearest gap, not left inside. */
    int goal = last.x0 + piston_gap * wide + wide << 8;
    wick.x += num_clamp(goal - wick.x, -2600, 2600);
  }
  if (t == PISTON_FALLS){
    game_shake(2200);
    sound_play(SFX_CLANG, 256, 100);
    sound_play(SFX_BLAST, 200, 170);
    for (int i = 0; i < PISTONS; i++) if (!piston_is_up(i)) hall_ring(last.x0 + i * wide + wide / 2 << 8, 200);
  }
  if (t > PISTON_FALLS + PISTON_STAYS && down == 0) piston_since = 0;
}

/* The claw begins with something else. */
static void claw_goes(int state){
  claw_state = state;
  claw_since = 0;
}

/* It runs along above him, opens and snaps, and lifts up whom it has caught. Every second time the pistons come
 * instead. */
static void claw_act(void){
  int high = last.floor - CLAW_HIGH << 8;
  form.vx = 0;
  form.vy = 0;
  form.x = claw_x;
  form.y = last.top << 8;
  pistons_act();
  sound_loop(LOOP_MACHINE, 200);
  claw_since++;
  if (claw_state == 0){
    claw_x += num_clamp((wick.x - claw_x) / 9, -900, 900);
    claw_y += (high - claw_y) / 12;
    if (claw_since % 14 == 0) sound_play(SFX_CLANG, 60, 300);
    if (claw_since < CLAW_FOLLOWS || piston_since) return;
    if (form.count % 2 == 1){
      piston_since = 1;
      piston_gap = num_clamp(((wick.x >> 8) - last.x0) / piston_wide() + (num_random(2) ? 1 : -2), 0, PISTONS - 2);
      form.count++;
      claw_goes(0);
      return;
    }
    form.count++;
    sound_play(SFX_WARN, 230, 260);
    claw_goes(1);
  } else if (claw_state == 1){
    if (claw_since < CLAW_OPENS - 8) claw_x += num_clamp((wick.x + wick.vx * 5 - claw_x) / 5, -1200, 1200);
    if (claw_since > CLAW_OPENS){
      sound_play(SFX_WHOOSH, 220, 200);
      claw_goes(2);
    }
  } else if (claw_state == 2){
    claw_y += 1600 + claw_since * 360;
    int low = last.floor - 40 << 8;
    if (num_abs(wick.x - claw_x) < 17 << 8 && num_abs(wick.y - claw_y - (30 << 8)) < 20 << 8 && flame_hurt(8, claw_x, claw_y)){
      sound_play(SFX_CLANG, 256, 200);
      claw_goes(5);
      return;
    }
    if (claw_y < low) return;
    claw_y = low;
    game_shake(1600);
    sound_play(SFX_CLANG, 256, 130);
    hall_ring(claw_x, 240);
    claw_goes(3);
  } else if (claw_state == 3){
    if (claw_since > CLAW_HOLDS) claw_goes(4);
  } else if (claw_state == 4){
    claw_y += (high - claw_y) / 14;
    if (claw_since > 40) claw_goes(0);
  } else {
    /* Up with him; then it opens, and he falls. */
    claw_y += (high + 9000 - claw_y) / 12;
    hero_throw(&wick, (claw_x - wick.x) / 3, (claw_y + (26 << 8) - wick.y) / 3, 4);
    flame_drain(6);
    if (claw_since < 46) return;
    hero_throw(&wick, wick.x < last.middle << 8 ? 900 : -900, 300, 12);
    sound_play(SFX_LEVER, 220, 260);
    claw_goes(4);
  }
}

/* The beam below the ceiling, and the arm from there down to the claw. */
static void claw_goals(void){
  /* Two bones with a joint that bends the wrong way, from the beam to the wrist. */
  int root = num_clamp(claw_x + (claw_x > last.middle << 8 ? -(60 << 8) : 60 << 8), last.x0 + 20 << 8, last.x1 - 20 << 8);
  int ex;
  int ey;
  skin_elbow(root, last.top + 6 << 8, claw_x, claw_y, 92, 92, claw_x > last.middle << 8 ? 1 : -1, &ex, &ey);
  for (int i = 0; i < 28; i++){
    struct Drop* d = &drops[i];
    int k = i % 14 * 256 / 13;
    if (i < 14){
      d->to_x = root + (ex - root >> 8) * k;
      d->to_y = (last.top + 6 << 8) + (ey - (last.top + 6 << 8) >> 8) * k;
      d->to_r = 2300 - i * 40;
    } else {
      d->to_x = ex + (claw_x - ex >> 8) * k;
      d->to_y = ey + (claw_y - ey >> 8) * k;
      d->to_r = 1900 - (i - 14) * 30;
    }
  }
  for (int i = 28; i < DROPS; i++){
    struct Drop* d = &drops[i];
    d->to_x = root + (i - 42) * (9 << 8);
    d->to_y = last.top + 1 << 8;
    d->to_r = 1700 + (i & 1) * 500;
  }
}

/* Rivets, the hand that is its claw, the cold light that shows where it will come down; the pistons, and a warm
 * light where none will fall. */
static void claw_draw(void){
  int shut = claw_state == 3 || claw_state == 5 || (claw_state == 4 && claw_since < 10);
  int warns = claw_state == 1;
  skin_open();
  /* Rivets along the arm. */
  for (int i = 1; i < 27; i += 3) skin_ball(drops[i].x, drops[i].y, 330, SKIN_FIRE(HUE_DAMP, 5));
  skin_layer = 2;
  skin_part(shut ? part_reach_fist : part_reach_hand, claw_x, claw_y, 256 + (warns ? num_spread(12) : num_sin(form.time * 6) >> 7), 0, 600, shut ? 560 : warns ? 720 : 600);
  skin_part(part_glad, drops[14].x, drops[14].y, form.time * 2 & (TURN - 1), 0, 256, 256);
  skin_close(0);
  fire_lamp(claw_x, claw_y + 6000, 26, HUE_DAMP, warns ? 1600 : 900);
  if (warns || claw_state == 0){
    /* A beam of cold light straight down shows where it is. */
    for (int y = (claw_y >> 8) + 46; y < last.floor; y += 5) dark_dot((claw_x >> 8) + (y & 1), y, shade_dimmed(fire_tone(HUE_DAMP, 7), warns ? 16 : 44));
  }
  if (!piston_since) return;
  int down = piston_down();
  int wide = piston_wide();
  for (int i = 0; i < PISTONS; i++){
    int x = last.x0 + i * wide + wide / 2 << 8;
    if (piston_is_up(i)){
      /* This is where to go. */
      if (piston_since >= PISTON_WARNS + PISTON_FALLS) continue;
      for (int k = -wide / 2; k < wide / 2; k += 2) dark_dot((x >> 8) + k, last.floor - 1, shade_dimmed(fire_tone(HUE_CARBON, 6), play.time & 8 ? 4 : 14));
      fire_lamp(x, last.floor - 12 << 8, 14, HUE_CARBON, 700);
      continue;
    }
    if (!game_near(x, last.top + 100 << 8, 110)) continue;
    int y = last.top + down << 8;
    int r = (wide / 2 - 4) << 8;
    drops_open();
    skin_limb(x, (last.top - 30) << 8, r / 2 + 300, x, y - r / 2 - 300, r / 2 + 300, C_INK + 2);
    skin_limb(x - r / 2, y - r / 2, r / 2 + 300, x + r / 2, y - r / 2, r / 2 + 300, C_INK + 2);
    skin_layer = 2;
    skin_limb(x, (last.top - 30) << 8, r / 2, x, y - r / 2 - 300, r / 2, C_INK);
    skin_limb(x - r / 2, y - r / 2, r / 2, x + r / 2, y - r / 2, r / 2, C_INK);
    skin_close(0);
    skin_open();
    for (int k = -1; k <= 1; k++) skin_part(part_tooth, x + k * (r * 5 / 8), y - 500, num_spread(piston_since < PISTON_WARNS ? 20 : 2) & (TURN - 1), k & 1, 330, 260);
    skin_close(0);
  }
}

/* ---- The face ----
 *
 * It sings. Each tone is a ring that opens and has one gap, which can be seen
 * before the ring lets go of its halo; and the colour of the halo says which salt it
 * listens to. */

#define SINGS_EVERY 58               /* ticks */
#define TONE_HOLDS 34                /* ticks a ring stays where it began */
#define RING_FAST 800                /* 1/256 cells a tick */
#define RING_FIRST 62                /* cells */
#define RING_GAP 120                 /* half of the gap, of TURN */
#define RING_MOST 420                /* cells */
#define TONES 6
#define FACE_TIMES 8

/* A tone: a ring that runs outwards from the face. */
struct Tone {
  int age;                           /* ticks; 0: a free place */
  int gap;                           /* the angle of its middle */
};
static struct Tone tones[TONES];
static int scale[8] = {256, 288, 323, 384, 430, 384, 323, 512};
static int halo;                     /* its hue */
static int sung;                     /* ticks since the last tone */

/* How wide a ring is, 1/256 cells. */
static int ring_of(struct Tone* t){ return (RING_FIRST << 8) + num_max(t->age - TONE_HOLDS, 0) * RING_FAST; }

/* A gap that he can get to: somewhere below, and not where he is already. */
static int find_gap(void){
  int his = num_angle(num_clamp(wick.x - form.x, -30000, 30000), num_clamp(wick.y - form.y, -30000, 30000));
  for (int i = 0; i < 12; i++){
    int a = 50 + num_random(412);
    int off = num_abs(num_turn(his, a));
    if (off > 100 && off < 220) return a;
  }
  return 256;
}

/* A crown of drops around the mask that breathes, and hair that goes up to the ceiling. */
static void face_goals(void){
  int breath = num_sin(form.time * 9) >> 9;
  for (int i = 0; i < 38; i++){
    int a = i * TURN / 38 + (num_sin(form.time * 5 + i * 200) >> 7);
    int r = 60 + (i & 1) * 15 + (num_sin(form.time * 13 + i * 370) >> 9) + breath;
    want(i, num_cos(a) * r >> 12, num_sin(a) * r * 9 / 8 >> 12, 52 - (i & 1) * 12);
  }
  /* It hangs by its own hair. */
  for (int i = 38; i < DROPS; i++){
    int k = i - 38;
    int side = k & 1 ? 1 : -1;
    want(i, side * (30 + k * 3) + (num_sin(form.time * 6 + k * 90) >> 10), -66 - (k >> 1) * 11, 44);
  }
}

/* It drifts after him and sings. A ring hurts when it passes him anywhere but in its gap. */
static void face_act(void){
  form.vx = num_clamp((num_clamp(wick.x, last.x0 + 150 << 8, last.x1 - 150 << 8) - form.x) / 90, -160, 160);
  form.x += form.vx;
  int y = (last.floor - 96 << 8) + (num_sin(form.time * 7) >> 1);
  form.vy = (y - form.y) / 14;
  form.y += form.vy;
  sung++;
  if (form.since > 40 && form.count < FACE_TIMES && sung > SINGS_EVERY){
    int k = 0;
    for (int i = 1; i < TONES; i++) if (tones[i].age == 0 || (tones[k].age && tones[i].age > tones[k].age)) k = i;
    tones[k].age = 1;
    tones[k].gap = find_gap();
    sound_play(SFX_CHOIR, 170, scale[form.count & 7] / 2);
    form.count++;
    sung = 0;
  }
  for (int i = 0; i < TONES; i++){
    struct Tone* t = &tones[i];
    if (!t->age) continue;
    if (++t->age == TONE_HOLDS) sound_play(SFX_CHOIR, 256, scale[form.count - 1 & 7]);
    int r = ring_of(t);
    if (r > RING_MOST << 8) t->age = 0;
    int dx = num_clamp(wick.x - form.x, -100000, 100000) >> 4;
    int dy = num_clamp(wick.y - form.y, -100000, 100000) >> 4;
    if (t->age > TONE_HOLDS && num_abs((num_length(dx, dy) << 4) - r) < 1300 && num_abs(num_turn(t->gap, num_angle(dx, dy))) > RING_GAP) flame_hurt(12, form.x, form.y);
  }
}

/* A point of a ring at angle a, (c, s) from its middle in 1/256 of r cells. */
static void ring_speck(struct Tone* t, int a, int c, int s, int r, int held, unsigned hot, unsigned cool){
  int x = form.x + c * r;
  int y = form.y + s * r;
  if (y > last.floor << 8 || !game_near(x, y, 0) || num_abs(num_turn(t->gap, a)) < RING_GAP) return;
  scene_speck(x, y, 2 + SPARK_ADD, hot);
  if (!held) scene_speck(x - c * 3, y - s * 3, 2 + SPARK_ADD, cool);
}

/* A ring of specks. As long as it is held two beams show from afar where its gap is going to be. */
static void draw_tone(struct Tone* t){
  int r = ring_of(t) >> 8;
  int held = t->age < TONE_HOLDS;
  int dim = held ? 40 - t->age : 2 + r / 24;
  int n = num_clamp(r * 5 / 12, 18, 84);                    /* points in a quarter of it */
  unsigned hot = shade_dimmed(fire_tone(HUE_DAMP, 7), dim);
  unsigned cool = shade_dimmed(fire_tone(halo, 6), dim + 6);
  for (int k = 0; k < n; k++){
    int a = k * TURN / 4 / n;
    int c = num_cos(a) >> 4;
    int s = num_sin(a) >> 4;
    ring_speck(t, a, c, s, r, held, hot, cool);
    ring_speck(t, a + TURN / 4, -s, c, r, held, hot, cool);
    ring_speck(t, a + TURN / 2, -c, -s, r, held, hot, cool);
    ring_speck(t, a + TURN * 3 / 4, s, -c, r, held, hot, cool);
  }
  /* Two beams show the ends of the gap, first of all while it is still held; and as
   * the ring runs outwards it lights up what it passes. */
  for (int s = -1; s <= 1; s += 2){
    int a = t->gap + s * RING_GAP;
    int c = num_cos(a) >> 4;
    int d = num_sin(a) >> 4;
    if (held) for (int l = r; l < 200; l += 5){
      int x = form.x + c * l;
      int y = form.y + d * l;
      if (y < last.floor << 8 && game_near(x, y, 0)) scene_speck(x, y, 1 + SPARK_ADD, shade_dimmed(fire_tone(halo, 6), 8 + l / 10));
    }
    for (int k = 0; k < 2; k++){
      int b = a + s * k * 110;
      int x = form.x + (num_cos(b) >> 4) * r;
      int y = form.y + (num_sin(b) >> 4) * r;
      if (y > last.floor << 8 || !game_near(x, y, 20)) continue;
      if (!k) scene_speck(x, y, 3 + SPARK_ADD, fire_tone(halo, 6));
      fire_lamp(x, y, 12, k ? HUE_DAMP : halo, 700);
    }
  }
}

/* The mask, what glows behind its teeth while it sings, and its rings. */
static void face_draw(void){
  int open = num_max(256 - sung * 7, 0);
  skin_open();
  int shiver = open > 100 ? num_spread(140) : 0;
  skin_part(part_shape_mask, form.x + shiver, form.y, num_sin(form.time * 6) >> 7, 0, 470, 450 + open / 5);
  skin_layer = 2;
  /* Behind its teeth something glows when it sings. */
  if (open > 20) skin_limb(form.x - 4200, form.y + (35 << 8), 500 + open * 5, form.x + 2600, form.y + (35 << 8), 500 + open * 5, SKIN_FIRE(halo, open > 180 ? 6 : 4));
  skin_close(0);
  fire_lamp(form.x, form.y - 9000, 34, HUE_DAMP, 950);
  fire_lamp(form.x, form.y + 8000, 30, halo, 750 + open * 4);
  for (int i = 0; i < TONES; i++) if (tones[i].age) draw_tone(&tones[i]);
}

/* ---- One after the other ---- */

#define APART 46                     /* ticks for which they lie about before the next comes */

/* The drops begin to flow together to another shape, and the hall remembers what goes with it: ledges above a train, a
 * flood with stepping stones, balconies for the one who sings. */
static void begin(struct Beast* b, int kind){
  drops_edge = COLD_EDGE;
  form.kind = kind;
  form.until = b->life - b->most * SHARE / 100;
  form.time = 0;
  form.count = 0;
  form.apart = 0;
  form.vx = 0;
  form.vy = 0;
  step(0);
  form.way = wick.x >> 8 > last.middle ? 1 : -1;
  piston_since = 0;
  dark_tide(kind == EEL ? EEL_TIDE : 0);
  rooms_remember(kind == TRAIN ? 1 : kind == EEL ? 2 : kind == FACE ? 4 : 0);
  heap_x = drops[0].x;
  if (kind == WINGS){
    form.x = num_clamp(wick.x + (wick.x >> 8 > last.middle ? -(120 << 8) : 120 << 8), last.x0 + 100 << 8, last.x1 - 100 << 8);
    form.y = last.floor - WINGS_HIGH << 8;
    flap = 0;
  } else if (kind == HANDS){
    form.x = wick.x;
    for (int h = 0; h < 2; h++){
      hands[h].x = wick.x + (h ? 110 << 8 : -(110 << 8));
      hands[h].y = last.top << 8;
      hands[h].state = HAND_HOVERS;
      hands[h].since = 0;
    }
  } else if (kind == CLAW){
    claw_x = last.middle << 8;
    claw_y = last.top + 20 << 8;
    claw_goes(0);
  } else if (kind == FACE){
    form.x = last.middle << 8;
    form.y = last.floor - 110 << 8;
    halo = num_random(HUES);
    drops_edge = SKIN_FIRE(halo, 2);
    sung = 0;
    for (int i = 0; i < TONES; i++) tones[i].age = 0;
  }
}

/* Has it done all it wanted to? */
static int is_done(void){
  if (form.kind == TRAIN) return form.count >= TRAIN_TIMES;
  if (form.kind == WINGS) return form.time > 620 && form.step == 0;
  if (form.kind == EEL) return form.count >= EEL_TIMES;
  if (form.kind == HANDS) return form.count >= HAND_TIMES && hands[0].state == HAND_HOVERS && hands[1].state == HAND_HOVERS;
  if (form.kind == CLAW) return form.count >= CLAW_TIMES && claw_state == 0 && !piston_since;
  return form.count >= FACE_TIMES && sung > 90;
}

/* It lets go of the shape: the drops fall, and lie on the glass. early: he has
 * done that. */
static void fall_apart(int early){
  form.apart = 1;
  sound_play(SFX_SQUISH, 240, 140);
  sound_play(SFX_BOSS_HURT, 200, 200);
  game_shake(1500);
  if (early){
    broken = 1;
    damp_learnt(HINT_FORMS);
    game_flash(50);
    mote_add(MOTE_FLAME, drops[8].x, drops[8].y, 5);
    spark_fire(SPARK_SPARK, drops[8].x, drops[8].y, 40, 1400, 0, -300, saved.hue);
  }
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    d->vx = num_spread(700);
    d->vy = -num_random(900);
    if (i % 4 == 0) drops_bleed(d->x, d->y, 3, 700);
  }
  dark_tide(0);
  rooms_remember(0);
  for (int i = 0; i < TONES; i++) tones[i].age = 0;
  piston_since = 0;
  drops_edge = COLD_EDGE;
}

/* What has fallen apart bounces, slides and comes to rest on the glass. */
static void lie_about(void){
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    d->vy = num_min(d->vy + 46, 1500);
    d->x += d->vx;
    d->y += d->vy;
    d->x = num_clamp(d->x, last.x0 << 8, last.x1 << 8);
    if (d->y > (last.floor << 8) - d->r / 2){
      if (d->vy > 700) hall_ring(d->x, 110);
      d->y = (last.floor << 8) - d->r / 2;
      d->vy = 0;
      d->vx = d->vx * 7 / 8;
    }
    d->to_r = 1500 + (i * 37 & 511);
    d->r += (d->to_r - d->r) / 9;
  }
}

/* Where every drop belongs now. */
static void goals(void){
  if (form.kind == TRAIN && !form.count && form.time < BOILS) boil();
  else if (form.kind == TRAIN) train_goals();
  else if (form.kind == WINGS) wings_goals();
  else if (form.kind == EEL) eel_goals();
  else if (form.kind == HANDS) hands_goals();
  else if (form.kind == CLAW) claw_goals();
  else face_goals();
}

/* It has taken enough, and only holds until it has shown what it is: all of it trembles, and drips. */
#define SHIVERS 300                  /* 1/256 cells */
static void shiver(void){
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    d->x += num_spread(SHIVERS);
    d->y += num_spread(SHIVERS);
  }
  struct Drop* d = &drops[num_random(DROPS)];
  if (form.time % 4 == 0) spark_add(SPARK_DUST, d->x + num_spread(d->r), d->y + d->r, num_spread(60), 120, 40, skin_mix(20, 34, 48, 0), 2);
}

#define COMES 54                     /* ticks in which the drops find each other */
/* Ticks for which each of them holds even if it has taken enough: until it has done
 * at least once what it can do. */
static short shows[6] = {190, 250, 140, 150, 150, 160};

/* The shape that is there has its turn; or what is left of it lies about until the next one comes. */
int forms_think(struct Beast* b){
  form.time++;
  form.since++;
  if (form.apart){
    lie_about();
    if (++form.apart < APART) return 1;
    if (form.kind + 1 >= ALL) return 0;
    begin(b, form.kind + 1);
    return 1;
  }
  /* It has the voices of those that it remembers, only too low. Of the train it is the whistle that is heard first. */
  if (form.time == COMES && form.kind != TRAIN) sound_play(SFX_CRY + form.kind, 190, 190);
  /* He finds out how it is beaten, or loses to it a few times before he is told; and not while the train comes, which leaves
   * no time to read. */
  if (form.time == COMES && form.kind != TRAIN && !broken && game_tries() >= TRIES_SILENT) damp_warn(HINT_FORMS);
  if (form.kind == TRAIN) train_act();
  else if (form.kind == WINGS) wings_act();
  else if (form.kind == EEL) eel_act();
  else if (form.kind == HANDS) hands_act();
  else if (form.kind == CLAW) claw_act();
  else face_act();
  goals();
  if (b->life <= form.until) shiver();
  int stiff = form.time < COMES ? 1 : form.kind == TRAIN ? 3 : 2;
  drops_flow(form.vx, form.vy, stiff);
  b->x = form.kind == HANDS ? hands[hands[1].state == HAND_LIES].x : form.kind == EEL ? drops[2].x : form.x;
  b->y = form.kind == TRAIN ? form.y - 7000 : form.kind == HANDS ? hands[hands[1].state == HAND_LIES].y : form.kind == CLAW ? claw_y : form.kind == EEL ? drops[2].y : form.y;
  if (b->life <= form.until && form.time > shows[form.kind]) fall_apart(1);
  else if (is_done()) fall_apart(0);
  return 1;
}

/* It remembers the train first. */
void forms_begin(struct Beast* b){ begin(b, TRAIN); }

/* What a blow is worth: more in the colour the face listens to, while the wings feed, and while a hand lies on the
 * floor; but never more than this shape can still take. */
int forms_struck(struct Beast* b, int points, int hue, int x, int y){
  if (form.apart || form.time < COMES / 2) return 0;
  if (form.kind == FACE && hue == halo) points *= 2;
  if (form.kind == WINGS && form.step == 3) points *= 2;
  if (form.kind == HANDS && (hands[0].state == HAND_LIES || hands[1].state == HAND_LIES)) points = points * 3 / 2;
  drops_glow(hue);
  points = num_clamp(points, 0, b->life - form.until);
  if (points > 2) drops_bleed(x, y, 5, 800);
  return points;
}

/* So many cells to each side of a place, and up and down from it. */
static int around(int to_x, int to_y, int wide, int high){ return num_abs(to_x) < (wide << 8) && num_abs(to_y) < (high << 8); }

/* Is a circle in it? What is painted on it, masks, hands and claw, is larger than the drops it is made of. */
int forms_touch(int x, int y, int r){
  int hx;
  int hy;
  int c = r >> 8;
  if (form.apart) return 0;
  if (form.kind == TRAIN && around(form.x + form.way * 700 - x, form.y - (27 << 8) - y, 20 + c, 26 + c)) return 1;
  if (form.kind == WINGS && around(form.x - x, form.y - (14 << 8) - y, 16 + c, 20 + c)) return 1;
  if (form.kind == EEL && form.step == 1 && on_arch(eel_head + 4, &hx, &hy) && around(hx - x, hy - y, 20 + c, 20 + c)) return 1;
  if (form.kind == HANDS){
    for (int h = 0; h < 2; h++) if (around(hands[h].x - x, hands[h].y - y, 40 + c, 34 + c)) return 1;
    /* Both eyes under the brow. */
    if (around(form.x - x, (last.floor - BROW + 14 << 8) - y, 40 + c, 7 + c)) return 1;
  }
  if (form.kind == CLAW && around(claw_x - x, claw_y + 6000 - y, 18 + c, 26 + c)) return 1;
  if (form.kind == FACE && around(form.x - x, form.y - y, 56 + c, 66 + c)) return 1;
  return drops_touch(x, y, r);
}

/* The drops, and what makes a shape out of them. */
void forms_draw(struct Beast* b){
  drops_draw(b->flash);
  if (form.apart) return;
  if (form.time < 16 && form.kind != TRAIN) return;
  if (form.kind == TRAIN) train_draw();
  else if (form.kind == WINGS) wings_draw();
  else if (form.kind == EEL) eel_draw();
  else if (form.kind == HANDS) hands_draw();
  else if (form.kind == CLAW) claw_draw();
  else face_draw();
}

/* The parts it borrows: the masks', the arms' and the eyes'. */
void forms_dress(void){
  broken = 0;
  part_shape_mask = skin_figure("shape-mask");
  part_shape_hand = skin_figure("shape-hand");
  part_reach_hand = skin_figure("reach-hand");
  part_reach_fist = skin_figure("reach-fist");
  part_calm = skin_figure("mask-calm");
  part_glad = skin_figure("mask-glad");
  part_lost = skin_figure("mask-lost");
  part_eye = skin_figure("watch-ball");
  part_tooth = skin_figure("tooth");
}
