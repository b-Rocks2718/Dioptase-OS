/* The island (game.h): where the game begins, and to which one comes back.
 *
 * Its sky is the map of the game. Seven signs of stars stand in it, each over the place
 * where the way to its world begins. In the first minutes they go out one after another,
 * and with each goes its voice in the music and a part of the light. When the heart of a
 * world burns again, its sign comes back. The wheel over the tower's door says the same
 * in stone, and so do the crystals over the door in the ring of stones.
 *
 * What a world gives back to the island is put there before there is any light
 * (island_prepare); only the root grows before one's eyes. */
#include "game.h"
#include "models.h"
#include "air.h"

#define FLAG_DARK 1                  /* the stars have gone out */
#define FLAG_GONE 2                  /* and the last lamp, at the edge of the wood */
#define FLAG_ROOT 4                  /* the root has grown */
#define FLAG_RING 8                  /* the door in the ring of stones is open */
#define FLAG_TOWER 16                /* the tower's door is open */
#define FLAG_LAMPS 32                /* the lamps along the paths have been lit again */
#define FLAG_POST1 64                /* the first of the three lamps on the way to the wood is out */
#define FLAG_POST2 128
#define FLAG_SIGN 256                /* << number of a sign: it has come back */

/* ---- the sky ---- */

#define SIGNS 7
#define FALLS 5                      /* the first five have their way on the island */
#define STARS 8                      /* that make a sign */
#define DUST 10                      /* small ones round about it */
#define ALL 18
#define SKY_FAR 96                   /* blocks: beyond everything that stands on the island */
/* Shared with book.c so the island map draws the exact sky signs in their colours. */
short sign_world[SIGNS] = {WORLD_UNDERWOOD, WORLD_STILL_SEA, WORLD_DRIFT, WORLD_WORKS, WORLD_HUSH, WORLD_EMBER, WORLD_NURSERY};
/* Where they stand: the heading, 4096 to the turn, and the height, in degrees. */
static short sign_heading[SIGNS] = {2560, 1580, 80, 3584, 3050, 512, 1024};
static short sign_height[SIGNS] = {27, 25, 28, 27, 33, 30, 34};
short sign_colour[SIGNS] = {0x9F8, 0xFB5, 0xFFE, 0x5DF, 0xF8C, 0x56F, 0xDDF};
/* Their stars: degrees to the right and up from the middle of the sign. */
short sign_stars[112] = {
  0, -8, 0, -4, 0, 1, -3, 4, -6, 6, 3, 6, 6, 9, 9, 9,                  /* a sprout */
  -10, -1, -7, 2, -4, 3, -1, 1, 2, -2, 5, -3, 8, -1, 11, 2,            /* a wave */
  0, 9, -4, 4, 4, 4, 0, -2, 1, -5, -1, -8, 2, -11, 0, 3,               /* a kite */
  0, 7, 5, 5, 7, 0, 5, -5, 0, -7, -5, -5, -7, 0, -5, 5,                /* a wheel */
  0, 8, -3, 5, 3, 5, -4, 0, 4, 0, -7, -5, 7, -5, 0, -8,                /* a bell */
  0, 9, -2, 5, 3, 4, -5, 0, 4, 0, -4, -5, 3, -5, 0, -2,                /* a flame */
  -6, -6, 0, -6, 6, -6, -6, 0, 6, 0, -4, 4, 4, 4, 0, 8};               /* a house */
#define DIRECTIONS 378               /* SIGNS * ALL * 3 */
static int direction[DIRECTIONS];
static int burning[SIGNS];           /* how many of the stars of each */
static int shown;                    /* bit for each sign that is complete */
static int turn;                     /* the sign that is going out or coming back, or -1 */
static int turn_time;
static int flash;                    /* the star that has just gone or come, or -1 */
static int flash_time;
static int outside;                  /* ticks the player has been under the open sky */
static int sky_ninth;                /* 1: show the ninth brightest star above the tower */
static int sky_sun;                  /* 1: real morning sun and blue sky over the island */

/* Store the unit direction vector for sky star index i from its heading and elevation angle. */
static void aim_star(int i, int heading, int height){
  int flat = fx_cos(height);
  direction[i * 3] = fx_mul(fx_cos(heading), flat);
  direction[i * 3 + 1] = fx_sin(height);
  direction[i * 3 + 2] = fx_mul(fx_sin(heading), flat);
}

#define DEGREE(n) ((n) * 1024 / 90)
/* Populate the direction table for all seven sky signs and their surrounding dust stars from a fixed seed. */
static void set_sky(void){
  unsigned seed = 77;
  for (int s = 0; s < SIGNS; ++s){
    int height = DEGREE(sign_height[s]);
    for (int k = 0; k < STARS; ++k) aim_star(s * ALL + k, (sign_heading[s] + DEGREE(sign_stars[(s * STARS + k) * 2])) & ANGLE_MASK, height + DEGREE(sign_stars[(s * STARS + k) * 2 + 1]));
    for (int k = STARS; k < ALL; ++k) aim_star(s * ALL + k, (sign_heading[s] + fx_random(&seed, 640) - 320) & ANGLE_MASK, DEGREE(12) + fx_random(&seed, 500));
  }
}

int island_layers(void){ return 1 | shown << 1; }

/* How light it is with so many signs in the sky. */
static int day_now(void){
  int day = 40;
  for (int s = 0; s < SIGNS; ++s) if (shown >> s & 1) day += 24;
  return day;
}

/* Is the player where the sky can be seen? */
static int under_sky(void){
  int x = pl.x >> FIX_SHIFT;
  int y = (pl.y + pl.eye) >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 0 || y >= WORLD_H) return 0;
  return LITE_SUN(g_lite[(CELL(x, z) << COLUMN_SHIFT) + y]) >= 12;
}

/* The next sign that wants to come back: its heart burns. */
static int sign_due(void){
  for (int s = 0; s < SIGNS; ++s) if (!(shown >> s & 1) && (st.worlds[sign_world[s]].suns & 1)) return s;
  return -1;
}

/* Update island music layers and target daylight after a sky sign finishes dimming or returning. */
static void sky_changed(void){
  audio_layers(island_layers());
  realm_day_to(day_now());
}

/* Where the way to a sign's world begins, in blocks, for the five that have one here: the
 * stump in the wood, the shaft in the lagoon, the cave in the cliff, the quarry, the ring
 * of stones. */
static unsigned char fall_x[FALLS] = {77, 59, 176, 166, 118};
static unsigned char fall_y[FALLS] = {44, 33, 58, 34, 42};
static unsigned char fall_z[FALLS] = {95, 165, 120, 66, 46};

/* The light of a sign that has gone out goes down there, for all to see: so one has been
 * shown every way before one knows what it is. */
static void sign_falls(int s){
  if (s >= FALLS) return;
  int i = s * ALL * 3;
  int far = 72;
  spark_star(pl.x + direction[i] * far, pl.y + direction[i + 1] * far, pl.z + direction[i + 2] * far,
             (fall_x[s] << FIX_SHIFT) + FIX_HALF, fall_y[s] << FIX_SHIFT, (fall_z[s] << FIX_SHIFT) + FIX_HALF, sign_colour[s]);
  sound_at(SFX_CALL_OUT, pl.x + direction[i] * 12, pl.y + direction[i + 1] * 12, pl.z + direction[i + 2] * 12, 200);
}

