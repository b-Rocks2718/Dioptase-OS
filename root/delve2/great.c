/* What the great words look like. Two opposites spoken in one breath make one of seven words, and
 * nobody tells the player that there are any. So each has a figure of light of its own, in the
 * colours of the two signs, that shows what it does and for how long. Nothing here changes the
 * course of the game. */
#include "game.h"
#include "audio.h"

#define WORDS 3

/* One word at work. */
struct Word {
  int x;                             /* the middle of its figure */
  int y;
  int z;
  int floor;                         /* the ground under it */
  int across_x;                      /* to the right of whoever spoke it, 2.14 */
  int across_y;
  short kind;                        /* GREAT_* */
  short age;                         /* ticks, 0 free */
};
static struct Word words[WORDS];
/* For how many ticks each is to be seen. STEAM is drawn with its patch, STOP while time stands. */
static short lasts[7] = {48, 54, 46, 0, 170, 62, 330};

void greats_clear(void){
  for (int i = 0; i < WORDS; ++i) words[i].age = 0;
}

void greats_tick(void){
  for (int i = 0; i < WORDS; ++i){
    struct Word* w = &words[i];
    if (!w->age) continue;
    w->age += 1;
    if (w->age > lasts[w->kind] || (w->kind == GREAT_STOP && !g_stop)) w->age = 0;
  }
}

/* A figure stands upright before whoever spoke the word: a little nearer than the wall it met, at
 * the height of the chest over a floor, and at arm's length if it was spoken to oneself. */
void great_begin(int kind, int x, int y, int z){
  struct Word* w = &words[0];
  struct Sweep s;
  int from[3];
  int to[3];
  if (!lasts[kind]) return;
  for (int i = 1; i < WORDS; ++i) if (words[i].age < w->age) w = &words[i];
  int ahead_x = fx_cos(pl.yaw);
  int ahead_y = fx_sin(pl.yaw);
  from[0] = pl.m.x;
  from[1] = pl.m.y;
  from[2] = player_z(60000);
  if (fx_near_hypot(x - pl.m.x, y - pl.m.y) < CM(160)){
    to[0] = pl.m.x + BYDIR(CM(330), ahead_x);
    to[1] = pl.m.y + BYDIR(CM(330), ahead_y);
    to[2] = from[2];
  } else {
    to[0] = x;
    to[1] = y;
    to[2] = z;
  }
  clip_ray(&s, from, to, CLIP_WORLD);
  w->x = (s.hit ? s.x : to[0]) - BYDIR(CM(55), ahead_x);
  w->y = (s.hit ? s.y : to[1]) - BYDIR(CM(55), ahead_y);
  w->z = s.hit ? s.z : to[2];
  from[0] = to[0] = w->x;
  from[1] = to[1] = w->y;
  from[2] = w->z + CM(20);
  to[2] = w->z - M(3);
  clip_ray(&s, from, to, CLIP_WORLD);
  w->floor = s.hit ? s.z : w->z - CM(170);
  w->z = fx_max(w->z, w->floor + (kind == GREAT_BITE ? CM(195) : CM(170)));
  w->across_x = ahead_y;
  w->across_y = -ahead_x;
  w->kind = (short)kind;
  w->age = 1;
}

/* A place in the plane of the figure. */
static void place(struct Word* w, int across, int up, int* p){
  p[0] = w->x + BYDIR(across, w->across_x);
  p[1] = w->y + BYDIR(across, w->across_y);
  p[2] = w->z + up;
}

/* A stroke in that plane. */
static void line(struct Frame* f, struct Word* w, int x0, int y0, int x1, int y1, int size, int colour){
  int a[3];
  int b[3];
  place(w, x0, y0, a);
  place(w, x1, y1, b);
  stroke_light(f, a, b, size, colour, 0);
}

