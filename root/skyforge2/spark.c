/* What is seen and gone: clouds of dust, grains, spray, sparks; and the small helpers with which every part of the game puts
 * something into the picture (spark.h). */
#include "spark.h"
#include "wind.h"
#include "land.h"

#define SPARKS 340
/* One small thing in the air. */
struct Spark {
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  short life;                        /* beats left, 0 free */
  short whole;                       /* at first */
  short size;
  short colour;
  short kind;
  short spare;
};
static struct Spark sparks[SPARKS];
static int next;
static unsigned chance = 12345;

int spark_random(int n){ return fx_random(&chance, n); }
int spark_about(int n){ return fx_random(&chance, 2 * n + 1) - n; }

void sparks_clear(void){
  for (int i = 0; i < SPARKS; ++i) sparks[i].life = 0;
}

void spark_new(int x, int y, int z, int vx, int vy, int vz, int life, int size, int colour, int kind){
  struct Spark* s = &sparks[next];
  next = next + 1 < SPARKS ? next + 1 : 0;
  s->x = x;
  s->y = y;
  s->z = z;
  s->vx = vx;
  s->vy = vy;
  s->vz = vz;
  s->life = s->whole = (short)life;
  s->size = (short)size;
  s->colour = (short)colour;
  s->kind = (short)kind;
}

void spark_burst(int x, int y, int z, int fast, int many, int life, int size, int colour, int kind){
  while (many-- > 0){
    int yaw = spark_random(65536), v = fast / 4 + spark_random(fast * 3 / 4 + 1);
    spark_new(x, y, z, BYDIR(v, fx_cos(yaw)), BYDIR(v, fx_sin(yaw)), spark_random(v + fast / 2 + 1), life * 3 / 4 + spark_random(life / 2 + 1),
              size * 3 / 4 + spark_random(size / 2 + 1), colour, kind);
  }
}

/* Smoke takes the wind and grows, what is heavy falls, light hangs a little longer. */
void sparks_beat(void){
  int wx = BYDIR(g_wind.speed / 60, fx_cos(g_wind.yaw)), wy = BYDIR(g_wind.speed / 60, fx_sin(g_wind.yaw));
  for (int i = 0; i < SPARKS; ++i){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    s->life -= 1;
    s->x += s->vx;
    s->y += s->vy;
    s->z += s->vz;
    if (s->kind == SPARK_PUFF){
      /* It takes the wind's speed. */
      s->vx += (wx - s->vx) >> 5;
      s->vy += (wy - s->vy) >> 5;
      s->vz -= s->vz >> 5;
      s->size = (short)fx_min(s->size + (s->size >> 6) + 4, 9000);
    } else if (s->kind == SPARK_BLOWN){
      s->vx += (wx * 2 - s->vx) >> 4;
      s->vy += (wy * 2 - s->vy) >> 4;
    } else {
      s->vz -= s->kind == SPARK_GRAIN || s->kind == SPARK_SPRAY ? 260 : s->kind == SPARK_LIGHT ? 90 : -20;
      s->vx = s->vx * 62 / 64;
      s->vy = s->vy * 62 / 64;
    }
  }
}

/* Into the list of this picture; when that is full it is left out. */
void glow_add(struct Frame* f, int x, int y, int z, int size, int colour, int kind){
  if (f->glows >= GLOWS_MAX) return;
  struct Glow* g = &f->glow[f->glows++];
  g->x = x;
  g->y = y;
  g->z = z;
  g->size = (short)size;
  g->colour = (short)colour;
  g->kind = (unsigned char)kind;
  g->over = 0;
  g->thin = 0;
  g->spare = 0;
}

struct Stroke* stroke_add(struct Frame* f, int* a, int* b, int size0, int size1, int colour, int kind){
  static struct Stroke none;
  struct Stroke* s = f->strokes < STROKES_MAX ? &f->stroke[f->strokes++] : &none;
  s->x0 = a[0];
  s->y0 = a[1];
  s->z0 = a[2];
  s->x1 = b[0];
  s->y1 = b[1];
  s->z1 = b[2];
  s->size0 = (short)size0;
  s->size1 = (short)size1;
  s->colour = (short)colour;
  s->kind = (unsigned char)kind;
  s->thin = 0;
  return s;
}

