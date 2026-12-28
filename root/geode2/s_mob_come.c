/* Who comes, when and where (s_mob.h).
 *
 * Every two seconds one place near the player is looked at: in the open when it is night, under
 * the ground at any time. It has to be dark there, firm ground of the right kind, and where the
 * player does not see it. Which creature it is depends on the land, on how many days have gone
 * by and on how deep it is: the table below. How many there may be at once grows with the
 * night, the days and the depth. */
#include "s_mob.h"

#define TRY_EVERY 110                /* ticks */
#define TRIES 5                      /* places looked at each time */
#define DARK_GLOW 4                  /* of 31: more light than that of a torch far away, and nobody comes */
#define LULL 900                     /* ticks of quiet once a whole group has been beaten */
#define NIGHT_ENOUGH 110             /* of 256 */
#define WE_OPEN 1
#define WE_CAVE 2

/* The lands as bits. */
#define LAND(b) (1 << (b))
#define ANY 0x1FFFFFF
/* These four are written out, for bcc wants plain numbers in tables: woods 1 2 6 10, bare lands
 * 0 4 5 8 9, damp ones 6 7, high and cold ones 2 3 5 8. */
#define WOODS 0x446
#define BARE 0x331
#define DAMP 0xC0
#define HIGH 0x12C

struct Dweller {
  unsigned char kind;
  unsigned char where;               /* WE_* */
  unsigned char day;                 /* not before this one */
  unsigned char weight;
  unsigned char least;               /* so many together */
  unsigned char most;
  int lands;
};
#define DWELLERS 16
static struct Dweller dwellers[DWELLERS] = {
  {MOB_GLOOMLING, WE_OPEN, 0, 26, 1, 2, ANY},
  {MOB_SKITTER, WE_OPEN, 0, 22, 3, 4, ANY},
  {MOB_PUFFCAP, WE_OPEN, 0, 26, 1, 3, DAMP},
  {MOB_PUFFCAP, WE_OPEN, 0, 14, 1, 2, WOODS},
  {MOB_CLODDER, WE_OPEN, 1, 11, 1, 1, ANY},
  {MOB_NIGHTWING, WE_OPEN, 1, 16, 1, 1, BARE},
  {MOB_NIGHTWING, WE_OPEN, 1, 16, 1, 2, HIGH},
  {MOB_SPINDLE, WE_OPEN, 1, 26, 1, 2, WOODS},
  {MOB_THORNBACK, WE_OPEN, 3, 9, 1, 1, BARE},
  {MOB_GNAWER, WE_OPEN, 2, 9, 1, 1, ANY},
  {MOB_GLOOMLING, WE_CAVE, 0, 24, 1, 2, ANY},
  {MOB_SKITTER, WE_CAVE, 0, 28, 2, 4, ANY},
  {MOB_CLODDER, WE_CAVE, 0, 9, 1, 1, ANY},
  {MOB_GNAWER, WE_CAVE, 0, 18, 1, 1, ANY},
  {MOB_PUFFCAP, WE_CAVE, 0, 10, 1, 2, ANY},
  {MOB_THORNBACK, WE_CAVE, 2, 8, 1, 1, ANY}};

/* How many that mean harm there are, near and far. */
static int hunters(void){
  int n = 0;
  for (int i = 0; i < MOBS; ++i) n += mobs[i].kind && !(mob_kinds[mobs[i].kind].flags & MF_PEACE);
  return n;
}

/* How many there may be. */
static int crowd(int cave){
  int n;
  if (sb.level == SB_CALM) return 0;
  if (cave) n = 3 + fx_clamp((54 - (pl.y >> FIX_SHIFT)) / 10, 0, 4);
  else {
    if (sky_night() < NIGHT_ENOUGH) return 0;
    /* The first night is a small one, and every night is at its fullest in the middle. */
    n = 2 + fx_min(sb.day, 3) + (sky_night() > 230) * 2;
  }
  if (sb.level == SB_HARD) n += 3;
  return fx_min(n, 10);
}

static int solid(int x, int y, int z){ return g_blocks[world_get(x, y, z)].flags & BF_SOLID; }

/* A floor in a column near a height, or -1: `cave` under rock, else under the sky; dark. */
static int floor_there(int x, int z, int cave){
  if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_W - 2 || !win_ready(x, z)) return -1;
  int cell = CELL(x, z);
  int near = pl.y >> FIX_SHIFT;
  int from = cave ? fx_min(near + 9, WORLD_H - 6) : fx_min(near + 24, WORLD_H - 6);
  int to = cave ? near - 12 : near - 24;
  for (int y = from; y > to && y > 4; --y){
    if (!solid(x, y - 1, z) || solid(x, y, z) || solid(x, y + 1, z)) continue;
    if ((g_blocks[world_get(x, y, z)].flags & BF_LIQUID)) return -1;
    int lite = g_lite[(cell << COLUMN_SHIFT) + y + 1];
    if ((lite & LITE_BLOCKED) || LITE_GLOW(lite) > DARK_GLOW) continue;
    if (cave ? LITE_SUN(lite) > 0 : LITE_SUN(lite) < 8) continue;
    return y;
  }
  return -1;
}

/* Would the player see somebody who comes there? */
static int seen(int x, int y, int z){
  int dx = x - pl.x;
  int dz = z - pl.z;
  int ahead = fx_mul(dx, fx_cos(pl.yaw >> 4)) + fx_mul(dz, fx_sin(pl.yaw >> 4));
  if (ahead < fx_near_hypot(dx, dz) / 2) return 0;
  return mob_clear_line(pl.x, pl.y + pl.eye, pl.z, x, y + FIX_ONE, z);
}

