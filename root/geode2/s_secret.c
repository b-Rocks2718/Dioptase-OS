/* What nobody tells anybody (sand.h): four things that happen to whoever tries them out.
 *
 * All eight bells struck one after the other, up the scale or in the order in which one makes
 * them, bring flowers at once and northern lights for as long as it is dark. A root that grows among eight lamps
 * becomes a tree with shining leaves. The violet bell rung by night from very high up calls
 * down stars. A bell with crystals of all eight colours around it sounds them all, and whoever
 * hears that is well again.
 *
 * They come from the free play this game had before it was an endless world. */
#include "game.h"
#include "sand.h"

#define NOTES 8
static short hues[NOTES] = {0x8E5, 0xFB5, 0xFEE, 0x5DF, 0xF6B, 0x45F, 0xDCF, 0xEFF};

#define NOTE_TIME 720                /* ticks until the next note has to sound */
/* The bells from the deepest to the highest, and in the order of their numbers, which is a tune. */
static unsigned char tunes[2][NOTES] = {{7, 5, 6, 0, 4, 1, 3, 2}, {0, 1, 2, 3, 4, 5, 6, 7}};
static int melody[2];                /* so many notes of each have come */
static int melody_left;
#define AURORA_TIME 14400            /* as long as a night */
#define AURORA_COMES 300             /* ticks until it is there, and until it is gone */
static int aurora;                   /* what is left of it; it goes on by night only */

#define CHORUS_PACE 9
static int chorus;                   /* the note that comes next, 1 .. NOTES; 0: none */
static int chorus_time;
static int chorus_X;                 /* in the world: the window may move */
static int chorus_y;
static int chorus_Z;

#define STARS_MAX 6
#define HIGH_ENOUGH 100              /* blocks: a mountain, or a rock in the sky */
struct Falling {
  short yaw;
  short high;                        /* over the horizon, ANGLE_COUNT to the turn */
  short pace;
  short left;                        /* ticks */
};
static struct Falling stars[STARS_MAX];

void secret_clear(void){
  melody[0] = 0;
  melody[1] = 0;
  aurora = 0;
  chorus = 0;
  for (int i = 0; i < STARS_MAX; ++i) stars[i].left = 0;
}

/* Flowers on all grass around a place. */
static void bloom(int x, int y, int z){
  edit_begin();
  for (int dz = -6; dz <= 6; ++dz) for (int dx = -6; dx <= 6; ++dx){
    if (dx * dx + dz * dz > 40 || fx_random(&g_seed, 3) == 0) continue;
    for (int k = 3; k >= -4; --k){
      int ground = world_get(x + dx, y + k - 1, z + dz);
      if (world_get(x + dx, y + k, z + dz) != BLOCK_AIR || (ground != BLOCK_GRASS && ground != BLOCK_MEADOW && ground != BLOCK_MOSS && ground != BLOCK_PETALGRASS)) continue;
      set_block(x + dx, y + k, z + dz, BLOCK_FLOWERS);
      break;
    }
  }
  edit_end();
}

void secret_bell(int pitch, int x, int y, int z){
  if (pitch < 0 || pitch >= NOTES) return;
  int fx = (x << FIX_SHIFT) + FIX_HALF;
  int fz = (z << FIX_SHIFT) + FIX_HALF;
  int whole = 0;
  for (int i = 0; i < 2; ++i){
    melody[i] = pitch == tunes[i][melody[i]] ? melody[i] + 1 : pitch == tunes[i][0];
    if (melody[i] < NOTES) continue;
    melody[i] = 0;
    whole = 1;
  }
  melody_left = NOTE_TIME;
  if (whole){
    aurora = AURORA_TIME;
    audio_moment(MOMENT_HEART, 0);
    for (int k = 0; k < NOTES; ++k) spark_burst(fx, y + 1 << FIX_SHIFT, fz, hues[k], 12, 5200 + k * 450, 7);
    bloom(x, y, z);
  }
  if (chorus) return;
  int colours = 0;
  for (int dy = -3; dy <= 3; ++dy) for (int dz = -5; dz <= 5; ++dz) for (int dx = -5; dx <= 5; ++dx){
    int type = world_get(x + dx, y + dy, z + dz);
    if (type >= BLOCK_CRYSTAL_GREEN && type <= BLOCK_CRYSTAL_BLACK) colours |= 1 << (type - BLOCK_CRYSTAL_GREEN);
  }
  if (colours != 255) return;
  chorus = 1;
  chorus_time = 12;
  chorus_X = win_x + x;
  chorus_y = y;
  chorus_Z = win_z + z;
}

static int is_lamp(int type){ return type == BLOCK_LANTERN || type == BLOCK_LAMP_ON || type == BLOCK_LAMP_POST || (type >= BLOCK_LAMP_GREEN && type <= BLOCK_LAMP_BLACK); }

