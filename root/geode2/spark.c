/* Sparks, dust and lights that fly: small things that only the eye notices (game.h). */
#include "game.h"

#define SPARKS_MAX 420
#define STAR_TICKS 170               /* a star falls for so long */
struct Spark {
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int to_x;                          /* where a flying light is going */
  int to_y;
  int to_z;
  short life;                        /* ticks left; 0: a free place */
  short whole;                       /* and at the beginning */
  short colour;
  unsigned char glow;                /* 0 dust, else how much it shines */
  unsigned char flies;               /* FLIES_* */
};
#define FLIES_NOT 0
#define FLIES_LIGHT 1                /* a light on its way */
#define FLIES_CALL 2                 /* a great one that is seen from afar */
#define FLIES_STAR 3                 /* a star that falls out of the sky */
#define FLIES_TRACE 4                /* what it leaves behind it hangs there and fades */
#define FLIES_REMINDER 5             /* the arc of a call, without its sound */
#define FLIES_WAY 6                  /* straight on, for it shows where something is */
static struct Spark sparks[SPARKS_MAX];
static int next_place;
/* Which sparks there are and when one arrives is only for the eye: it may differ between two
 * machines, or be another when some of them had no room. So what a spark itself sets off
 * must not touch the random numbers of the game. */
static unsigned own_seed = 1;

void sparks_clear(void){
  for (int i = 0; i < SPARKS_MAX; ++i) sparks[i].life = 0;
}

void sparks_shift(int dx, int dz){
  for (int i = 0; i < SPARKS_MAX; ++i){
    sparks[i].x -= dx << FIX_SHIFT;
    sparks[i].z -= dz << FIX_SHIFT;
    sparks[i].to_x -= dx << FIX_SHIFT;
    sparks[i].to_z -= dz << FIX_SHIFT;
    /* A light on its way keeps where it has begun in its velocity. */
    if (!sparks[i].flies || sparks[i].flies == FLIES_TRACE) continue;
    sparks[i].vx -= dx << FIX_SHIFT;
    sparks[i].vz -= dz << FIX_SHIFT;
  }
}

/* A place for one more; the oldest give way. */
static struct Spark* place_for(void){
  for (int k = 0; k < 16; ++k){
    next_place = (next_place + 1) % SPARKS_MAX;
    if (sparks[next_place].life == 0) break;
  }
  return &sparks[next_place];
}

/* Spawn a short-lived particle; glow 0 falls as dust, while nonzero values glow and damp smoothly in air. */
void spark(int x, int y, int z, int vx, int vy, int vz, int colour, int life, int glow){
  struct Spark* s = place_for();
  s->x = x;
  s->y = y;
  s->z = z;
  s->vx = vx;
  s->vy = vy;
  s->vz = vz;
  s->colour = (short)colour;
  s->life = (short)life;
  s->whole = (short)life;
  s->glow = (unsigned char)glow;
  s->flies = FLIES_NOT;
}

/* Emit a spherical burst of particles using a caller-chosen PRNG seed so purely cosmetic arrivals do not perturb g_seed. */
static void burst(unsigned* seed, int x, int y, int z, int colour, int count, int speed, int glow){
  for (int i = 0; i < count; ++i){
    int a = fx_random(seed, ANGLE_COUNT);
    int b = fx_random(seed, 2048) - 1024;
    int v = speed / 2 + fx_random(seed, speed / 2 + 1);
    int level = fx_mul(fx_cos(b), v);
    spark(x, y, z, fx_mul(fx_cos(a), level), fx_mul(fx_sin(b), v), fx_mul(fx_sin(a), level), colour, 20 + fx_random(seed, 30), glow);
  }
}

void spark_burst(int x, int y, int z, int colour, int count, int speed, int glow){ burst(&g_seed, x, y, z, colour, count, speed, glow); }

