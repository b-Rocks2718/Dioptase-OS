/* Sparks, smoke, dust, splinters: what glitters and goes out. Nothing here ever changes the course
 * of the game, so it has a chance of its own. Everything lives in the world, not on the road. */
#include "game.h"

#define SPARKS 260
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

void sparks_clear(void){
  for (int i = 0; i < SPARKS; ++i) sparks[i].life = 0;
}

int dimmed(int colour, int k){ return ((colour & 0xF0F) * k >> 4 & 0xF0F) | ((colour & 0xF0) * k >> 4 & 0xF0); }

void spark_new(int x, int y, int z, int vx, int vy, int vz, int life, int size, int colour, int kind){
  struct Spark* s = &sparks[next];
  next = (next + 1) % SPARKS;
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

void sparks_tick(void){
  for (int i = 0; i < SPARKS; ++i){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    s->life -= 1;
    s->x += s->vx;
    s->y += s->vy;
    s->z += s->vz;
    if (s->kind == SPARK_LIGHT || s->kind == SPARK_SPLINTER) s->vz -= 330;
    else if (s->kind == SPARK_SMOKE || s->kind == SPARK_FLOAT) s->vz += 14;
    s->vx = s->vx * 61 / 64;
    s->vy = s->vy * 61 / 64;
  }
}

void sparks_draw(struct Frame* f){
  for (int i = 0; i < SPARKS; ++i){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    int k = s->life * 16 / s->whole;
    if (s->kind == SPARK_LIGHT){
      /* A short stroke along its way. */
      int a[3];
      int b[3];
      a[0] = s->x;
      a[1] = s->y;
      a[2] = s->z;
      b[0] = s->x - s->vx;
      b[1] = s->y - s->vy;
      b[2] = s->z - s->vz;
      stroke_add(f, a, b, s->size, dimmed(s->colour, k));
    } else if (s->kind == SPARK_SMOKE){
      int before = f->glows;
      glow_add(f, s->x, s->y, s->z, s->size * (32 - k) / 16, s->colour, GLOW_SMOKE, 0);
      if (f->glows > before) f->glow[before].thin = (unsigned char)(14 - k * 14 / 16);
    }
    else if (s->kind == SPARK_FLOAT) glow_add(f, s->x, s->y, s->z, s->size, dimmed(s->colour, k), GLOW_ROUND, 0);
    else if (s->kind == SPARK_SPLINTER){
      /* A slat, a piece of wire: a short bar that tumbles. */
      int turn = s->life * (1100 + (i & 7) * 330) + i * 9000 & ANGLE_MASK;
      int along = BYDIR(s->size * CM(1), fx_cos(turn));
      int up = BYDIR(s->size * CM(1), fx_sin(turn));
      int a[3];
      int b[3];
      a[0] = b[0] = s->x;
      a[1] = b[1] = s->y;
      a[i & 1] -= along;
      b[i & 1] += along;
      a[2] = s->z - up;
      b[2] = s->z + up;
      stroke_add(f, a, b, 3 + s->size / 8, k > 4 ? s->colour : dimmed(s->colour, 6 + k * 2));
    }
    else glow_add(f, s->x, s->y, s->z, s->size, s->colour, GLOW_DUST, 0);
  }
}

void burst_new(int* at, struct Car* c, int far){
  static unsigned chance = 0x2F6E2B1; /* of its own, so that nobody drives any differently because of it */
  struct Lie* l = &c->lie;
  /* Half as fast as the car; what flies off ours goes along with us for a moment. */
  int v = (fx_cos(c->course) < 0 ? -c->v : c->v) * (far ? 2 : 3) / 4;
  far = fx_clamp(far, 4, 60);
  for (int i = 0; i < 22; ++i){
    unsigned k = fx_rand(&chance);
    int vx = (int)(k & 0x3FFF) - 0x2000;
    int vy = (int)(k >> 9 & 0x3FFF) - 0x2000;
    spark_new(at[0], at[1], at[2], BYDIR(v, l->ahead[0]) + vx, BYDIR(v, l->ahead[1]) + vy, 1800 + (int)(k >> 19 & 0xFFF),
              26 + i, 6 + far * (3 + (i & 1)), i % 3 ? 0x5BF : 0xDFF, SPARK_LIGHT);
  }
}

void burst_draw(struct Frame* f, int* at, struct Lie* l, int age){
  int k = BURST_BEATS - age;
  int dx = f->scene.cam.x - at[0], dy = f->scene.cam.y - at[1], dz = f->scene.cam.z - at[2];
  int seen = fx_clamp(fx_near_hypot(dx, dy) >> 16, 3, 100);
  /* A little nearer to the eye than the car, whose own body would hide it otherwise. */
  int step = fx_min(seen / 2, 3);
  int x = at[0] + dx / seen * step, y = at[1] + dy / seen * step, z = at[2] + dz / seen * step;
  seen -= step;
  glow_add(f, x, y, z, seen * (12 + k * 2), dimmed(0xBEF, k), GLOW_ROUND, 0);
  for (int i = 0; i < 2; ++i){
    int* d = i ? l->up : l->right;
    int wide = M(seen) / (i ? 200 : 100) * k;
    int a[3];
    int b[3];
    a[0] = x - BYDIR(wide, d[0]);
    a[1] = y - BYDIR(wide, d[1]);
    a[2] = z - BYDIR(wide, d[2]);
    b[0] = x + BYDIR(wide, d[0]);
    b[1] = y + BYDIR(wide, d[1]);
    b[2] = z + BYDIR(wide, d[2]);
    stroke_add(f, a, b, seen * 3 / 2, dimmed(0xDFF, k));
  }
}

void glow_add(struct Frame* f, int x, int y, int z, int size, int colour, int kind, int mirrors){
  if (f->glows >= GLOWS_MAX) return;
  struct Glow* g = &f->glow[f->glows++];
  g->x = x;
  g->y = y;
  g->z = z;
  g->size = (short)size;
  g->colour = (short)colour;
  g->kind = (unsigned char)kind;
  g->over = 0;
  g->mirrors = (unsigned char)mirrors;
  g->thin = 0;
}

void stroke_add(struct Frame* f, int* a, int* b, int size, int colour){
  if (f->strokes >= STROKES_MAX) return;
  struct Stroke* s = &f->stroke[f->strokes++];
  s->x0 = a[0];
  s->y0 = a[1];
  s->z0 = a[2];
  s->x1 = b[0];
  s->y1 = b[1];
  s->z1 = b[2];
  s->size = (short)size;
  s->colour = (short)colour;
  s->over = 0;
  s->spare = 0;
}
