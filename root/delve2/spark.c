/* Sparks, dust, rings, flares: what glitters and goes out. Nothing here ever changes the
 * course of the game, so it has its own chance. */
#include "game.h"

#define SPARKS 300
/* One transient particle (light, dust, floating ember, or static mote) in the circular sparks[] pool. */
struct Spark {
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  short life;                        /* ticks left, 0 free */
  short whole;                       /* at first */
  short size;
  short colour;
  short kind;
  short spare;
};
static struct Spark sparks[SPARKS];
static int next;

#define RINGS 12
/* One expanding light ring emitted at sign impacts and events, aged 1..24 ticks. */
struct Ring {
  int x;
  int y;
  int z;
  int size;                          /* units at the end */
  short age;
  short colour;
};
static struct Ring rings[RINGS];

#define FLARES 12
/* One brief fading dynamic light source submitted to the renderer as a glim. */
struct Flare {
  int x;
  int y;
  int z;
  int radius;
  short r;
  short g;
  short b;
  short left;
  short whole;
  short zone;
};
static struct Flare flares[FLARES];

static unsigned glitter = 77;        /* its chance */

void sparks_clear(void){
  for (int i = 0; i < SPARKS; ++i) sparks[i].life = 0;
  for (int i = 0; i < RINGS; ++i) rings[i].age = 0;
  for (int i = 0; i < FLARES; ++i) flares[i].left = 0;
}

int dimmed_colour(int colour, int k){ return ((colour & 0xF0F) * k >> 4 & 0xF0F) | ((colour & 0xF0) * k >> 4 & 0xF0); }

void spark_new(int x, int y, int z, int vx, int vy, int vz, int life, int size, int colour, int kind){
  struct Spark* s = &sparks[next];
  next = (next + 1) % SPARKS;
  s->x = x;
  s->y = y;
  s->z = z;
  s->vx = vx;
  s->vy = vy;
  s->vz = vz;
  s->life = (short)life;
  s->whole = (short)life;
  s->size = (short)size;
  s->colour = (short)colour;
  s->kind = (short)kind;
}

/* A number between -most and most. */
static int about(int most){ return fx_random(&glitter, most * 2 + 1) - most; }

/* Emit a cluster of gravity-affected light sparks flying outward with a slight upward bias. */
void spark_burst(int x, int y, int z, int colour, int count, int speed, int size){
  for (int i = 0; i < count; ++i) spark_new(x, y, z, about(speed), about(speed), about(speed) + speed / 3, 14 + fx_random(&glitter, 26), size, colour, SPARK_LIGHT);
}

/* Emit a cloud of opaque falling dust squares scattered around (x, y, z). */
void dust_burst(int x, int y, int z, int colour, int count, int speed){
  for (int i = 0; i < count; ++i) spark_new(x + about(9000), y + about(9000), z + about(6000), about(speed), about(speed), fx_random(&glitter, speed), 20 + fx_random(&glitter, 24), 4 + fx_random(&glitter, 6), colour, SPARK_DUST);
}

void ring_burst(int x, int y, int z, int colour, int size){
  int k = 0;
  /* A free one, or else the oldest. */
  for (int i = 0; i < RINGS; ++i) if (rings[k].age && (!rings[i].age || rings[i].age > rings[k].age)) k = i;
  rings[k].x = x;
  rings[k].y = y;
  rings[k].z = z;
  rings[k].size = size;
  rings[k].age = 1;
  rings[k].colour = (short)colour;
}

void flare(int x, int y, int z, int radius, int r, int g, int b, int ticks, int zone){
  int k = 0;
  for (int i = 0; i < FLARES; ++i) if (flares[i].left < flares[k].left) k = i;
  struct Flare* a = &flares[k];
  a->x = x;
  a->y = y;
  a->z = z;
  a->radius = radius;
  a->r = (short)r;
  a->g = (short)g;
  a->b = (short)b;
  a->left = (short)ticks;
  a->whole = (short)ticks;
  a->zone = (short)zone;
}