/* LIGHT and DARK: a star that tears open, white and violet, and for a moment nothing else. */
static void flash_draw(struct Frame* f, struct Word* w){
  int left = lasts[GREAT_FLASH] - w->age;
  int k = left * 16 / lasts[GREAT_FLASH];
  int out = M(6) / 14 * fx_min(w->age, 14);
  for (int q = 0; q < 14; ++q){
    int a = q * 4681 + 1500;
    int from = out / lasts[GREAT_FLASH] * w->age;
    int to = out / 16 * (10 + q * 5 % 7);
    if (to > from) line(f, w, BYDIR(from, fx_cos(a)), BYDIR(from, fx_sin(a)), BYDIR(to, fx_cos(a)), BYDIR(to, fx_sin(a)), 5 + left / 3, dimmed_colour(q & 1 ? 0xE27 : 0xFFF, k));
  }
  glow_add(f, w->x, w->y, w->z, 40 + left * 14, dimmed_colour(0xFFF, k), GLOW_ROUND, 0);
  if (w->age < 14){
    f->tint = 0xFFF;
    f->tint_by = 14 - w->age;
  }
}

/* PUSH and PULL: splinters are torn together out of the air and burst apart again. */
static void shatter_draw(struct Frame* f, struct Word* w){
  int inward = 12 - w->age;
  int k = inward > 0 ? 16 : fx_min((lasts[GREAT_SHATTER] - w->age) / 2, 16);
  for (int q = 0; q < 22; ++q){
    int a = q * 25033;
    int rise = (q * 7919 & 0x3FFF) - 0x1400;
    int flat = fx_cos(rise);
    int r = inward > 0 ? CM(34) * inward : CM(15) * -inward;
    int p[3];
    int e[3];
    p[0] = w->x + BYDIR(BYDIR(r, flat), fx_cos(a));
    p[1] = w->y + BYDIR(BYDIR(r, flat), fx_sin(a));
    p[2] = w->z + BYDIR(r, fx_sin(rise));
    int turn = a + w->age * (q & 1 ? 2600 : -2100);
    int span = CM(24 + q % 4 * 11);
    if (inward > 0){
      e[0] = p[0] + BYDIR(BYDIR(span, flat), fx_cos(a));
      e[1] = p[1] + BYDIR(BYDIR(span, flat), fx_sin(a));
      e[2] = p[2] + BYDIR(span, fx_sin(rise));
    } else {
      e[0] = p[0] + BYDIR(BYDIR(span, fx_cos(turn)), w->across_x);
      e[1] = p[1] + BYDIR(BYDIR(span, fx_cos(turn)), w->across_y);
      e[2] = p[2] + BYDIR(span, fx_sin(turn));
    }
    stroke_light(f, p, e, 13, dimmed_colour(q & 1 ? 0x4FB : 0xC4F, k), 0);
  }
  if (w->age > 9 && w->age < 26) glow_add(f, w->x, w->y, w->z, (26 - w->age) * 22, 0xFFF, GLOW_ROUND, 0);
}

/* OPEN and CLOSE: two rows of teeth that open wide and snap shut. */
static void bite_draw(struct Frame* f, struct Word* w){
  int gap = w->age < 13 ? CM(8) * w->age : w->age < 17 ? CM(24) * (17 - w->age) : 0;
  int k = w->age < 17 ? 16 : fx_max((lasts[GREAT_BITE] - w->age) / 2, 0);
  for (int jaw = -1; jaw <= 1; jaw += 2){
    int colour = dimmed_colour(jaw > 0 ? 0x2CF : 0x55F, k);
    int x0 = CM(-176);
    int y0 = gap + CM(20);
    for (int i = -3; i <= 4; ++i){
      int x1 = CM(44) * i;
      int y1 = gap + CM(84 - i * i * 4);
      int tip = (x0 + x1) / 2 + (jaw > 0 ? 0 : CM(20));
      line(f, w, x0, y0 * jaw, x1, y1 * jaw, 11, colour);
      line(f, w, x0, y0 * jaw, tip, (gap - CM(9)) * jaw, 11, colour);
      line(f, w, tip, (gap - CM(9)) * jaw, x1, y1 * jaw, 11, colour);
      x0 = x1;
      y0 = y1;
    }
  }
}

