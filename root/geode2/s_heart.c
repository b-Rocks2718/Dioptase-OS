/* The heart of a geode while what guards it sleeps (sand.h).
 *
 * The whole ball is there for its sake, so nobody may take it for one more crystal: it burns in
 * the colour of its hall and beats, the faster the closer one comes, and with every beat lights
 * run to it from the walls. One hears it through the rock before one is there. A hand on it or a
 * blow wakes the guardian, and what it stands on counts as the heart (guard_touch): somebody who
 * digs there first has touched it all the same. Nothing takes it away: without its pillar it
 * hangs in the air, and where it has been lost it comes back.
 *
 * Where a guardian has fallen a pillar of light stands instead, which carries whoever stays in
 * it up under the open sky. */
#include "game.h"
#include "sand.h"
#include "models.h"

#define PILLAR 3                     /* so high it is, at most */
#define LOOK_EVERY 16                /* ticks between two looks for one near by */
#define BEAT_SLOW 100                /* ticks from beat to beat far away, */
#define BEAT_FAST 42                 /* and beside it */
#define BEAT_LASTS 26
#define HEARD_FROM 34                /* blocks */
#define SEEN_FROM 26
#define CLOSE 380000                 /* nearly six blocks: from here a hand reaches it */

static int stands;                   /* there is one near by: its colour + 1 */
static int shines;                   /* or the light that stands where one has been */
static int at_X;                     /* and its place in the world */
static int at_y;
static int at_Z;
static int until_beat;
static int beat;                     /* ticks of a beat that are left */
/* 0x0BGR, as sparks have it. */
static short colours[8] = {0x6E8, 0xF95, 0xFEE, 0x5DF, 0xF7B, 0x55F, 0xDAF, 0xB79};

int heart_holds(int x, int* y, int z){
  int type = world_get(x, *y, z);
  if (type == BLOCK_HEARTSTONE) return 1;
  if (type < BLOCK_CRYSTAL_GREEN || type > BLOCK_CRYSTAL_BLACK) return 0;
  for (int k = 1; k <= PILLAR; ++k){
    if (world_get(x, *y + k, z) != BLOCK_HEARTSTONE) continue;
    *y += k;
    return 1;
  }
  return 0;
}

int heart_near(void){
  if (!stands || guard_awake()) return -1;
  int dx = (at_X - win_x << FIX_SHIFT) + FIX_HALF - pl.x;
  int dz = (at_Z - win_z << FIX_SHIFT) + FIX_HALF - pl.z;
  int ahead = fx_mul(dx, fx_cos(pl.yaw >> 4)) + fx_mul(dz, fx_sin(pl.yaw >> 4));
  int far = fx_near_hypot(dx, dz);
  return far < CLOSE && ahead > far >> 1 && fx_abs(at_y - (pl.y >> FIX_SHIFT)) < 8 ? stands - 1 : -1;
}

int heart_touched(void){
  if (heart_near() < 0) return 0;
  guard_touch(at_X - win_x, at_y, at_Z - win_z);
  return 1;
}

/* Which one is near. Somebody may have dug its pillar away when that still broke it: back with
 * it, as long as its guardian has not been beaten. */
static void look_for_it(void){
  int out[5];
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  stands = 0;
  shines = 0;
  int colour = terra_geode(win_x + px, pl.y >> FIX_SHIFT, win_z + pz, out);
  if (colour < 0) return;
  int x = out[0] - win_x;
  int z = out[2] - win_z;
  if (x < 1 || z < 1 || x > WORLD_W - 2 || z > WORLD_W - 2 || !win_ready(x, z)) return;
  at_X = out[0];
  at_y = out[1];
  at_Z = out[2];
  shines = world_get(x, at_y - 1, z) == BLOCK_VEIL;
  if (shines) return;
  if (world_get(x, at_y, z) != BLOCK_HEARTSTONE){
    if (sb.mode == SB_CREATIVE || sb.beaten >> colour & 1) return;
    set_block(x, at_y, z, BLOCK_HEARTSTONE);
  }
  stands = colour + 1;
}

void heart_clear(void){
  stands = 0;
  shines = 0;
  beat = 0;
  until_beat = 0;
}