/* Advance all active sparks, expanding rings, and fading flares by one tick. */
void sparks_tick(void){
  for (int i = 0; i < SPARKS; ++i){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    s->life -= 1;
    s->x += s->vx;
    s->y += s->vy;
    s->z += s->vz;
    if (s->kind == SPARK_STAY) continue;
    s->vx = s->vx * 31 / 32;
    s->vy = s->vy * 31 / 32;
    s->vz -= s->kind == SPARK_LIGHT ? 90 : s->kind == SPARK_DUST ? 210 : -40;
  }
  for (int i = 0; i < RINGS; ++i) if (rings[i].age && ++rings[i].age > 24) rings[i].age = 0;
  for (int i = 0; i < FLARES; ++i) if (flares[i].left) flares[i].left -= 1;
}

void glow_add(struct Frame* f, int x, int y, int z, int size, int colour, int kind, int over){
  if (f->glows >= GLOWS_MAX) return;
  struct Glow* g = &f->glow[f->glows++];
  g->x = x;
  g->y = y;
  g->z = z;
  g->size = (short)size;
  g->colour = (short)colour;
  g->kind = (unsigned char)kind;
  g->over = (unsigned char)over;
}

/* Each lick is four glows on their way up it, evenly spaced, so that it never stops climbing.
 * The first one stands in the middle and is the tallest. A picture already full of light gets
 * fewer of them, for there is room for so many glows and no more; and so does a fire right
 * before the eye, where every glow covers a good part of the picture. */
void flames_draw(struct Frame* f, int x, int y, int z, int wide, int high, int licks, int seed){
  int root = fx_clamp(TO_UNITS(high) / 3, 8, 90);
  int near = fx_near_hypot(f->scene.cam.x - x, f->scene.cam.y - y) < M(3);
  if (near || f->glows > GLOWS_MAX / 2) licks = (licks + 1) / 2;
  for (int q = 0; q < licks; ++q){
    int a = q * 25033 + seed * 9001;
    int r = q ? wide * (q % 3 + 2) / 5 : 0;
    int tall = q ? high * (8 - q % 3) / 10 : high;
    int foot_x = x + BYDIR(r, fx_cos(a));
    int foot_y = y + BYDIR(r, fx_sin(a));
    for (int j = 0; j < 4; ++j){
      int up = (g_ticks * 2 + j * 16 + q * 23 + seed * 7) & 63;
      int sway = fx_sin(g_ticks * 700 + q * 11000 + seed * 5000 + up * 500) * up >> 8;
      int colour = up < 14 ? 0x6EF : up < 32 ? 0x2AF : up < 48 ? 0x06F : 0x03B;
      glow_add(f, foot_x + sway, foot_y - sway, z + tall / 64 * up, root * (80 - up) / 80, colour, GLOW_ROUND, 0);
    }
  }
}

void glim_add(struct Frame* f, int x, int y, int z, int radius, int r, int g, int b, int zone){
  if (f->scene.nglim >= GLIMS_MAX || r + g + b < 12) return;
  struct Glim* l = &f->scene.glim[f->scene.nglim++];
  l->x = x;
  l->y = y;
  l->z = z;
  l->radius = radius;
  l->r = (short)r;
  l->g = (short)g;
  l->b = (short)b;
  l->zone = (short)zone;
}

/* Submit active sparks, rings, and flares to the frame as glows and glims. */
void sparks_draw(struct Frame* f){
  for (int i = 0; i < SPARKS; ++i){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    int fade = s->life * 24 / s->whole;
    glow_add(f, s->x, s->y, s->z, s->size, s->kind == SPARK_DUST ? s->colour : dimmed_colour(s->colour, fx_min(fade, 16)), s->kind == SPARK_DUST ? GLOW_DUST : s->size > 12 ? GLOW_ROUND : GLOW_SPARK, 0);
  }
  for (int i = 0; i < RINGS; ++i){
    struct Ring* r = &rings[i];
    if (r->age) glow_add(f, r->x, r->y, r->z, 8 + r->size * r->age / 24, dimmed_colour(r->colour, 16 - r->age * 15 / 24), GLOW_RING, 0);
  }
  for (int i = 0; i < FLARES; ++i){
    struct Flare* a = &flares[i];
    if (!a->left) continue;
    int k = a->left * 256 / a->whole;
    glim_add(f, a->x, a->y, a->z, a->radius, a->r * k >> 8, a->g * k >> 8, a->b * k >> 8, a->zone);
  }
}
