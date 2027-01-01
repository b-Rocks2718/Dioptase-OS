/* Who comes, when and where (s_mob.h).
 *
 * Every two seconds one place near the player is looked at: in the open when it is night, under
 * the ground at any time. It has to be dark there, firm ground of the right kind, and where the
 * player does not see it. Which creature it is depends on the land, on how many days have gone
 * by and on how deep it is: the table below. How many there may be at once grows with the
 * night, the days and the depth. In the Hollow others live, at any hour. */
#include "s_mob.h"

#define TRY_EVERY 110                /* ticks */
#define TRIES 5                      /* places looked at each time */
#define DARK_GLOW 4                  /* of 31: more light than that of a torch far away, and nobody comes */
#define DEEP_GLOW 11                  /* the same in the Hollow, where the rock itself glows */
#define LULL 900                     /* ticks of quiet once a whole group has been beaten */
#define DEEP_LULL 1500               /* in the Hollow, where they are stronger */
#define NIGHT_ENOUGH 110             /* of 256 */
#define WE_OPEN 1
#define WE_CAVE 2
#define WE_RUIN 4                    /* where people have left something */

#define WE_DEEP 8                    /* the Hollow, */
#define WE_ROOF 16                   /* and there under the roof */

/* The lands as bits. */
#define LAND(b) (1 << (b))
#define ANY 0x1FFFFFF
/* These four are written out, for bcc wants plain numbers in tables: woods 1 2 6 10, bare lands
 * 0 4 5 8 9, damp ones 6 7, high and cold ones 2 3 5 8. */
#define WOODS 0x446
#define BARE 0x331
#define DAMP 0xC0
#define HIGH 0x12C
/* And these: meadow and blossom 0 10; sand, red rock, ash, beach 4 5 9 13; ashlands 9. */
#define OPEN_GREEN 0x401
#define DRY 0x2230
#define SCORCHED 0x200
/* Those of the Hollow: glow forest 16, ember coast 17, bell canyon 18, bone plain 19, frost grotto
 * 20, old city 21. */
#define IN_GLOW 0x10000
#define IN_EMBER 0x20000
#define IN_BELLS 0x40000
#define IN_BONES 0x80000
#define IN_FROST 0x100000
#define IN_CITY 0x200000
#define GLOW_AND_FROST 0x110000
#define EMBER_AND_BONES 0xA0000
#define EMBER_AND_CITY 0x220000
#define BELLS_AND_CITY 0x240000
#define BONES_AND_CITY 0x280000
#define SAIL_LANDS 0xD0000           /* glow forest, bell canyon, bone plain */

struct Dweller {
  unsigned char kind;
  unsigned char where;               /* WE_* */
  unsigned char day;                 /* not before this one */
  unsigned char weight;
  unsigned char least;               /* so many together */
  unsigned char most;
  int lands;
};
#define DWELLERS 31
static struct Dweller dwellers[DWELLERS] = {
  {MOB_GLOOMLING, WE_OPEN, 0, 18, 1, 2, ANY},
  {MOB_GLOOMLING, WE_OPEN, 0, 20, 2, 3, OPEN_GREEN},
  {MOB_SKITTER, WE_OPEN, 0, 7, 3, 4, ANY},
  {MOB_SKITTER, WE_OPEN, 0, 26, 3, 4, DRY},
  {MOB_PUFFCAP, WE_OPEN, 0, 26, 1, 3, DAMP},
  {MOB_PUFFCAP, WE_OPEN, 0, 14, 1, 2, WOODS},
  {MOB_CLODDER, WE_OPEN, 1, 11, 1, 1, ANY},
  {MOB_CLODDER, WE_OPEN, 0, 26, 1, 2, SCORCHED},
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
  {MOB_THORNBACK, WE_CAVE, 2, 8, 1, 1, ANY},
  {MOB_STILL, WE_RUIN, 0, 70, 1, 2, ANY},
  {MOB_WISP_MOTHER, WE_DEEP, 0, 16, 1, 1, GLOW_AND_FROST},
  {MOB_HOOKSAIL, WE_ROOF, 0, 13, 1, 2, SAIL_LANDS},
  {MOB_PUFFCAP, WE_DEEP, 0, 12, 2, 3, IN_GLOW},
  {MOB_CINDERHOUND, WE_DEEP, 0, 26, 3, 3, EMBER_AND_BONES},
  {MOB_SLAGGER, WE_DEEP, 0, 16, 1, 1, EMBER_AND_CITY},
  {MOB_CHOIR, WE_DEEP, 0, 20, 3, 3, BELLS_AND_CITY},
  {MOB_ECHO, WE_DEEP, 0, 28, 1, 1, BONES_AND_CITY},
  {MOB_CLODDER, WE_DEEP, 0, 8, 1, 2, IN_BONES},
  {MOB_ICEHORN, WE_DEEP, 0, 22, 1, 1, IN_FROST},
  {MOB_SPINDLE, WE_DEEP, 0, 12, 1, 2, GLOW_AND_FROST},
  {MOB_STILL, WE_DEEP, 0, 26, 1, 2, IN_CITY}};