/* Choose one that lives there, by its weight; NULL if nobody does. */
static struct Dweller* choose(int cave, int x, int z){
  int land = LAND(terra_biome(win_x + x, win_z + z));
  int where = cave ? WE_CAVE : WE_OPEN;
  int all = 0;
  for (int pass = 0; pass < 2; ++pass){
    int at = pass ? mob_random(fx_max(all, 1)) : 0;
    for (int i = 0; i < DWELLERS; ++i){
      struct Dweller* d = &dwellers[i];
      if (!(d->where & where) || !(d->lands & land) || sb.day < d->day) continue;
      if (!pass) all += d->weight;
      else if ((at -= d->weight) < 0) return d;
    }
    if (!all) return NULL;
  }
  return NULL;
}

/* Some of a kind come. */
static void arrive(struct Dweller* d, int x, int y, int z, int cave){
  int n = d->least + mob_random(d->most - d->least + 1);
  if (!sb.day && !cave && n > 2) n = 2;
  for (int i = 0; i < n; ++i){
    int bx = x + (i ? mob_random(5) - 2 : 0);
    int bz = z + (i ? mob_random(5) - 2 : 0);
    int by = i ? floor_there(bx, bz, cave) : y;
    if (by < 0 || fx_abs(by - y) > 3) continue;
    int at = mob_new(d->kind, (bx << FIX_SHIFT) + FIX_HALF, by << FIX_SHIFT, (bz << FIX_SHIFT) + FIX_HALF);
    if (at < 0) return;
    struct Mob* m = &mobs[at];
    if (d->kind == MOB_NIGHTWING) m->y += 12 << FIX_SHIFT;
    if (d->kind == MOB_GNAWER) gnawer_below(m);
    /* It has heard them, and strolls that way. */
    m->goal_x = mob_angle(m, pl.x, pl.z);
    m->time = 1;
  }
  /* A mother is seldom alone. */
  if (d->kind == MOB_THORNBACK) for (int i = 0; i < 2; ++i) mob_new(MOB_SKITTER, (x << FIX_SHIFT) + FIX_HALF + (i ? 90000 : -90000), (y << FIX_SHIFT) + 9000, (z << FIX_SHIFT) + FIX_HALF);
}

static int together;                 /* the most there have been since it was quiet */
static int quiet;                    /* ticks left of a lull */

void mob_come(void){
  if (mob_alone || guard_awake() || (sb.mode == SB_CREATIVE && !sb.wild) || pl.lost || g_ticks % TRY_EVERY) return;
  int cell = CELL(pl.x >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  int lite = g_lite[(cell << COLUMN_SHIFT) + fx_clamp((pl.y + pl.eye) >> FIX_SHIFT, 0, WORLD_H - 1)];
  /* Under the ground: little of the sky is seen, and it is no wood that hides it. */
  int cave = win_realm != SB_SURFACE || (!(lite & LITE_BLOCKED) && LITE_SUN(lite) < 3 &&
    (pl.y >> FIX_SHIFT) < terra_height(win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT)) - 3);
  int n = hunters();
  /* A fight has an end: one is to have a moment to look about and pick up what lies there. */
  if (n > together) together = n;
  if (!n && together > 2){
    quiet = sb.level == SB_HARD ? LULL / 2 : LULL;
    together = 0;
  }
  if (quiet > 0) quiet -= TRY_EVERY;
  if (quiet > 0 || win_realm == SB_EDGE || n >= crowd(cave)) return;
  for (int i = 0; i < TRIES; ++i){
    int a = mob_random(ANGLE_COUNT);
    int far = cave ? 13 + mob_random(20) : 24 + mob_random(26);
    int x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * far >> FIX_SHIFT);
    int z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * far >> FIX_SHIFT);
    if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_W - 2) continue;
    struct Dweller* d = choose(cave, x, z);
    if (!d) continue;
    if (d->kind == MOB_CLODDER){
      /* This one may be seen: it stands up out of the ground before one's eyes. */
      far = 9 + mob_random(8);
      x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * far >> FIX_SHIFT);
      z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * far >> FIX_SHIFT);
    }
    int y = floor_there(x, z, cave);
    if (y < 0 || (d->kind != MOB_CLODDER && d->kind != MOB_GNAWER && seen((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF))) continue;
    arrive(d, x, y, z, cave);
    return;
  }
}

/* Whoever has lost the player's track and is far away goes, too, when nobody looks. */
int mob_goes(struct Mob* m){
  if ((g_ticks + m->me * 9) % 300 || m->hunts || (mob_kinds[m->kind].flags & MF_PEACE)) return 0;
  return mob_far(m) > 46 << FIX_SHIFT && !seen(m->x, m->y, m->z);
}

void mob_many(int n){
  sky_hour(33500);
  sb.pack[0].item = ITEM_SWORD + 2;
  sb.pack[0].count = 1;
  for (int i = 0; i < n; ++i){
    int a = i * ANGLE_COUNT / n;
    int x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * 9 >> FIX_SHIFT);
    int z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * 9 >> FIX_SHIFT);
    int y = (pl.y >> FIX_SHIFT) + 6;
    while (y > 4 && !solid(x, y - 1, z)) --y;
    mob_new(1 + i % MOB_GNAWER, (x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF);
  }
}