void secret_root(int x, int y, int z){
  int lamps = 0;
  if (y > WORLD_H - 18) return;
  for (int dy = -4; dy <= 6; ++dy) for (int dz = -7; dz <= 7; ++dz) for (int dx = -7; dx <= 7; ++dx) lamps += is_lamp(world_get(x + dx, y + dy, z + dz));
  if (lamps < NOTES || world_get(x, y + 1, z) != BLOCK_AIR || world_get(x, y + 6, z) != BLOCK_AIR) return;
  edit_begin();
  for (int k = 1; k <= 10; ++k) if (world_get(x, y + k, z) == BLOCK_AIR) set_block(x, y + k, z, BLOCK_PALEWOOD);
  for (int k = 7; k <= 13; ++k){
    int r = k == 13 ? 2 : k > 10 ? 3 : 4;
    for (int dz = -r; dz <= r; ++dz) for (int dx = -r; dx <= r; ++dx){
      if (dx * dx + dz * dz > r * r + 1 || world_get(x + dx, y + k, z + dz) != BLOCK_AIR) continue;
      set_block(x + dx, y + k, z + dz, (dx + dz + k) & 3 ? BLOCK_BLOSSOM : BLOCK_GLOW_LEAVES);
    }
  }
  for (int d = 0; d < 4; ++d) for (int k = 6; k > 3 + (d & 1); --k){
    if (world_get(x + dir_x[d] * 3, y + k, z + dir_z[d] * 3) == BLOCK_AIR) set_block(x + dir_x[d] * 3, y + k, z + dir_z[d] * 3, BLOCK_GLOWVINE);
  }
  edit_end();
  audio_moment(MOMENT_FOUND, 0);
  spark_burst((x << FIX_SHIFT) + FIX_HALF, y + 8 << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, 0xDF8, 48, 6000, 7);
}

void secret_call(void){
  if (win_realm != SB_SURFACE || pl.y < HIGH_ENOUGH << FIX_SHIFT || sky_night() < 160) return;
  for (int i = 0; i < STARS_MAX; ++i){
    stars[i].yaw = (short)((pl.yaw >> 4) + i * 150 - 375 + fx_random(&g_seed, 90) & ANGLE_MASK);
    stars[i].high = (short)(420 + fx_random(&g_seed, 300));
    stars[i].pace = (short)(i & 1 ? 5 + i : -5 - i);
    stars[i].left = (short)(60 + i * 38);                                /* one after the other */
  }
}

void secret_tick(void){
  if (melody_left > 0 && --melody_left == 0){
    melody[0] = 0;
    melody[1] = 0;
  }
  if (aurora > 0 && sky_night() > 60) aurora -= 1;
  for (int i = 0; i < STARS_MAX; ++i) if (stars[i].left > 0) stars[i].left -= 1;
  if (!chorus || --chorus_time > 0) return;
  int x = (chorus_X - win_x << FIX_SHIFT) + FIX_HALF;
  int z = (chorus_Z - win_z << FIX_SHIFT) + FIX_HALF;
  sound_at(SFX_BELL_0 + chorus - 1, x, chorus_y << FIX_SHIFT, z, 210);
  spark_burst(x, chorus_y + 1 << FIX_SHIFT, z, hues[chorus - 1], 16, 4600, 7);
  chorus_time = CHORUS_PACE;
  chorus += 1;
  if (chorus <= NOTES) return;
  chorus = 0;
  if (fx_near_hypot(pl.x - x, pl.z - z) < 20 * FIX_ONE && !pl.lost) sb.health = sb.most;
}

/* A light in the sky, by two angles. */
static void up_there(struct Frame* f, int yaw, int high, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX || glow <= 0) return;
  struct Spot* s = &f->spot[f->spots++];
  int far = (g_lighting->view_dist >> FIX_SHIFT) - 5;
  int flat = fx_cos(high & ANGLE_MASK);
  s->x = f->cam.x + fx_mul(fx_cos(yaw & ANGLE_MASK), flat) * far;
  s->y = f->cam.y + fx_sin(high & ANGLE_MASK) * far;
  s->z = f->cam.z + fx_mul(fx_sin(yaw & ANGLE_MASK), flat) * far;
  s->size = (short)(size * far / 95);
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

#define FOLDS 24                     /* pieces of a curtain of the northern lights, from one end to the other */
#define CURTAINS 2
#define NORTH 3072
static short curtain_colours[4] = {0x7E5, 0xAC4, 0xC74, 0x935};     /* and its colours, from the hem up */

/* Two curtains across the north that wave slowly, bright at the hem. The pieces are soft and lie
 * over one another, so that no piece is seen. */
static void draw_aurora(struct Frame* f){
  int strong = fx_min(fx_min(aurora, AURORA_TIME - aurora) * 256 / AURORA_COMES, 256) * fx_clamp(sky_night() * 2 - 120, 0, 256) >> 8;
  if (strong < 40) return;
  for (int c = 0; c < CURTAINS; ++c) for (int i = 0; i < FOLDS; ++i){
    int fold = fx_sin(i * 340 + g_ticks * 3 + c * 1500 & ANGLE_MASK);
    int yaw = NORTH + (i - FOLDS / 2) * 46 + c * 210 - 80 + (fold >> 11);
    int hem = 300 + c * 190 + (fx_sin(i * 170 + g_ticks * 2 + c * 900 & ANGLE_MASK) >> 10);
    /* The ends of it are faint, and light runs along. */
    int light = strong * fx_min(fx_min(i + 1, FOLDS - i) * 42, 256) >> 8;
    light = light * (200 + (fx_sin(i * 290 - g_ticks * 7 & ANGLE_MASK) >> 10)) >> 8;
    int rows = c ? 3 : 4;
    for (int k = 0; k < rows; ++k) up_there(f, yaw + k * 6, hem + k * 56, 270 - (k == 0) * 90, curtain_colours[k], light * (k ? 5 - k : 5) + 60 >> 8);
  }
}

void secret_draw(struct Frame* f){
  if (aurora > 0 && win_realm == SB_SURFACE) draw_aurora(f);
  for (int i = 0; i < STARS_MAX; ++i){
    struct Falling* s = &stars[i];
    if (!s->left || s->left > 50) continue;
    int t = 50 - s->left;
    for (int k = 0; k < 7; ++k) if (t - k > 0) up_there(f, s->yaw + (t - k) * s->pace, s->high - (t - k) * 4, 72 - k * 8, k ? 0xFED : 0xFFF, 8 - k);
  }
}