/* Does it belong to one land, and is there by itself? */
static int of_land(int kind){ return win_realm == SB_SURFACE && kind >= MOB_LANTERNJAW && kind <= MOB_BOGMAW; }

/* The large ones of the Hollow: never two of a kind at a time. */
static int one_only(int kind){ return kind == MOB_WISP_MOTHER || kind == MOB_SLAGGER || kind == MOB_CHOIR || kind == MOB_ECHO || kind == MOB_ICEHORN; }

static int there_is(int kind){
  for (int i = 0; i < MOBS; ++i) if (mobs[i].kind == kind) return 1;
  return 0;
}

/* How many that mean harm there are, near and far; those of a land only if they are after one. */
static int hunters(void){
  int n = 0;
  for (int i = 0; i < MOBS; ++i) n += mobs[i].kind && mobs[i].kind != MOB_WISP && !(mob_kinds[mobs[i].kind].flags & MF_PEACE) && (!of_land(mobs[i].kind) || mobs[i].hunts);
  return n;
}

/* How many there may be. */
static int crowd(int cave){
  int n;
  if (sb.level == SB_CALM) return 0;
  if (win_realm == SB_HOLLOW) n = 3 + fx_min(sb.day / 4, 2);
  else if (cave) n = 3 + fx_clamp((54 - (pl.y >> FIX_SHIFT)) / 10, 0, 4);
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
    if ((lite & LITE_BLOCKED) || LITE_GLOW(lite) > (win_realm == SB_HOLLOW ? DEEP_GLOW : DARK_GLOW)) continue;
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
static struct Dweller* choose(int cave, int x, int y, int z){
  int land = LAND(terra_biome(win_x + x, win_z + z));
  int where = win_realm == SB_HOLLOW ? WE_DEEP | WE_ROOF : cave ? WE_CAVE : WE_OPEN;
  /* Towers, temples, halls and small walls: there the still ones stand. */
  int place = terra_place_of(win_x + x, y, win_z + z);
  if (win_realm == SB_SURFACE) if (place == PLACE_TOWER || place == PLACE_TEMPLE || place == PLACE_HALL || place == PLACE_SMALL) where |= WE_RUIN;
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
    if (d->kind == MOB_HOOKSAIL) sail_hangs(m);
    /* It has heard them, and strolls that way. */
    m->goal_x = mob_angle(m, pl.x, pl.z);
    m->time = 1;
  }
  /* A mother is seldom alone. */
  if (d->kind == MOB_THORNBACK) for (int i = 0; i < 2; ++i) mob_new(MOB_SKITTER, (x << FIX_SHIFT) + FIX_HALF + (i ? 90000 : -90000), (y << FIX_SHIFT) + 9000, (z << FIX_SHIFT) + FIX_HALF);
}

/* Is the player in a geode, or right beside one? */
static int in_geode(void){
  int out[5];
  return terra_geode(win_x + (pl.x >> FIX_SHIFT), pl.y >> FIX_SHIFT, win_z + (pl.z >> FIX_SHIFT), out) >= 0;
}

static int together;                 /* the most there have been since it was quiet */
static int quiet;                    /* ticks left of a lull */

static void many_come(int n);
static int many_wanted(void);

void mob_come(void){
  if (many_wanted()) return;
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
    quiet = win_realm == SB_HOLLOW ? DEEP_LULL : LULL;
    if (sb.level == SB_HARD) quiet >>= 1;
    together = 0;
  }
  if (quiet > 0) quiet -= TRY_EVERY;
  if (quiet > 0 || win_realm == SB_EDGE || n >= crowd(cave)) return;
  for (int i = 0; i < TRIES; ++i){
    int a = mob_random(ANGLE_COUNT);
    int far = win_realm == SB_HOLLOW ? 16 + mob_random(17) : cave ? 13 + mob_random(20) : 24 + mob_random(26);
    int x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * far >> FIX_SHIFT);
    int z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * far >> FIX_SHIFT);
    if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_W - 2) continue;
    struct Dweller* d = choose(cave, x, cave ? pl.y >> FIX_SHIFT : terra_height(win_x + x, win_z + z), z);
    if (!d || (one_only(d->kind) && there_is(d->kind))) continue;
    /* Nothing digs its way into a geode. */
    if (d->kind == MOB_GNAWER && in_geode()) continue;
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

/* ---- those of one land each ---- */

struct Native {
  unsigned char kind;
  unsigned char least;
  unsigned char most;                /* together */
  unsigned char about;               /* so many of them in all */
  int lands;
};
#define NATIVES 5
static struct Native natives[NATIVES] = {
  {MOB_FURROW, 1, 1, 2, 0x10}, {MOB_SHARDBACK, 1, 2, 4, 0x100}, {MOB_ICEHORN, 1, 1, 2, 0x8}, {MOB_BOGMAW, 1, 3, 7, 0x80}, {MOB_LANTERNJAW, 1, 1, 2, 0x1000}};