/* Advance sky signs star by star while the player is outdoors, dimming them at the opening or restoring them after world hearts wake. */
static void sky_tick(void){
  int going = !(HERE->flags & FLAG_DARK);
  outside = under_sky() ? outside + 1 : 0;
  if (flash >= 0 && ++flash_time > 26) flash = -1;
  if (turn < 0){
    if (outside < (going ? 200 : 100)) return;
    turn = going ? SIGNS - 1 : sign_due();
    turn_time = 0;
    if (turn < 0) return;
  }
  turn_time += 1;
  if (turn_time == 1) audio_effect(SFX_BELL_0 + turn, 150);
  if (going){
    /* First the small ones, then the sign, star by star. */
    if (turn_time % 8 == 0 && burning[turn] > 0){
      burning[turn] -= 1;
      flash = turn * ALL + (burning[turn] >= DUST ? burning[turn] - DUST : STARS + burning[turn]);
      flash_time = 0;
    }
    if (burning[turn] || turn_time < 186) return;
    shown &= ~(1 << turn);
    sky_changed();
    sign_falls(turn);
    turn -= 1;
    turn_time = 0;
    if (turn < 0){
      HERE->flags |= FLAG_DARK;
      save_write();
    }
    return;
  }
  if (turn_time % 11 == 0 && burning[turn] < ALL){
    flash = turn * ALL + burning[turn];
    flash_time = 0;
    burning[turn] += 1;
  }
  if (burning[turn] < ALL) return;
  shown |= 1 << turn;
  HERE->flags |= FLAG_SIGN << turn;
  audio_moment(MOMENT_FOUND, 0);
  sky_changed();
  save_write();
  turn = -1;
}