/* WAKE and SLEEP: two threads of lights wind round each other, up and out. */
static void dream_draw(struct Frame* f, struct Word* w){
  int k = fx_min(fx_min(w->age / 2, (lasts[GREAT_DREAM] - w->age) / 3), 16);
  for (int q = 0; q < 34; ++q){
    int t = (q / 2 * 10 + w->age) % 170;
    int a = w->age * 230 + t * 520 + (q & 1 ? 32768 : 0);
    int r = CM(50) + CM(1) * t;
    int x = w->x + BYDIR(r, fx_cos(a));
    int y = w->y + BYDIR(r, fx_sin(a));
    int z = w->floor + CM(10) + CM(2) * t;
    int faint = fx_min(k, (170 - t) / 4);
    glow_add(f, x, y, z, 80, dimmed_colour(q & 1 ? 0x6F2 : 0xF44, faint), GLOW_ROUND, 0);
    glow_add(f, x, y, z, 24, dimmed_colour(0xFFF, faint), GLOW_ROUND, 0);
  }
}

/* RISE and FALL: three rings of spears run outward through the ground, up and down again. */
static void quake_draw(struct Frame* f, struct Word* w){
  for (int ring = 0; ring < 3; ++ring){
    int age = w->age - ring * 11;
    if (age <= 0 || age >= 40) continue;
    int r = CM(70) + CM(14) * age;
    int high = BYDIR(CM(170), fx_sin(age * 819));
    for (int q = 0; q < 14; ++q){
      int a = q * 4681 + ring * 1560;
      int p[3];
      int e[3];
      p[0] = e[0] = w->x + BYDIR(r, fx_cos(a));
      p[1] = e[1] = w->y + BYDIR(r, fx_sin(a));
      p[2] = w->floor;
      e[2] = w->floor + (q & 1 ? high : high * 2 / 3);
      stroke_light(f, p, e, 16, dimmed_colour(q & 1 ? 0xF94 : 0x37D, fx_min(40 - age, 16)), 0);
    }
  }
}

/* AFTER and BEFORE: a clock whose hand goes round once while time stands still. */
static void stop_draw(struct Frame* f, struct Word* w){
  int k = w->age < 40 ? 16 : fx_max(16 - (w->age - 40) / 6, 8);
  int big = CM(150);
  if (g_stop < 60 && (g_stop >> 3 & 1)) k = 15;
  for (int q = 0; q < 16; ++q){
    int a = q * 4096;
    int b = a + 4096;
    line(f, w, BYDIR(big, fx_cos(a)), BYDIR(big, fx_sin(a)), BYDIR(big, fx_cos(b)), BYDIR(big, fx_sin(b)), 9, dimmed_colour(0xA8F, k));
  }
  for (int q = 0; q < 12; ++q){
    int a = q * 5461;
    int in = q % 3 ? CM(124) : CM(106);
    line(f, w, BYDIR(in, fx_cos(a)), BYDIR(in, fx_sin(a)), BYDIR(CM(138), fx_cos(a)), BYDIR(CM(138), fx_sin(a)), 9, dimmed_colour(0xDD2, k));
  }
  int hand = ANGLE_QUARTER + g_stop * 198;
  line(f, w, 0, 0, BYDIR(CM(118), fx_cos(hand)), BYDIR(CM(118), fx_sin(hand)), 12, dimmed_colour(0xFFF, k));
  line(f, w, 0, 0, 0, CM(70), 18, dimmed_colour(0xDD2, k));
}

void greats_draw(struct Frame* f){
  for (int i = 0; i < WORDS; ++i){
    struct Word* w = &words[i];
    if (!w->age) continue;
    if (w->kind == GREAT_FLASH) flash_draw(f, w);
    else if (w->kind == GREAT_SHATTER) shatter_draw(f, w);
    else if (w->kind == GREAT_BITE) bite_draw(f, w);
    else if (w->kind == GREAT_DREAM) dream_draw(f, w);
    else if (w->kind == GREAT_QUAKE) quake_draw(f, w);
    else stop_draw(f, w);
  }
}