/* A place for one of them in a column, or -1. */
static int native_floor(int kind, int x, int z){
  if (x < 3 || z < 3 || x >= WORLD_W - 3 || z >= WORLD_W - 3 || !win_ready(x, z)) return -1;
  int y = fx_clamp(terra_height(win_x + x, win_z + z) + 2, 6, WORLD_H - 6);
  if (kind == MOB_LANTERNJAW){
    /* Well under the water, and not far over its ground. */
    int up = 0;
    while (up < 20 && world_get(x, y + up, z) == BLOCK_WATER) ++up;
    return up < 9 ? -1 : y + 2;
  }
  if (kind == MOB_BOGMAW){
    for (int k = 0; k < 8; ++k){
      int here = world_get(x, y + 1 - k, z);
      if (world_get(x, y - k, z) != BLOCK_WATER) continue;
      return here == BLOCK_AIR || here == BLOCK_LILYPAD ? y + 1 - k : -1;
    }
    return -1;
  }
  for (int k = 0; k < 6; ++k, --y){
    if (!solid(x, y - 1, z)) continue;
    if (solid(x, y, z) || solid(x, y + 1, z) || (g_blocks[world_get(x, y, z)].flags & BF_LIQUID)) return -1;
    if (kind == MOB_FURROW && world_get(x, y - 1, z) != BLOCK_DUNE && world_get(x, y - 1, z) != BLOCK_SAND) return -1;
    return y;
  }
  return -1;
}

void lands_come(void){
  if (mob_alone || guard_awake() || win_realm != SB_SURFACE || (sb.mode == SB_CREATIVE && !sb.wild) || (g_ticks + 40) % 100) return;
  for (int i = 0; i < 4; ++i){
    int a = mob_random(ANGLE_COUNT);
    int far = 30 + mob_random(34);
    int x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * far >> FIX_SHIFT);
    int z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * far >> FIX_SHIFT);
    if (x < 3 || z < 3 || x >= WORLD_W - 3 || z >= WORLD_W - 3) continue;
    int land = LAND(terra_biome(win_x + x, win_z + z));
    for (int k = 0; k < NATIVES; ++k){
      struct Native* n = &natives[k];
      if (!(n->lands & land)) continue;
      /* On CALM only those that begin nothing. */
      if (sb.level == SB_CALM && n->kind != MOB_SHARDBACK && n->kind != MOB_ICEHORN) continue;
      int there = 0;
      for (int j = 0; j < MOBS; ++j) there += mobs[j].kind == n->kind;
      int y = native_floor(n->kind, x, z);
      if (there >= n->about || y < 0) continue;
      if (n->kind != MOB_BOGMAW && n->kind != MOB_LANTERNJAW && far < 50 && seen((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF)) continue;
      int many = n->least + mob_random(n->most - n->least + 1);
      for (int j = 0; j < many; ++j){
        int bx = x + (j ? mob_random(13) - 6 : 0);
        int bz = z + (j ? mob_random(13) - 6 : 0);
        int by = native_floor(n->kind, bx, bz);
        if (by >= 0) mob_new(n->kind, (bx << FIX_SHIFT) + FIX_HALF, by << FIX_SHIFT, (bz << FIX_SHIFT) + FIX_HALF);
      }
      return;
    }
  }
}

/* Whoever has lost the player's track and is far away goes, too, when nobody looks. */
int mob_goes(struct Mob* m){
  if ((g_ticks + m->me * 9) % 300 || of_land(m->kind) || m->hunts || (mob_kinds[m->kind].flags & MF_PEACE)) return 0;
  /* In the Hollow one is soon a whole floor away from somebody who is near. */
  return mob_far(m) > (win_realm == SB_HOLLOW ? 36 : 46) << FIX_SHIFT && !seen(m->x, m->y, m->z);
}

static int many;                     /* creatures of a test that still have to come, */
static int many_wait;                /* and in how many ticks */

static void many_come(int n){
  sky_hour(33500);
  sb.pack[0].item = ITEM_SWORD + 2;
  sb.pack[0].count = 1;
  for (int i = 0; i < n; ++i){
    int a = i * ANGLE_COUNT / n;
    int x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * 9 >> FIX_SHIFT);
    int z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * 9 >> FIX_SHIFT);
    int y = (pl.y >> FIX_SHIFT) + 6;
    while (y > 4 && !solid(x, y - 1, z)) --y;
    int kind = 1 + i % MOB_GNAWER;
    if (win_realm == SB_HOLLOW) kind = MOB_ECHO - i % (MOB_ECHO - MOB_CINDERHOUND + 1);
    mob_new(kind, (x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF);
  }
}

void mob_many(int n, int wait){
  if (!wait) many_come(n);
  else {
    many = n;
    many_wait = wait;
  }
}

/* Whoever travels leaves all creatures behind: so those of a test come once that is over. */
static int many_wanted(void){
  if (!many) return 0;
  if (--many_wait > 0) return 1;
  int n = many;
  many = 0;
  many_come(n);
  return 1;
}