/* One more light in the sky, so many sixteenths large at one block's distance. */
static void sky_spot(struct Frame* f, int i, int size, int colour, int glow){
  if (f->spots == SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = f->cam.x + direction[i * 3] * SKY_FAR;
  s->y = f->cam.y + direction[i * 3 + 1] * SKY_FAR;
  s->z = f->cam.z + direction[i * 3 + 2] * SKY_FAR;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

/* While one chooses the lamp to go to, the signs that are gone stand in the sky once more,
 * dimly: each shows where its place is, and so where one looks. */
void island_compass(struct Frame* f){
  for (int s = 0; s < FALLS; ++s){
    if (burning[s] == ALL) continue;
    for (int k = 0; k < STARS; ++k) sky_spot(f, s * ALL + k, 46, sign_colour[s], 4);
  }
}

/* Append sky spots for active signs, the ninth tower star, a changing-star flash, or the morning sun in the second ending. */
static void sky_draw(struct Frame* f){
  if (sky_sun){
    /* Warm morning sun high in the blue sky over the island. */
    if (f->spots + 2 <= SPOTS_MAX){
      int sx = f->cam.x + 64 * FIX_ONE;
      int sy = f->cam.y + 52 * FIX_ONE;
      int sz = f->cam.z + 44 * FIX_ONE;
      struct Spot* s = &f->spot[f->spots++];
      s->x = sx; s->y = sy; s->z = sz;
      s->size = 220; s->colour = 0xBEF; s->glow = 7; s->over = 0;
      s = &f->spot[f->spots++];
      s->x = sx; s->y = sy; s->z = sz;
      s->size = 64; s->colour = 0xEFF; s->glow = 8; s->over = 0;
    }
    return;
  }
  int going = !(HERE->flags & FLAG_DARK);
  for (int s = 0; s < SIGNS; ++s){
    for (int k = 0; k < ALL; ++k){
      /* Going out, the small ones go first; coming back, the sign is first. */
      int order = going ? (k < STARS ? k + DUST : k - STARS) : k;
      if (order >= burning[s]) continue;
      int i = s * ALL + k;
      int twinkle = fx_sin((g_ticks * 9 + i * 1371) & ANGLE_MASK) >> 14;
      if (k >= STARS) sky_spot(f, i, 11, sign_colour[s], 5 + twinkle);
      else {
        sky_spot(f, i, 110 + twinkle * 10, sign_colour[s], 4);
        sky_spot(f, i, 28, sign_colour[s], 0);
      }
    }
  }
  if (sky_ninth && f->spots + 2 <= SPOTS_MAX){
    /* The ninth star, brightest of all, directly over the tower. */
    int tx = (120 << FIX_SHIFT) + FIX_HALF;
    int ty = 114 << FIX_SHIFT;
    int tz = (112 << FIX_SHIFT) + FIX_HALF;
    struct Spot* sp = &f->spot[f->spots++];
    sp->x = tx; sp->y = ty; sp->z = tz;
    sp->size = 180; sp->colour = 0xDEF; sp->glow = 7; sp->over = 0;
    sp = &f->spot[f->spots++];
    sp->x = tx; sp->y = ty; sp->z = tz;
    sp->size = 44; sp->colour = 0xFFF; sp->glow = 8; sp->over = 0;
  }
  if (flash >= 0 && flash_time < 24) sky_spot(f, flash, 70 + flash_time * 7, sign_colour[flash / ALL], 8 - flash_time / 3);
}

/* ---- the dark goes over the island ----
 *
 * In the evening the lamps along the paths burn. When the last sign has gone out they go
 * out as well, one after another from the east on, past the house; but for the three that
 * stand on the way to the wood. There somebody goes from lamp to lamp. He puts one out
 * when the player can see it, and goes on to the next, and at the end down into the
 * stump. */

#define LAMPS_FAR 9
static short far_lamps[LAMPS_FAR] = {28, 27, 26, 25, 24, 23, 29, 31, 30};
static int wave;                     /* ticks since it began, 0 before */

#define POSTS 3
static short posts[POSTS] = {20, 21, 22};
#define W_AWAY 0
#define W_STANDS 1
#define W_BOWS 2
#define W_GOES 3
static int watcher;
static int watch_post;               /* 0..2: the one he stands before, or goes to */
static int watch_time;
static int watch_x;
static int watch_y;
static int watch_z;
static int watch_yaw;
static int watch_leg;                /* the point of his way he goes to */
/* His way in eighths of a block, and at which points of it the posts are. */
#define LEGS 12
static short way_x[LEGS] = {762, 706, 668, 660, 667, 658, 658, 659, 695, 660, 660, 648};
static short way_z[LEGS] = {1050, 1046, 1020, 960, 949, 896, 864, 840, 837, 832, 796, 766};
static short way_post[POSTS] = {0, 4, 8};

/* A lamp that burned by itself burns, or no longer. */
static void lamp_burns(int number, int burns){
  struct Thing* t = thing_find(THING_LAMP, number);
  if (!t || (HERE->lamps >> number & 1) || t->state == burns) return;
  t->state = (short)burns;
  if (burns) light_add(t->x >> FIX_SHIFT, (t->y >> FIX_SHIFT) + 2, t->z >> FIX_SHIFT, 16, HUE_WARM);
  else light_remove(t->x >> FIX_SHIFT, (t->y >> FIX_SHIFT) + 2, t->z >> FIX_SHIFT);
}

/* It is heard from where it stands, but not as softly as it is far. */
static void lamp_dies(int number){
  struct Thing* t = thing_find(THING_LAMP, number);
  if (!t || (HERE->lamps >> number & 1)) return;
  lamp_burns(number, 0);
  spark_burst(t->x, t->y + 176000, t->z, 0x59C, 12, 2600, 3);
  sound_at(SFX_LAMP_FADE, pl.x + (t->x - pl.x) / 4, pl.y, pl.z + (t->z - pl.z) / 4, 220);
}

/* Extinguish the distant island path lamps in sequence after the sky signs go out. */
static void wave_tick(void){
  if (!(HERE->flags & FLAG_DARK) || wave < 0) return;
  wave += 1;
  if (wave < 70 || wave % 32) return;
  int n = wave / 32 - 3;
  if (n >= 0 && n < LAMPS_FAR) lamp_dies(far_lamps[n]);
  if (n >= LAMPS_FAR) wave = -1;
}

/* The height of the ground there, near where he was. */
static int ground_at(int x, int y, int z){
  x >>= FIX_SHIFT;
  z >>= FIX_SHIFT;
  y = (y >> FIX_SHIFT) + 2;
  for (int k = 0; k < 5 && !(g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID); ++k) y -= 1;
  return y << FIX_SHIFT;
}

/* Does the player see a place: do they look that way, and is nothing in between? */
static int seen(int x, int y, int z){
  int dx = x - pl.x;
  int dy = y - pl.y - pl.eye;
  int dz = z - pl.z;
  int far = fx_max(fx_hypot(fx_hypot(dx, dz), dy), FIX_ONE);
  dx = fx_div(dx, far);
  dy = fx_div(dy, far);
  dz = fx_div(dz, far);
  if (fx_mul(dx, look_x) + fx_mul(dy, look_y) + fx_mul(dz, look_z) < 55000) return 0;
  return !ray_cast(pl.x, pl.y + pl.eye, pl.z, dx, dy, dz, (far >> FIX_SHIFT) - 1, 1);
}

/* Place a laid flower model beside the numbered lamp post once its flame has been put out. */
static void lay_flower(int number){
  struct Thing* post = thing_find(THING_LAMP, number);
  struct Thing* t = post ? thing_new(THING_FLOWER, post->x + 50000, post->y, post->z + 22000) : NULL;
  if (!t) return;
  t->model = MODEL_FLOWER;
  t->pose = POSE_FLOWER_LAID;
  t->yaw = 700;
}

/* Put him before a post. */
static void watcher_stands(int post){
  struct Thing* t = thing_find(THING_LAMP, posts[post]);
  watcher = W_STANDS;
  watch_post = post;
  watch_time = 0;
  watch_leg = way_post[post];
  watch_x = way_x[watch_leg] << 13;
  watch_z = way_z[watch_leg] << 13;
  watch_y = t ? t->y : pl.y;
  if (t) watch_yaw = fx_atan2(t->z - watch_z, t->x - watch_x);
}

/* Advance the figure along the path to the wood, bowing to extinguish each of the three posts when seen and departing down the stump. */
static void watcher_tick(void){
  if (watcher == W_AWAY) return;
  int near = fx_near_hypot(pl.x - watch_x, pl.z - watch_z) >> FIX_SHIFT;
  watch_time += 1;
  if (watcher == W_STANDS){
    if (wave >= 0) watch_time = 0;
    if (watch_time < 40 || g_ticks % 8) return;
    if (near > 9 && (near > 34 || !seen(watch_x, watch_y + 100000, watch_z))) return;
    watcher = W_BOWS;
    watch_time = 0;
  } else if (watcher == W_BOWS){
    if (watch_time == 96){
      lamp_dies(posts[watch_post]);
      lay_flower(posts[watch_post]);
    }
    if (watch_time < 130) return;
    HERE->flags |= watch_post == 0 ? FLAG_POST1 : watch_post == 1 ? FLAG_POST2 : FLAG_GONE;
    if (watch_post == 2) save_write();
    watcher = W_GOES;
    watch_leg += 1;
  } else {
    int to_x = way_x[watch_leg] << 13;
    int to_z = way_z[watch_leg] << 13;
    int dx = to_x - watch_x;
    int dz = to_z - watch_z;
    int far = fx_max(fx_hypot(dx, dz), 1);
    int pace = near < 13 ? 6200 : 2900;
    watch_yaw = fx_atan2(dz, dx);
    if (far <= pace){
      if (watch_post < 2 && watch_leg == way_post[watch_post + 1]) watcher_stands(watch_post + 1);
      else if (++watch_leg == LEGS) watcher = W_AWAY;
      return;
    }
    watch_x += fx_mul(fx_div(dx, far), pace);
    watch_z += fx_mul(fx_div(dz, far), pace);
    int ground = ground_at(watch_x, watch_y, watch_z);
    watch_y += fx_clamp(ground - watch_y, -9000, 9000);
  }
}

/* Queue the path figure's model draw for this frame while he remains on the island. */
static void watcher_draw(struct Frame* f){
  if (watcher == W_AWAY || f->models == DRAWN_MODELS) return;
  struct ModelDraw* m = &f->model[f->models];
  f->models += 1;
  m->model = MODEL_EIGHTH;
  m->pose = (short)(watcher == W_STANDS ? POSE_EIGHTH_STAND + (g_ticks / 40) % POSES_EIGHTH_STAND :
    watcher == W_BOWS ? POSE_EIGHTH_BOW_LAMP + fx_min(watch_time / 24, POSES_EIGHTH_BOW_LAMP - 1) : POSE_EIGHTH_WALK + (g_ticks / 8) % POSES_EIGHTH_WALK);
  m->x = watch_x;
  m->z = watch_z;
  m->y = watch_y;
  m->yaw = (short)watch_yaw;
  m->hue = HUE_OWN;
  m->bright = 10;
}

/* The evening as it was when the game was left. */
static void evening(void){
  int next = HERE->flags & FLAG_POST2 ? 2 : HERE->flags & FLAG_POST1 ? 1 : 0;
  watcher = W_AWAY;
  wave = 0;
  if (!(HERE->flags & FLAG_DARK)) for (int i = 0; i < LAMPS_FAR; ++i) lamp_burns(far_lamps[i], 1);
  else wave = -1;
  for (int i = 0; i < POSTS; ++i){
    if ((HERE->flags & FLAG_GONE) || i < next) lay_flower(posts[i]);
    else lamp_burns(posts[i], 1);
  }
  if (!(HERE->flags & FLAG_GONE)) watcher_stands(next);
}

/* ---- what the worlds give back ---- */

/* Put a block into a world that has no light yet. */
static void raw(int x, int y, int z, int type){
  if (x < 0 || y < 1 || z < 0 || x >= WORLD_W || y >= WORLD_H || z >= WORLD_W) return;
  VOX(x, y, z) = (unsigned char)type;
}

/* Underwood: a root from the stump over the valley to the garden. Its middle line, and
 * how far along it a step is. */
#define ROOT_POINTS 7
#define ROOT_STEPS 96                /* 16 to a piece */
static short root_x[ROOT_POINTS] = {88, 92, 97, 101, 105, 109, 111};
static short root_y[ROOT_POINTS] = {41, 44, 46, 46, 44, 41, 37};
static short root_z[ROOT_POINTS] = {99, 106, 113, 120, 126, 131, 134};
static int root_step;                /* while it grows */

/* Build one slice of the Underwood root bridge and its glowcaps, writing VOX directly during load or through live edits while growing. */
static void grow_root(int step, int early){
  int i = step >> 4;
  int part = step & 15;
  int x = root_x[i] * 16 + (root_x[i + 1] - root_x[i]) * part;
  int y = root_y[i] * 16 + (root_y[i + 1] - root_y[i]) * part;
  int z = root_z[i] * 16 + (root_z[i + 1] - root_z[i]) * part;
  int thick = step < 20 ? 34 : step > 80 ? 22 : 28;                   /* sixteenths */
  for (int bz = (z - thick) >> 4; bz <= (z + thick) >> 4; ++bz){
    for (int by = (y - thick) >> 4; by <= (y + thick) >> 4; ++by){
      for (int bx = (x - thick) >> 4; bx <= (x + thick) >> 4; ++bx){
        int dx = bx * 16 + 8 - x;
        int dy = by * 16 + 8 - y;
        int dz = bz * 16 + 8 - z;
        if (dx * dx + dy * dy + dz * dz > thick * thick || world_get(bx, by, bz) != BLOCK_AIR) continue;
        /* Moss on its back, but for a bare line in the middle. */
        int type = dy > 8 && (bx * 7 + bz * 5) % 6 > 2 ? BLOCK_MOSS : BLOCK_ROOT;
        if (early) raw(bx, by, bz, type);
        else set_passing(bx, by, bz, type);
      }
    }
  }
  /* Towards its end it grips the ground: nobody shall get caught under it there. */
  if (step > 60) for (int bz = (z - thick) >> 4; bz <= (z + thick) >> 4; ++bz){
    for (int bx = (x - thick) >> 4; bx <= (x + thick) >> 4; ++bx){
      int low = (y - thick) >> 4;
      while (low < y >> 4 && world_get(bx, low, bz) != BLOCK_ROOT) low += 1;
      if (world_get(bx, low, bz) != BLOCK_ROOT) continue;
      int gap = 0;
      while (gap < 3 && world_get(bx, low - 1 - gap, bz) == BLOCK_AIR) gap += 1;
      if (gap == 3) continue;
      for (; gap > 0; --gap){
        if (early) raw(bx, low - gap, bz, BLOCK_ROOT);
        else set_passing(bx, low - gap, bz, BLOCK_ROOT);
      }
    }
  }
  /* Small lights stand along it, now on one side, now on the other. */
  if (step % 17 == 9){
    int side = step % 34 == 9 ? 1 : -1;
    x = (x >> 4) + side;
    y = (y >> 4) + 1;
    z = (z >> 4) - side;
    while (y < 60 && world_get(x, y, z) != BLOCK_AIR) y += 1;
    if (early) raw(x, y, z, BLOCK_GLOWCAP);
    else set_passing(x, y, z, BLOCK_GLOWCAP);
    x = root_x[i] * 16;
    z = root_z[i] * 16;
    y = root_y[i] * 16;
  }
  if (!early && step % 3 == 0) spark_burst(x << 12, y << 12, z << 12, 0x5D8, 8, 2600, 3);
}

/* Grow the Underwood root bridge step by step once the player emerges under open sky after waking Underwood's heart. */
static void root_tick(void){
  if ((HERE->flags & FLAG_ROOT) || !(st.worlds[WORLD_UNDERWOOD].suns & 1)) return;
  /* When one has come up out of the stump. */
  if (root_step == 0 && (pl.y < 36 << FIX_SHIFT || !outside || g_ticks % 30)) return;
  if (root_step == 0){
    g_quake = 60;
    sound_at(SFX_ROOT_GROW, 88 << FIX_SHIFT, pl.y, 100 << FIX_SHIFT, 255);
  }
  if (g_ticks % 4) return;
  edit_begin();
  grow_root(root_step, 0);
  edit_end();
  if (root_step % 12 == 0) sound_at(SFX_ROOT_GROW, root_x[root_step >> 4] << FIX_SHIFT, pl.y, root_z[root_step >> 4] << FIX_SHIFT, 230);
  root_step += 1;
  if (root_step < ROOT_STEPS) return;
  root_step = 0;
  HERE->flags |= FLAG_ROOT;
  save_write();
}

/* The trees of the wood bloom. */
static void bloom(void){
  for (int z = 56; z < 108; ++z){
    for (int x = 55; x < 110; ++x){
      for (int y = 38; y < 70; ++y){
        if (VOX(x, y, z) != BLOCK_LEAVES) continue;
        unsigned h = (unsigned)(x * 73856093 ^ y * 19349663 ^ z * 83492791);
        if (((h >> 7) & 255) < 104) VOX(x, y, z) = BLOCK_BLOSSOM;
      }
    }
  }
}

/* The Drift: a rock that hangs in the air, grown over, with a small tree. */
static void islet(int cx, int cy, int cz, int wide){
  for (int d = 0; d <= wide; ++d){
    int r = wide - d * d / fx_max(wide, 1);
    for (int z = -r; z <= r; ++z){
      for (int x = -r; x <= r; ++x){
        unsigned h = (unsigned)((cx + x) * 73856093 ^ d * 19349663 ^ (cz + z) * 83492791) >> 9;
        if (x * x + z * z > r * r - (int)(h % (unsigned)(r + 2))) continue;
        raw(cx + x, cy - d, cz + z, d == 0 ? BLOCK_WINDGRASS : BLOCK_CLOUDSTONE);
      }
    }
  }
  for (int y = 1; y < 5; ++y) raw(cx + 1, cy + y, cz - 1, BLOCK_PALEWOOD);
  for (int y = 4; y < 8; ++y){
    int r = y == 7 ? 1 : 2;
    for (int z = -r; z <= r; ++z) for (int x = -r; x <= r; ++x) if (x * x + z * z < 6 && VOX(cx + 1 + x, cy + y, cz - 1 + z) == BLOCK_AIR) raw(cx + 1 + x, cy + y, cz - 1 + z, BLOCK_BLOSSOM);
  }
}

/* The Works: the lamps along the paths light one another. */
static void lamps_tick(void){
  static int last;
  if ((HERE->flags & FLAG_LAMPS) || !(st.worlds[WORLD_WORKS].suns & 1) || g_ticks % 50) return;
  for (int n = 20; n < 32; ++n){
    struct Thing* t = thing_find(THING_LAMP, n);
    if (!t || t->state) continue;
    struct Thing* from = thing_find(THING_LAMP, last ? last : 25);
    t->state = 1;
    HERE->lamps |= 1u << n;
    light_add(t->x >> FIX_SHIFT, (t->y >> FIX_SHIFT) + 2, t->z >> FIX_SHIFT, 16, HUE_WARM);
    spark_burst(t->x, t->y + 176000, t->z, 0x7CF, 30, 4600, 6);
    if (from && from != t) for (int i = 0; i < 5; ++i) spark_fly(from->x, from->y + 176000, from->z, t->x, t->y + 176000, t->z, 0x6CF, 46 + i * 9);
    sound_at(SFX_LAMP_ON, pl.x + (t->x - pl.x) / 2, t->y, pl.z + (t->z - pl.z) / 2, 220);
    last = n;
    return;
  }
  HERE->flags |= FLAG_LAMPS;
  save_write();
}

/* ---- the wheel, the two doors ---- */

static short crystal_of[8] = {BLOCK_CRYSTAL_GREEN, BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_WHITE, BLOCK_CRYSTAL_YELLOW, BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_RED, BLOCK_CRYSTAL_OPAL, BLOCK_CRYSTAL_BLACK};
static short wheel_x[8] = {120, 122, 123, 122, 120, 118, 117, 118};        /* from the top to the right */
static short wheel_y[8] = {58, 57, 55, 53, 52, 53, 55, 57};
static int opening;                  /* the flag of the door that is opening, or 0 */
static int open_time;
static int open_x;                   /* its middle column, sill and depth */
static int open_y;
static int open_z;

/* Do the hearts burn that a door waits for? */
static int door_ready(int flag){
  if (flag == FLAG_TOWER) return st.worlds[WORLD_HUSH].suns & 1;
  return st.worlds[WORLD_STILL_SEA].suns & st.worlds[WORLD_DRIFT].suns & st.worlds[WORLD_WORKS].suns & 1;
}

/* Load open_x/y/z with the doorway sill coordinates for either the stone-ring door or the tower door. */
static void door_at(int flag){
  open_x = flag == FLAG_TOWER ? 120 : 118;
  open_y = flag == FLAG_TOWER ? 52 : 40;
  open_z = flag == FLAG_TOWER ? 120 : 43;
}

/* Open a ready island door when the player nears it, clearing its stone blocks row by row over several ticks. */
static void doors_tick(void){
  if (opening){
    open_time += 1;
    if (open_time % 9) return;
    int k = open_time / 9 - 6;
    if (k < 0) return;
    if (k < 15){
      int x = open_x - 1 + k % 3;
      int y = open_y + 4 - k / 3;
      set_passing(x, y, open_z, BLOCK_AIR);
      spark_burst((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (open_z << FIX_SHIFT) + FIX_HALF, 0x9BC, 6, 2600, 0);
      return;
    }
    /* The lowest stone of the wheel is in the way. */
    if (opening == FLAG_TOWER) set_passing(120, 52, 121, BLOCK_AIR);
    opening = 0;
    return;
  }
  if (g_ticks % 20) return;
  for (int flag = FLAG_RING; flag <= FLAG_TOWER; flag += flag){
    if ((HERE->flags & flag) || !door_ready(flag)) continue;
    door_at(flag);
    if (fx_near_hypot(pl.x - (open_x << FIX_SHIFT), pl.z - (open_z << FIX_SHIFT)) > (flag == FLAG_TOWER ? 30 : 18) << FIX_SHIFT) continue;
    HERE->flags |= flag;
    opening = flag;
    open_time = 0;
    g_quake = 110;
    sound_at(SFX_GATE_OPEN, open_x << FIX_SHIFT, pl.y, open_z << FIX_SHIFT, 255);
    return;
  }
}

/* Whoever has a pick that cuts the lids of the shafts sees light seep through them, in the
 * colour of the world below: sparks near by, and from afar a pillar that stands in the
 * night until the way is open. The middle one is a wall in a cave; its pillar goes on
 * above the cliff. Two more ways have no lid but open by themselves, and a pillar stands
 * over them from then on until somebody has gone there: the door in the ring of stones,
 * and the tower, over whose open roof the ladder hangs. */
#define LIDS 3
#define PILLARS 6
#define PILLAR_TOWER 4
#define PILLAR_WOOD 5
#define SKY_LADDER 88                /* its lowest rung */
static unsigned char lid_x[PILLARS] = {59, 180, 166, 118, 120, 77};
static unsigned char lid_y[PILLARS] = {31, 36, 31, 40, 84, 31};
static unsigned char lid_z[PILLARS] = {165, 120, 66, 45, 112, 95};
static unsigned char pillar_x[PILLARS] = {59, 177, 166, 118, 120, 77};
static unsigned char pillar_y[PILLARS] = {33, 35, 33, 41, 84, 48};       /* in the wood it begins in the crowns */
static unsigned char pillar_gap[PILLARS] = {0, 18, 0, 8, 0, 0};          /* rock over it, which the pillar leaves out */
static short lid_colour[PILLARS] = {0xFB5, 0xFFE, 0x5DF, 0xF8C, 0xEFF, 0x9F8};
static short lid_world[PILLARS] = {WORLD_STILL_SEA, WORLD_DRIFT, WORLD_WORKS, WORLD_HUSH, WORLD_RIND, WORLD_UNDERWOOD};

/* The way down in the wood is open from the beginning: its pillar stands from when the last
 * of the lights has gone down there until somebody has lit a lamp below. */
#define DUSK_FALL 420                /* ticks of darkness until then */
static int dusk;                     /* how many it has been */

/* Is a lid still shut that one can cut now, or a way open that nobody has gone yet? What
 * is done in a world below needs no pillar any more, by whichever way one got there. */
static int pillar_stands(int i){
  if (st.worlds[lid_world[i]].suns & 1) return 0;
  if (i == PILLAR_WOOD) return dusk > DUSK_FALL && st.worlds[WORLD_UNDERWOOD].lamps == 0;
  if (i < LIDS) return st.pick >= 2 && g_blocks[world_get(lid_x[i], lid_y[i], lid_z[i])].dig == DIG_OLD;
  return door_ready(i == LIDS ? FLAG_RING : FLAG_TOWER) && st.worlds[lid_world[i]].lamps == 0;
}

/* Where a star has gone down and the way is still shut something shines through the stone,
 * long before one has a pick that cuts it: the three lids, and the door in the ring. */
static int lid_shines(int i){
  if (i > LIDS || dusk < DUSK_FALL || (st.worlds[lid_world[i]].suns & 1)) return 0;
  return i == LIDS ? !door_ready(FLAG_RING) : g_blocks[world_get(lid_x[i], lid_y[i], lid_z[i])].dig == DIG_OLD;
}

/* A lid is held together by its own weight: whoever cuts one stone of it brings all of it
 * down, ring after ring from there. Each has a box here, the lowest corner and the highest;
 * the middle one is as wide as a door. */
#define LID_NUMBERS 18               /* LIDS * 6 */
static unsigned char lid_box[LID_NUMBERS] = {
  57, 31, 163, 61, 31, 167,
  180, 34, 118, 181, 37, 122,
  164, 31, 64, 168, 31, 68
};
#define LID_NEAR (24 << FIX_SHIFT)
#define LID_RINGS 9                  /* from one corner to the farthest */
#define LID_PACE 4                   /* ticks from ring to ring */
static int falls;                    /* the lid that comes down, + 1 */
static int fall_ring;
static int fall_from[3];             /* where it was cut */
static int knock;                    /* so long all of the seam still flickers of a lid that has been knocked at */
static int knock_at;

/* Has a lid been cut, and is something left of it? Where, is in fall_from. */
static int lid_cut(int i){
  unsigned char* b = lid_box + i * 6;
  int left = 0;
  int cut = 0;
  for (int x = b[0]; x <= b[3]; ++x) for (int y = b[1]; y <= b[4]; ++y) for (int z = b[2]; z <= b[5]; ++z){
    if (g_blocks[world_get(x, y, z)].dig == DIG_OLD) left = 1;
    else if (!cut){
      cut = 1;
      fall_from[0] = x;
      fall_from[1] = y;
      fall_from[2] = z;
    }
  }
  return cut && left;
}

/* Let a lid that has been cut come down. */
static void lids_fall(void){
  if (!falls){
    int i = g_ticks % LIDS;
    if (st.pick < 2 || fx_near_hypot(pl.x - (lid_x[i] << FIX_SHIFT), pl.z - (lid_z[i] << FIX_SHIFT)) > LID_NEAR || !lid_cut(i)) return;
    falls = i + 1;
    fall_ring = 0;
  }
  if (g_ticks % LID_PACE) return;
  unsigned char* b = lid_box + (falls - 1) * 6;
  int some = 0;
  fall_ring += 1;
  edit_begin();
  for (int x = b[0]; x <= b[3]; ++x) for (int y = b[1]; y <= b[4]; ++y) for (int z = b[2]; z <= b[5]; ++z){
    if (fx_abs(x - fall_from[0]) + fx_abs(y - fall_from[1]) + fx_abs(z - fall_from[2]) != fall_ring || g_blocks[world_get(x, y, z)].dig != DIG_OLD) continue;
    dust(x, y, z, world_get(x, y, z), 9);
    set_block(x, y, z, BLOCK_AIR);
    some = 1;
  }
  edit_end();
  if (some && (fall_ring & 1)) sound_at(SFX_BREAK_STONE, lid_x[falls - 1] << FIX_SHIFT, lid_y[falls - 1] << FIX_SHIFT, lid_z[falls - 1] << FIX_SHIFT, 200);
  if (some) g_quake = fx_max(g_quake, 14);
  if (fall_ring >= LID_RINGS) falls = 0;
}

/* Under the crowns nobody sees the pillar over the hollow tree any more. There a light of
 * its colour leaves the player from time to time and flies some way ahead: round the trunk
 * to its open side, up the logs before it, in, and to the hole in its floor. */
#define TRUNK_X 82                   /* its middle, in blocks */
#define TRUNK_Z 94
#define TRUNK_NEAR (30 << FIX_SHIFT)
#define TRUNK_IN 8                   /* its bark, from the middle */
#define WISP_PACE 105                /* ticks from one to the next */
#define WISP_FAR (11 << FIX_SHIFT)   /* so far one flies at most */
static void wood_wisps(void){
  if (g_ticks % WISP_PACE || pl.lost || !pillar_stands(PILLAR_WOOD)) return;
  int x = (pl.x >> FIX_SHIFT) - TRUNK_X;
  int z = (pl.z >> FIX_SHIFT) - TRUNK_Z;
  if (fx_near_hypot(pl.x - (TRUNK_X << FIX_SHIFT), pl.z - (TRUNK_Z << FIX_SHIFT)) > TRUNK_NEAR || pl.y < 30 << FIX_SHIFT || pl.y > 47 << FIX_SHIFT) return;
  /* Where to next, from the middle of the trunk, and how high. */
  int to_x = 0;
  int to_z = 16;
  int to_y = 34;
  if (x * x + z * z < TRUNK_IN * TRUNK_IN){
    to_x = -4;
    to_z = 1;
    to_y = 36;
  } else if (fx_abs(x) < 5 && z > 0 && z < 18){
    to_z = 4;
    to_y = 41;
  } else if (z < 6){
    to_x = x < 0 ? -13 : 13;
    to_z = 8;
    to_y = pl.y / FIX_ONE + 1;
  }
  int from_x = pl.x + look_x + (look_x >> 1);
  int from_y = pl.y + FIX_ONE;
  int from_z = pl.z + look_z + (look_z >> 1);
  int dx = ((TRUNK_X + to_x) << FIX_SHIFT) - from_x;
  int dy = (to_y << FIX_SHIFT) - from_y;
  int dz = ((TRUNK_Z + to_z) << FIX_SHIFT) - from_z;
  int far = fx_max(fx_near_hypot(dx, dz), FIX_ONE);
  int part = far > WISP_FAR ? fx_div(WISP_FAR, far) : FIX_ONE;
  spark_fly(from_x, from_y, from_z, from_x + fx_mul(dx, part), from_y + fx_mul(dy, part), from_z + fx_mul(dz, part), lid_colour[PILLAR_WOOD], 78);
  if (g_ticks / WISP_PACE % 3 == 0) audio_effect(SFX_DROP_RISE, 60);
}

/* From elsewhere, down in a quarry or behind a hill, the pillar is easily missed, and what is
 * shut shines as well. But only a way that is open calls: from time to time a star of its
 * colour crosses the sky, from where the player looks to where it goes down. */
#define CALL_FIRST 600               /* ticks from when there is one until its first call */
#define CALL_PACE 2700               /* and from one call to the next */
#define CALL_FAR (36 << FIX_SHIFT)   /* who is nearer has seen it, or follows the wisps */
#define CALL_AHEAD 28                /* blocks before the player, and over them */
#define CALL_OVER 12
static int call_wait;
static int call_last;                /* the pillar whose turn it was */
static void ways_call(void){
  int which = -1;
  for (int k = 1; k <= PILLARS && which < 0; ++k) if (pillar_stands((call_last + k) % PILLARS)) which = (call_last + k) % PILLARS;
  if (which < 0 || pl.lost || scene_running()){
    call_wait = CALL_FIRST;
    return;
  }
  call_wait -= 1;
  if (call_wait > 0) return;
  call_wait = CALL_PACE;
  call_last = which;
  int x = (pillar_x[which] << FIX_SHIFT) + FIX_HALF;
  int z = (lid_z[which] << FIX_SHIFT) + FIX_HALF;
  if (fx_near_hypot(pl.x - x, pl.z - z) < CALL_FAR) return;
  spark_call(pl.x + look_x * CALL_AHEAD, pl.y + (CALL_OVER << FIX_SHIFT), pl.z + look_z * CALL_AHEAD, x, pillar_y[which] << FIX_SHIFT, z, lid_colour[which]);
  audio_effect(SFX_CALL_OUT, 110);
}

/* Track island darkness time, drip light over the open tower roof, and emit coloured sparks from cuttable shaft lids. */
static void lids_tick(void){
  if (HERE->flags & FLAG_DARK) dusk += 1;
  lids_fall();
  wood_wisps();
  ways_call();
  if (knock > 0) knock -= 1;
  /* What is missing between the ladder from the sky and the stump under the open roof:
   * drops fall from the one on to the other. */
  if (pillar_stands(PILLAR_TOWER)) light_drips((120 << FIX_SHIFT) + FIX_HALF, SKY_LADDER << FIX_SHIFT, (112 << FIX_SHIFT) + FIX_HALF, 0, 0);
  /* Whoever strikes such a stone in vain hears the voice of what is below. */
  if (pl.swing == 6 && pl.aim == 2) for (int k = 0; k < LIDS; ++k){
    if (fx_abs(pl.aim_x - lid_x[k]) > 2 || fx_abs(pl.aim_y - lid_y[k]) > 2 || fx_abs(pl.aim_z - lid_z[k]) > 2 || !lid_shines(k)) continue;
    sound_at(SFX_BELL_0 + k + 1, pl.x, pl.y, pl.z, 90);
    spark_burst(pl.aim_x * FIX_ONE + FIX_HALF + (dir_x[pl.aim_face] << (FIX_SHIFT - 1)), pl.aim_y * FIX_ONE + FIX_HALF + (dir_y[pl.aim_face] << (FIX_SHIFT - 1)), pl.aim_z * FIX_ONE + FIX_HALF + (dir_z[pl.aim_face] << (FIX_SHIFT - 1)), lid_colour[k], 14, 2600, 6);
  }
  if (st.pick < 2 || g_ticks % 5) return;
  int i = g_ticks / 5 % LIDS;
  int x = lid_x[i] + fx_random(&g_seed, 5) - 2;
  int z = lid_z[i] + fx_random(&g_seed, 5) - 2;
  /* In the wall they come out at the front. */
  if (i == 1) x = lid_x[i] - 1;
  if (fx_abs((pl.x >> FIX_SHIFT) - x) > 40 || fx_abs((pl.z >> FIX_SHIFT) - z) > 40 || g_blocks[world_get(i == 1 ? lid_x[i] : x, lid_y[i], z)].dig != DIG_OLD || !pillar_stands(i)) return;
  spark((x << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), (lid_y[i] + 1) << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, 0, 1400 + fx_random(&g_seed, 2600), 0, lid_colour[i], 200, 5);
}

/* What lies behind a lid that is still shut shines through its seam: small lights stand all
 * round it, and a brighter stretch of them goes round and round. That is a door with light
 * behind it; what one can touch looks otherwise. The lids lie in the ground, but the second
 * one is a wall in a cave, and the last is the door in the ring of stones. */
#define SEAM_LIGHTS 28
#define SEAM_SEEN 34                 /* blocks */
#define SEAM_OUT 5000                /* so far before the stone */
#define KNOCK_NEAR (6 << FIX_SHIFT)
#define KNOCK_TIME 56                /* ticks */

/* Somebody presses E before a lid that is shut: what is below answers with its voice, and
 * the light wants out all round it at once. 0 if there is none here. */
static int lid_answers(void){
  for (int i = 0; i <= LIDS; ++i){
    if (!lid_shines(i) && !(i < LIDS && pillar_stands(i))) continue;
    if (fx_near_hypot(pl.x - (lid_x[i] << FIX_SHIFT) - FIX_HALF, pl.z - (lid_z[i] << FIX_SHIFT) - FIX_HALF) > KNOCK_NEAR || fx_abs(pl.y - (lid_y[i] << FIX_SHIFT)) > KNOCK_NEAR) continue;
    knock = KNOCK_TIME;
    knock_at = i;
    sound_at(SFX_BELL_0 + i + 1, lid_x[i] << FIX_SHIFT, lid_y[i] << FIX_SHIFT, lid_z[i] << FIX_SHIFT, 150);
    audio_effect(SFX_DIG_OLD_STONE, 70);
    return 1;
  }
  return 0;
}

int island_call(void){ return lid_answers(); }
static void seam_draw(struct Frame* f, int i){
  int wide = i == LIDS ? 3 : 5;
  int high = i == 1 ? 4 : 5;
  int round = 2 * (wide + high) << FIX_SHIFT;
  for (int k = 0; k < SEAM_LIGHTS && f->spots < SPOTS_MAX; ++k){
    /* From one corner along the sides, one after the other. */
    int t = round / SEAM_LIGHTS * k;
    int a = 0;
    int b = 0;
    if (t < wide << FIX_SHIFT) a = t;
    else if (t < (wide + high) << FIX_SHIFT){
      a = wide << FIX_SHIFT;
      b = t - a;
    } else if (t < (2 * wide + high) << FIX_SHIFT){
      a = ((2 * wide + high) << FIX_SHIFT) - t;
      b = high << FIX_SHIFT;
    } else b = round - t;
    struct Spot* s = &f->spot[f->spots];
    f->spots += 1;
    if (i == 1){
      s->x = (lid_x[i] << FIX_SHIFT) - SEAM_OUT;
      s->y = ((lid_y[i] - 2) << FIX_SHIFT) + b;
      s->z = ((lid_z[i] - 2) << FIX_SHIFT) + a;
    } else if (i == LIDS){
      s->x = ((lid_x[i] - 1) << FIX_SHIFT) + a;
      s->y = (lid_y[i] << FIX_SHIFT) + b;
      s->z = (lid_z[i] << FIX_SHIFT) + SEAM_OUT;
    } else {
      s->x = ((lid_x[i] - 2) << FIX_SHIFT) + a;
      s->y = ((lid_y[i] + 1) << FIX_SHIFT) + SEAM_OUT;
      s->z = ((lid_z[i] - 2) << FIX_SHIFT) + b;
    }
    int behind = (g_ticks / 4 + SEAM_LIGHTS - k) % SEAM_LIGHTS;      /* the head of the bright stretch has passed so long ago */
    if (knock > 0 && knock_at == i) behind = knock & 4 ? 1 : 3;
    s->size = (short)(behind < 8 ? 13 - behind / 2 : 7);
    s->colour = behind < 2 ? 0xFFF : lid_colour[i];
    s->glow = (short)(behind < 8 ? 8 - behind / 2 : 3);
    s->over = 0;
  }
}

/* Draw distant vertical light pillars above unopened shaft lids and unvisited world entrances until their hearts wake. */
static void lids_draw(struct Frame* f){
  for (int i = 0; i < PILLARS; ++i){
    if (!pillar_stands(i)){
      if (!lid_shines(i)) continue;
      /* Only what one can go down now is to be seen from afar. */
      if (fx_near_hypot(pl.x - (pillar_x[i] << FIX_SHIFT), pl.z - (lid_z[i] << FIX_SHIFT)) >> FIX_SHIFT < SEAM_SEEN) seam_draw(f, i);
      continue;
    }
    /* Near by the seam and the sparks are enough. */
    int far = fx_near_hypot(pl.x - (pillar_x[i] << FIX_SHIFT), pl.z - (lid_z[i] << FIX_SHIFT)) >> FIX_SHIFT;
    if (i < LIDS && far < SEAM_SEEN) seam_draw(f, i);
    int most = (far - 8) / 5;
    if (most <= 0) continue;
    for (int k = 0; k < 16 && f->spots < SPOTS_MAX; ++k){
      struct Spot* s = &f->spot[f->spots];
      f->spots += 1;
      s->x = (pillar_x[i] << FIX_SHIFT) + FIX_HALF;
      s->y = ((pillar_y[i] + (k > 2 ? pillar_gap[i] : 0)) << FIX_SHIFT) + k * 170000 + fx_sin((g_ticks * 9 + k * 700) & ANGLE_MASK) * 2;
      s->z = (lid_z[i] << FIX_SHIFT) + FIX_HALF;
      s->size = (short)(150 - k * 7);
      s->colour = lid_colour[i];
      s->glow = (short)fx_min(most, k < 4 ? 5 : k < 10 ? 4 : 2);
      s->over = 0;
    }
  }
}

/* Sound the matching bell note and burst sparks when the player strikes one of the eight standing stones after waking the Hush. */
static void stones_tick(void){
  if (!(st.worlds[WORLD_HUSH].suns & 1) || pl.swing != 6 || !pl.aim || pl.aim_y < 38) return;
  for (int i = 0; i < 8; ++i){
    int a = i * 512 + 256;
    int x = 118 + ((fx_cos(a) * 10 + FIX_HALF) >> FIX_SHIFT);
    int z = 52 + ((fx_sin(a) * 10 + FIX_HALF) >> FIX_SHIFT);
    if (fx_abs(pl.aim_x - x) > 1 || fx_abs(pl.aim_z - z) > 1) continue;
    audio_effect(SFX_BELL_0 + i, 230);
    spark_burst((pl.aim_x << FIX_SHIFT) + FIX_HALF, (pl.aim_y << FIX_SHIFT) + FIX_HALF, (pl.aim_z << FIX_SHIFT) + FIX_HALF, 0xF9C, 16, 4000, 5);
    return;
  }
}

/* ---- the world's functions ---- */

void island_sky_all(void){
  sky_sun = 0;
  sky_ninth = 1;
  shown = (1 << SIGNS) - 1;
  for (int s = 0; s < SIGNS; ++s) burning[s] = ALL;
  for (int i = 0; i < 8; ++i) air_crystal(i, 256);
  g_lighting->awake[0] = 224;
  realm_day_to(224);
  air_day(224);
}

#define ISLAND_SEA 30                /* the height of the sea's surface */

void island_sun_day(void){
  sky_ninth = 0;
  sky_sun = 1;
  shown = 0;
  for (int s = 0; s < SIGNS; ++s) burning[s] = 0;
  air_world(WORLD_MEADOW);
  air_sea(ISLAND_SEA, -1);
  for (int r = 0; r < 4; ++r) g_lighting->awake[r] = 256;
  realm_day_to(256);
  air_day(256);
}

void island_prepare(void){
  sky_ninth = 0;
  sky_sun = 0;
  shown = 0;
  for (int s = 0; s < SIGNS; ++s) if (!(HERE->flags & FLAG_DARK) || (HERE->flags & FLAG_SIGN << s)) shown |= 1 << s;
  g_lighting->awake[0] = st.ending == 2 ? 256 : day_now();
  /* The lamp before the house has always burned. */
  HERE->lamps |= 2;
  if (!HERE->lamp) HERE->lamp = 1;
  for (int i = 0; i < 8; ++i){
    int w = i < SIGNS ? sign_world[i] : WORLD_OBSIDIAN;
    if (st.worlds[w].suns & 1) raw(wheel_x[i], wheel_y[i], 121, crystal_of[i]);
  }
  for (int i = 0; i < 3; ++i) raw(117 + i, 45, 43, crystal_of[1 + i]);
  for (int flag = FLAG_RING; flag <= FLAG_TOWER; flag += flag){
    if (!(HERE->flags & flag)) continue;
    door_at(flag);
    for (int y = 0; y < 5; ++y) for (int x = -1; x < 2; ++x) raw(open_x + x, open_y + y, open_z, BLOCK_AIR);
    if (flag == FLAG_TOWER) raw(120, 52, 121, BLOCK_AIR);
  }
  if (st.worlds[WORLD_UNDERWOOD].suns & 1 || st.ending == 1 || st.ending == 2) bloom();
  if (HERE->flags & FLAG_ROOT) for (int i = 0; i < ROOT_STEPS; ++i) grow_root(i, 1);
  if (st.worlds[WORLD_STILL_SEA].suns & 1) for (int x = 110; x < 113; ++x) raw(x, 39, 123, BLOCK_SPRING);
  if (st.worlds[WORLD_DRIFT].suns & 1){
    islet(172, 78, 98, 7);
    islet(196, 86, 122, 9);
    islet(174, 92, 146, 6);
  }
  if (st.worlds[WORLD_HUSH].suns & 1){
    /* A ladder hangs down from the sky, over the round hole in the tower's roof. What is
     * missing below it, 75 to 87, is as long as a seed and its root. */
    for (int y = SKY_LADDER; y < 126; ++y){
      raw(120, y, 112, BLOCK_ROPEWORK);
      raw(119, y, 112, y == SKY_LADDER ? BLOCK_AIR : BLOCK_BEAM);
      raw(121, y, 112, y == SKY_LADDER ? BLOCK_LANTERN : BLOCK_BEAM);
    }
    for (int z = -2; z < 3; ++z) for (int x = -2; x < 3; ++x) if (x || z) raw(120 + x, 126, 112 + z, BLOCK_OLD_CARVED);
  }
}

void island_begin(void){
  set_sky();
  air_sea(ISLAND_SEA, -1);
  home_begin();
  if (st.ending == 2){
    island_sun_day();
    watcher = W_AWAY;
    return;
  }
  for (int s = 0; s < SIGNS; ++s) burning[s] = shown >> s & 1 ? ALL : 0;
  turn = -1;
  flash = -1;
  outside = 0;
  root_step = 0;
  opening = 0;
  dusk = 0;
  falls = 0;
  knock = 0;
  for (int i = 0; i < 8; ++i) air_crystal(i, i < SIGNS ? (st.worlds[sign_world[i]].suns & 1 ? 256 : 24) : 24);
  struct Thing* out = thing_find(THING_EXIT, WORLD_RIND);
  if (out && !(st.worlds[WORLD_HUSH].suns & 1)) out->state = EXIT_SHUT;
  evening();
}

void island_tick(void){
  sky_tick();
  wave_tick();
  watcher_tick();
  root_tick();
  lamps_tick();
  doors_tick();
  stones_tick();
  lids_tick();
  home_tick();
}

void island_use(struct Thing* t){
  home_use(t);
}

void island_draw(struct Frame* f){
  sky_draw(f);
  lids_draw(f);
  watcher_draw(f);
  home_draw(f);
  /* What has been found stands on the shelf in the house. */
  if (fx_abs(pl.x - (118 << FIX_SHIFT)) > 16 << FIX_SHIFT || fx_abs(pl.z - (150 << FIX_SHIFT)) > 16 << FIX_SHIFT) return;
  for (int i = 0; i < 8; ++i){
    int w = i < SIGNS ? sign_world[i] : WORLD_OBSIDIAN;
    struct Thing* place = st.worlds[w].keepsake ? thing_find(THING_SIGNAL, 21 + i) : NULL;
    if (!place || f->models == DRAWN_MODELS) continue;
    struct ModelDraw* m = &f->model[f->models];
    f->models += 1;
    m->model = (short)keepsake_model(w);
    m->pose = 0;
    m->x = place->x;
    m->y = place->y;
    m->z = place->z;
    m->yaw = 3072;
    m->hue = HUE_OWN;
    m->bright = 30;
  }
}