void spark_fly(int x, int y, int z, int to_x, int to_y, int to_z, int colour, int ticks){
  struct Spark* s = place_for();
  s->x = x;
  s->y = y;
  s->z = z;
  /* Where it has begun is kept in the velocity. */
  s->vx = x;
  s->vy = y;
  s->vz = z;
  s->to_x = to_x;
  s->to_y = to_y;
  s->to_z = to_z;
  s->colour = (short)colour;
  s->life = (short)ticks;
  s->whole = (short)ticks;
  s->glow = 8;
  s->flies = FLIES_LIGHT;
}

void spark_way(int x, int y, int z, int to_x, int to_y, int to_z, int colour, int ticks){
  spark_fly(x, y, z, to_x, to_y, to_z, colour, ticks);
  sparks[next_place].flies = FLIES_WAY;
}

void spark_call(int x, int y, int z, int to_x, int to_y, int to_z, int colour){
  int far = fx_near_hypot(fx_near_hypot(to_x - x, to_z - z), to_y - y) >> FIX_SHIFT;
  spark_fly(x, y, z, to_x, to_y, to_z, colour, 90 + far * 3);
  sparks[next_place].flies = FLIES_CALL;
}

/* Keep the trajectory and silhouette of a guiding light on its later trips. */
void spark_reminder(int x, int y, int z, int to_x, int to_y, int to_z, int colour){
  spark_call(x, y, z, to_x, to_y, to_z, colour);
  sparks[next_place].flies = FLIES_REMINDER;
}

/* Both kinds of call are visible to the guide and leave a luminous trail. */
static int is_call(struct Spark* s){
  return s->flies == FLIES_CALL || s->flies == FLIES_REMINDER;
}

void spark_star(int x, int y, int z, int to_x, int to_y, int to_z, int colour){
  spark_fly(x, y, z, to_x, to_y, to_z, colour, STAR_TICKS);
  sparks[next_place].flies = FLIES_STAR;
}

/* A piece of the light that a falling star leaves in the air. */
void spark_trace(int x, int y, int z, int colour, int life){
  spark(x, y, z, 0, 0, 0, colour, life, 8);
  sparks[next_place].flies = FLIES_TRACE;
}

/* A star gathers speed all the way down, in a straight line. */
static void star_tick(struct Spark* s){
  int t = (s->whole - s->life) * 256 / s->whole;
  int part = t * t / 256;
  s->x = s->vx + ((s->to_x - s->vx) >> 8) * part;
  s->y = s->vy + ((s->to_y - s->vy) >> 8) * part;
  s->z = s->vz + ((s->to_z - s->vz) >> 8) * part;
  int x = s->x;
  int y = s->y;
  int z = s->z;
  int colour = s->colour;
  if (s->life > 0){
    if (s->life & 1) spark_trace(x, y, z, colour, 70);
    return;
  }
  /* Its own place is free from now on, and the first that is taken again. */
  burst(&own_seed, x, y, z, colour, 30, 5000, 7);
  for (int i = 0; i < 4; ++i) spark_trace(x, y + i * 2 * FIX_ONE, z, colour, 150 - i * 20);
  sound_at(SFX_CALL_LAND, x, y, z, 215);
}

/* Where the great light is that is on its way, and where to. Returns 0 if there is none.
 * For programs that tell people what is to be seen. */
int spark_calling(int* at, int* to){
  for (int i = 0; i < SPARKS_MAX; ++i){
    struct Spark* s = &sparks[i];
    if (s->life == 0 || (!is_call(s) && s->flies != FLIES_STAR)) continue;
    at[0] = s->x;
    at[1] = s->y;
    at[2] = s->z;
    to[0] = s->to_x;
    to[1] = s->to_y;
    to[2] = s->to_z;
    return 1;
  }
  return 0;
}