struct FigureDraw* figure_add(struct Frame* f, int fig, int pose, int x, int y, int z){
  static struct FigureDraw none;
  struct FigureDraw* d = f->figures < DRAWN_FIGURES ? &f->figure[f->figures++] : &none;
  d->fig = (short)fig;
  d->pose = d->pose2 = (short)pose;
  d->mix = 0;
  d->x = x;
  d->y = y;
  d->z = z;
  figure_turn(d, 0, 0, 0);
  d->scale = 256;
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 0;
  d->lamps = 0;
  d->parts = 0;
  d->casts = 1;
  return d;
}

void figure_turn(struct FigureDraw* d, int yaw, int pitch, int roll){
  int cy = fx_cos(yaw), sy = fx_sin(yaw), cp = fx_cos(pitch), sp = fx_sin(pitch), cr = fx_cos(roll), sr = fx_sin(roll);
  int r[3], u[3];
  r[0] = sy;
  r[1] = -cy;
  r[2] = 0;
  u[0] = -(cy * sp >> 14);
  u[1] = -(sy * sp >> 14);
  u[2] = cp;
  d->ahead[0] = (short)(cy * cp >> 14);
  d->ahead[1] = (short)(sy * cp >> 14);
  d->ahead[2] = (short)sp;
  for (int i = 0; i < 3; ++i){
    d->right[i] = (short)((r[i] * cr - u[i] * sr) >> 14);
    d->up[i] = (short)((u[i] * cr + r[i] * sr) >> 14);
  }
}

int in_sight(struct Frame* f, int x, int y, int z, int reach, int* far){
  struct Camera* c = &f->cam;
  int dx = (x - c->x) >> 12, dy = (y - c->y) >> 12, dz = (z - c->z) >> 12;         /* 1/16 m */
  int ahead = (dx * c->ahead[0] + dy * c->ahead[1] + dz * c->ahead[2]) >> 14;
  int aside = (dx * c->right[0] + dy * c->right[1] + dz * c->right[2]) >> 14;
  int up = (dx * c->up[0] + dy * c->up[1] + dz * c->up[2]) >> 14;
  int r = (reach >> 12) + 16;
  if (far) *far = fx_max(ahead, 1) << 12;
  if (ahead < -r) return 0;
  /* The picture is 320 x 236 at `focal`; a little more to be safe. */
  return fx_abs(aside) - r <= (ahead + r) * (VIEW_W / 2 + 8) / c->focal && fx_abs(up) - r <= (ahead + r) * (VIEW_H / 2 + 8) / c->focal;
}

/* Most sparks are glows; light ones grow dark towards their end, smoke gets thinner. */
void sparks_draw(struct Frame* f){
  for (int i = 0; i < SPARKS; ++i){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    int age = s->whole - s->life;
    if (s->kind == SPARK_PUFF){
      if (f->glows >= GLOWS_MAX) continue;
      glow_add(f, s->x, s->y, s->z, s->size, s->colour, GLOW_PUFF);
      int thin = 3 + age * 13 / fx_max(s->whole, 1);
      if (age < 3) thin += 4 - age;
      f->glow[f->glows - 1].thin = (unsigned char)fx_min(thin, 16);
      continue;
    }
    int colour = s->colour, kind = s->kind == SPARK_LIGHT || s->kind == SPARK_FLOAT ? GLOW_ROUND : GLOW_GRAIN;
    if (kind == GLOW_ROUND){
      int k = fx_min(16, s->life * 24 / fx_max(s->whole, 1));
      colour = ((colour & 0xF0F) * k >> 4 & 0xF0F) | ((colour & 0xF0) * k >> 4 & 0xF0);
    }
    glow_add(f, s->x, s->y, s->z, s->size, colour, kind);
  }
}