void heart_tick(void){
  if (guard_awake()){
    stands = 0;
    shines = 0;
    return;
  }
  if (g_ticks % LOOK_EVERY == 0) look_for_it();
  if (beat > 0) beat -= 1;
  if (shines && g_ticks % 5 == 0){
    /* Up it goes. */
    int a = fx_random(&g_seed, ANGLE_COUNT);
    spark((at_X - win_x << FIX_SHIFT) + FIX_HALF + fx_cos(a) / 3, at_y - PILLAR << FIX_SHIFT, (at_Z - win_z << FIX_SHIFT) + FIX_HALF + fx_sin(a) / 3, 0, 5200, 0, a & 1 ? 0xFFF : 0xDEF, 90, 5);
  }
  if (!stands || --until_beat > 0) return;
  int x = (at_X - win_x << FIX_SHIFT) + FIX_HALF;
  int y = (at_y << FIX_SHIFT) + FIX_HALF;
  int z = (at_Z - win_z << FIX_SHIFT) + FIX_HALF;
  int far = fx_near_hypot(fx_near_hypot(pl.x - x, pl.z - z), pl.y - y) >> FIX_SHIFT;
  if (far > HEARD_FROM) return;
  beat = BEAT_LASTS;
  until_beat = fx_clamp(BEAT_FAST + (far - 3) * 3, BEAT_FAST, BEAT_SLOW);
  audio_effect(SFX_LISTENER_HEART, fx_clamp(250 - far * 6, 40, 230));
  if (far > SEEN_FROM) return;
  for (int i = 0; i < 7; ++i){
    int a = fx_random(&g_seed, ANGLE_COUNT);
    int out = 5 + fx_random(&g_seed, 6);
    int low = fx_random(&g_seed, 5);
    spark_fly(x + fx_cos(a) * out, y + (low - PILLAR) * FIX_ONE, z + fx_sin(a) * out, x, y, z, i & 1 ? 0xFFF : colours[stands - 1], 30 + i * 4);
  }
}

/* A light, a little nearer to the eye than what it belongs to, so that it lies over that. */
static void light(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots++];
  int dx = f->cam.x - x;
  int dy = f->cam.y - y;
  int dz = f->cam.z - z;
  int far = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), FIX_ONE);
  int part = fx_div(fx_min(FIX_ONE, far >> 1), far);
  s->x = x + fx_mul(dx, part);
  s->y = y + fx_mul(dy, part);
  s->z = z + fx_mul(dz, part);
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

#define SHAFT 9                      /* lights over each other in the pillar that leads up */

void heart_draw(struct Frame* f){
  int x = (at_X - win_x << FIX_SHIFT) + FIX_HALF;
  int z = (at_Z - win_z << FIX_SHIFT) + FIX_HALF;
  if ((!stands && !shines) || fx_near_hypot(pl.x - x, pl.z - z) > SEEN_FROM * FIX_ONE) return;
  if (shines){
    int floor = at_y - PILLAR << FIX_SHIFT;
    for (int k = 0; k < SHAFT; ++k) light(f, x, floor + (k * 3 + 1) * FIX_ONE / 2, z, 44 - k * 2, 0xEEF, fx_clamp(5 - k / 2 + (fx_sin(g_ticks * 40 - k * 500 & ANGLE_MASK) >> 15), 1, 6));
    return;
  }
  if (f->models >= DRAWN_MODELS) return;
  int swells = beat > BEAT_LASTS / 2 ? BEAT_LASTS - beat : beat;           /* 0 .. BEAT_LASTS / 2 and back */
  int y = (at_y << FIX_SHIFT) + 3000 + (fx_sin(g_ticks * 24 & ANGLE_MASK) >> 4);
  struct ModelDraw* m = &f->model[f->models++];
  m->model = MODEL_GEODE_HEART;
  m->pose = (short)(stands - 1);
  m->x = x;
  m->y = y - 12000;
  m->z = z;
  m->yaw = (short)(g_ticks * 9 & ANGLE_MASK);
  m->hue = HUE_OWN;
  m->bright = 0;
  y += FIX_HALF;
  light(f, x, y, z, 62 + swells * 6, colours[stands - 1], 2 + swells / 6);
  light(f, x, y, z, 120 + swells * 9, colours[stands - 1], 1 + swells / 9);
}

int heart_lifts(int x, int y, int z){
  int out[5];
  if (terra_geode(win_x + x, y, win_z + z, out) < 0 || out[0] != win_x + x || out[2] != win_z + z) return 0;
  audio_effect(SFX_TRAVEL, 220);
  sand_travel(win_realm, out[0] + 1, 0, out[2] + 1);
  return 1;
}