void sparks_tick(void){
  for (int i = 0; i < SPARKS_MAX; ++i){
    struct Spark* s = &sparks[i];
    if (s->life == 0) continue;
    s->life -= 1;
    if (s->flies == FLIES_TRACE) continue;
    if (s->flies == FLIES_STAR){
      star_tick(s);
      continue;
    }
    if (s->flies){
      /* In an arc, a quarter of the way high at the most 12 blocks, swaying. */
      int t = (s->whole - s->life) * 256 / s->whole;
      int smooth = t * t / 256 * (768 - 2 * t) / 256;
      int dx = s->to_x - s->vx;
      int dy = s->to_y - s->vy;
      int dz = s->to_z - s->vz;
      int straight = s->flies == FLIES_WAY;
      int high = straight ? 0 : fx_min(fx_near_hypot(dx, dz) >> 2, 12 << FIX_SHIFT);
      int sway = straight ? 3 : 1;
      s->x = s->vx + (dx >> 8) * smooth + (fx_sin(s->life * 40 + i * 700) >> sway);
      s->z = s->vz + (dz >> 8) * smooth + (fx_cos(s->life * 31 + i * 500) >> sway);
      s->y = s->vy + (dy >> 8) * smooth + (high >> 8) * (t * (256 - t) >> 6);
      if (is_call(s)){
        /* Something great stands in the middle of every world: round it, on the nearer side. */
        int out = fx_mul(s->vx + dx / 2 - (120 << FIX_SHIFT), -dz >> 8) + fx_mul(s->vz + dz / 2 - (120 << FIX_SHIFT), dx >> 8) < 0 ? -1 : 1;
        int bend = (t * (256 - t) >> 6) * out;
        s->x -= (dz >> 11) * bend;
        s->z += (dx >> 11) * bend;
        s->y += (high >> 8) * (t * (256 - t) >> 7);
        if (s->life == 0){
          /* Its own place is free from now on, and the first that is taken again. */
          if (s->flies == FLIES_CALL) sound_at(SFX_CALL_LAND, s->to_x, s->to_y, s->to_z, 195);
          burst(&own_seed, s->to_x, s->to_y, s->to_z, s->colour, 30, 5000, 7);
          continue;
        }
        spark(s->x, s->y, s->z, 0, -500, 0, s->life & 1 ? 0xFFF : s->colour, 60, 7);
      }
      else if (s->life % 5 == 0) spark(s->x, s->y, s->z, 0, -200, 0, s->colour, 26, 3);
      continue;
    }
    s->x += s->vx;
    s->y += s->vy;
    s->z += s->vz;
    if (s->glow == 0){
      s->vy -= GRAVITY_DUST;
      if (g_blocks[world_get(s->x >> FIX_SHIFT, s->y >> FIX_SHIFT, s->z >> FIX_SHIFT)].flags & BF_SOLID) s->life = 0;
    } else {
      s->vx -= s->vx >> 5;
      s->vy -= s->vy >> 5;
      s->vz -= s->vz >> 5;
    }
  }
}

void sparks_draw(struct Frame* f){
  for (int i = 0; i < SPARKS_MAX && f->spots < SPOTS_MAX - 40; ++i){
    struct Spark* s = &sparks[i];
    if (s->life == 0) continue;
    struct Spot* p = &f->spot[f->spots];
    f->spots += 1;
    p->x = s->x;
    p->y = s->y;
    p->z = s->z;
    p->colour = s->colour;
    p->over = 0;
    if (s->flies == FLIES_TRACE){
      p->size = (short)(6 + s->life * 60 / 70);
      p->glow = 6;
    } else if (s->flies){
      p->size = (short)(s->flies == FLIES_STAR ? 190 : is_call(s) ? 56 : s->flies == FLIES_WAY ? 6 : 10);
      if (s->flies != FLIES_LIGHT && s->flies != FLIES_WAY) p->colour = 0xFFF;
      p->glow = 8;
    } else if (s->glow){
      p->size = (short)(2 + s->life * 5 / s->whole);
      p->glow = s->glow;
    } else {
      p->size = 1;
      p->glow = 0;
    }
  }
}
