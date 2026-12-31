/* What is left lying (sand.h), and what is in chests that nobody has opened yet.
 *
 * Things that fall out of a monster or off a wall lie on the ground as small pictures until
 * the player is near; then they come by themselves. Nobody has to pick up anything. */
#include "game.h"
#include "sand.h"

#define GLINTS 64
#define COMES_FROM (5 << FIX_SHIFT)  /* so near, and it comes */
#define MAGNET_FROM (14 << FIX_SHIFT)
#define TAKEN_AT 58000               /* 0.9 of a block */
#define LIE_TIME 10800               /* three minutes, then it is gone */
#define LIE_STILL 30                 /* ticks until it may come: one is to see what it is */
#define SMALL 7000                   /* half its width where it lies: 0.1 */
struct Glint {
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  short item;
  short count;                       /* 0: a free place */
  int age;
};
static struct Glint glints[GLINTS];

void loot(int x, int y, int z, int item, int count){
  int at = 0;
  if (item <= 0 || count <= 0) return;
  /* A free place, or that of the oldest one. */
  for (int i = 0; i < GLINTS; ++i){
    if (!glints[i].count){
      at = i;
      break;
    }
    if (glints[i].age > glints[at].age) at = i;
  }
  struct Glint* g = &glints[at];
  g->x = x;
  g->y = y;
  g->z = z;
  g->vx = fx_random(&g_seed, 5000) - 2500;
  g->vy = 3000 + fx_random(&g_seed, 3000);
  g->vz = fx_random(&g_seed, 5000) - 2500;
  g->item = (short)item;
  g->count = (short)count;
  g->age = 0;
}

/* Is a place inside something? */
static int solid_at(int x, int y, int z){ return g_blocks[world_get(x >> FIX_SHIFT, y >> FIX_SHIFT, z >> FIX_SHIFT)].flags & BF_SOLID; }

void loot_tick(void){
  int from = charm_worn(CHARM_MAGNET) ? MAGNET_FROM : COMES_FROM;
  for (int i = 0; i < GLINTS; ++i){
    struct Glint* g = &glints[i];
    if (!g->count) continue;
    g->age += 1;
    int dx = pl.x - g->x;
    int dy = pl.y + 50000 - g->y;
    int dz = pl.z - g->z;
    int far = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 1);
    if (g->age > LIE_STILL && far < from && !pl.lost){
      if (far < TAKEN_AT){
        int left = pack_add(g->item, g->count);
        if (left < g->count) audio_effect(SFX_DROP_0 + (i & 3), 90);
        g->count = (short)left;
        g->age = 0;                                                    /* no room: it waits a moment before it tries again */
        continue;
      }
      /* The nearer the faster, straight through whatever is there. */
      int pace = 9000 + (from - far) / 24;
      g->vx = fx_mul(fx_div(dx, far), pace);
      g->vy = fx_mul(fx_div(dy, far), pace);
      g->vz = fx_mul(fx_div(dz, far), pace);
      g->x += g->vx;
      g->y += g->vy;
      g->z += g->vz;
      continue;
    }
    if (g->age > LIE_TIME || g->y < FIX_ONE){
      g->count = 0;
      continue;
    }
    /* It falls, and slides to rest. */
    int wet = g_blocks[world_get(g->x >> FIX_SHIFT, g->y >> FIX_SHIFT, g->z >> FIX_SHIFT)].flags & BF_LIQUID;
    g->vy = wet ? fx_min(g->vy + 160, 1200) : fx_max(g->vy - 240, -20000);
    if (solid_at(g->x + g->vx, g->y, g->z)) g->vx = -g->vx / 3;
    if (solid_at(g->x, g->y, g->z + g->vz)) g->vz = -g->vz / 3;
    g->x += g->vx;
    g->z += g->vz;
    if (solid_at(g->x, g->y + g->vy - SMALL, g->z)){
      if (g->vy < 0) g->y = ((g->y - SMALL) & ~FIX_MASK) + SMALL + 200;
      g->vy = 0;
      g->vx -= g->vx >> 2;
      g->vz -= g->vz >> 2;
    } else g->y += g->vy;
  }
  /* What waits where one has died last comes back as soon as one is there. */
  int x;
  int y;
  int z;
  if (sb.grave.realm < 0 || !where_at(&sb.grave, &x, &y, &z) || pl.lost) return;
  int gx = (x << FIX_SHIFT) + FIX_HALF;
  int gz = (z << FIX_SHIFT) + FIX_HALF;
  if (g_ticks % 3 == 0) spark(gx + fx_random(&g_seed, FIX_ONE) - FIX_HALF, (y << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE * 2), gz, 0, 900, 0, 0x7DF, 50, 5);
  if (fx_abs(pl.x - gx) > 2 * FIX_ONE || fx_abs(pl.z - gz) > 2 * FIX_ONE || fx_abs(pl.y - (y << FIX_SHIFT)) > 3 * FIX_ONE) return;
  sb.grave.realm = -1;
  for (int i = 0; i < PACK; ++i){
    if (!sb.lost[i].count) continue;
    loot(gx, (y << FIX_SHIFT) + FIX_ONE, gz, sb.lost[i].item, sb.lost[i].count);
    sb.lost[i].count = 0;
  }
  spark_burst(gx, (y << FIX_SHIFT) + FIX_ONE, gz, 0x7DF, 50, 6000, 6);
  audio_effect(SFX_LAMP_ON, 220);
}

/* One spot more, if there is room. */
static struct Spot* spot_new(struct Frame* f){
  if (f->spots >= SPOTS_MAX) return NULL;
  f->spots += 1;
  return &f->spot[f->spots - 1];
}

void loot_draw(struct Frame* f){
  for (int i = 0; i < GLINTS; ++i){
    struct Glint* g = &glints[i];
    if (!g->count || (g->age > LIE_TIME - 600 && (g->age >> 3 & 1))) continue;
    int light = light_here(g->x >> FIX_SHIFT, g->y >> FIX_SHIFT, g->z >> FIX_SHIFT);
    struct Spot* s = spot_new(f);
    if (!s) return;
    s->x = g->x;
    s->y = g->y + 14000 + fx_sin((g_ticks * 40 + i * 600) & ANGLE_MASK) / 12;
    s->z = g->z;
    s->size = 7;
    s->colour = g->item;
    s->glow = (short)fx_clamp(4 + light / 48, 4, 8);
    s->over = SPOT_THING;
    /* A faint shine, so that one finds it in the dark and in grass. */
    s = spot_new(f);
    if (!s) return;
    s->x = g->x;
    s->y = g->y + 14000;
    s->z = g->z;
    s->size = 16;
    s->colour = 0x68A;
    s->glow = 3;
    s->over = 0;
  }
  /* A thin beam stands where one's things lie, and is seen from everywhere: the nearer half of
   * the way to it is not shorter than the picture is deep. */
  if (sb.grave.realm != win_realm) return;
  int dx = sb.grave.X - win_x - (pl.x >> FIX_SHIFT);
  int dz = sb.grave.Z - win_z - (pl.z >> FIX_SHIFT);
  int far = fx_max(fx_near_hypot(dx << 4, dz << 4) >> 4, 1);
  int most = (g_lighting->view_dist >> FIX_SHIFT) - 8;
  int gx = (sb.grave.X - win_x << FIX_SHIFT) + FIX_HALF;
  int gz = (sb.grave.Z - win_z << FIX_SHIFT) + FIX_HALF;
  int over = far > most;
  if (over){
    gx = pl.x + (dx << 8) / far * (most << 8);
    gz = pl.z + (dz << 8) / far * (most << 8);
    far = most;
  }
  int foot = over ? (pl.y >> FIX_SHIFT) - 8 : sb.grave.y;
  for (int k = 0; k < 26; ++k){
    struct Spot* s = spot_new(f);
    if (!s) return;
    s->x = gx;
    s->y = (foot + k * 3 << FIX_SHIFT) + ((g_ticks * 900 + k * 7000) & 0x1FFFF);
    s->z = gz;
    s->size = (short)(4 + far * 2 / 5);                                  /* close by a thread of small lights */
    s->colour = 0x7CE;
    s->glow = (short)(k < 20 ? 5 : 26 - k);
    s->over = (short)over;
  }
}

void loot_shift(int dx, int dz){
  for (int i = 0; i < GLINTS; ++i){
    glints[i].x -= dx << FIX_SHIFT;
    glints[i].z -= dz << FIX_SHIFT;
  }
}

/* ---- chests that were there before ---- */

/* What may be in the chest of a kind of place: so many of it, by weight. */
struct Find {
  signed char place;                 /* PLACE_* */
  short item;
  unsigned char least;
  unsigned char most;
  unsigned char weight;
};
#define FINDS 62
static struct Find finds[FINDS] = {
  {PLACE_CAMP, BLOCK_TORCH, 3, 9, 30}, {PLACE_CAMP, ITEM_COAL, 2, 6, 30}, {PLACE_CAMP, ITEM_BREAD, 1, 3, 26}, {PLACE_CAMP, ITEM_ROAST_MEAT, 1, 2, 20},
  {PLACE_CAMP, ITEM_ARROW, 4, 12, 24}, {PLACE_CAMP, ITEM_COPPER, 1, 4, 16}, {PLACE_CAMP, ITEM_FIBRE, 3, 8, 20}, {PLACE_CAMP, ITEM_CHARM + CHARM_GLOW, 1, 1, 4},
  {PLACE_SMALL, ITEM_COAL, 2, 5, 30}, {PLACE_SMALL, BLOCK_TORCH, 2, 6, 26}, {PLACE_SMALL, ITEM_GRAIN, 2, 6, 20}, {PLACE_SMALL, ITEM_BERRY, 2, 6, 20},
  {PLACE_SMALL, ITEM_COPPER, 1, 3, 16}, {PLACE_SMALL, ITEM_LUMEN, 1, 3, 10}, {PLACE_SMALL, ITEM_CHARM + CHARM_MOSS, 1, 1, 3},
  {PLACE_TOWER, ITEM_ARROW, 6, 16, 26}, {PLACE_TOWER, ITEM_COPPER, 3, 7, 26}, {PLACE_TOWER, ITEM_IRON, 1, 4, 18}, {PLACE_TOWER, ITEM_LUMEN, 2, 5, 18},
  {PLACE_TOWER, ITEM_ROAST_MEAT, 2, 4, 18}, {PLACE_TOWER, ITEM_BOW + 2, 1, 1, 8}, {PLACE_TOWER, ITEM_CHARM + CHARM_FEATHER, 1, 1, 9}, {PLACE_TOWER, ITEM_CHARM + CHARM_SWIFT, 1, 1, 7},
  {PLACE_TEMPLE, ITEM_LUMEN, 3, 8, 26}, {PLACE_TEMPLE, ITEM_SHARD + HEART_BLUE, 2, 5, 22}, {PLACE_TEMPLE, ITEM_IRON, 2, 5, 18}, {PLACE_TEMPLE, ITEM_DEW, 1, 1, 9},
  {PLACE_TEMPLE, ITEM_CHARM + CHARM_TIDE, 1, 1, 10}, {PLACE_TEMPLE, ITEM_ROAST_FISH, 2, 4, 18}, {PLACE_TEMPLE, ITEM_SILK, 2, 6, 16}, {PLACE_TEMPLE, ITEM_ARROW_FROST, 3, 8, 14},
  {PLACE_HALL, ITEM_IRON, 3, 8, 26}, {PLACE_HALL, ITEM_GEAR, 1, 4, 20}, {PLACE_HALL, ITEM_LUMEN, 3, 7, 20}, {PLACE_HALL, ITEM_ARROW_EMBER, 3, 9, 16},
  {PLACE_HALL, ITEM_CHARM + CHARM_STONE, 1, 1, 8}, {PLACE_HALL, ITEM_CHARM + CHARM_THIEF, 1, 1, 6}, {PLACE_HALL, ITEM_CHARM + CHARM_MOON, 1, 1, 8}, {PLACE_HALL, ITEM_BELL_HAMMER, 1, 1, 4}, {PLACE_HALL, ITEM_DEW, 1, 1, 8},
  {PLACE_WORKSHOP, ITEM_GEAR, 2, 6, 28}, {PLACE_WORKSHOP, BLOCK_WIRE, 6, 16, 24}, {PLACE_WORKSHOP, ITEM_COPPER, 4, 10, 24}, {PLACE_WORKSHOP, BLOCK_SWITCH, 1, 3, 12},
  {PLACE_WORKSHOP, BLOCK_MOVER, 1, 3, 12}, {PLACE_WORKSHOP, BLOCK_LAMP, 2, 5, 12}, {PLACE_WORKSHOP, BLOCK_BLAST, 1, 3, 12}, {PLACE_WORKSHOP, ITEM_CHARM + CHARM_MAGNET, 1, 1, 8},
  {PLACE_WRECK, BLOCK_FLOAT, 2, 6, 30}, {PLACE_WRECK, BLOCK_FAN, 1, 2, 22}, {PLACE_WRECK, BLOCK_HELM, 1, 1, 18}, {PLACE_WRECK, ITEM_FEATHER, 3, 8, 18},
  {PLACE_WRECK, ITEM_WEB_BOW, 1, 1, 5}, {PLACE_WRECK, ITEM_SILK, 3, 8, 18}, {PLACE_WRECK, BLOCK_SAILCLOTH, 4, 12, 16},
  {PLACE_GATE, ITEM_LUMEN, 4, 9, 24}, {PLACE_GATE, ITEM_SHARD + HEART_OPAL, 1, 3, 14}, {PLACE_GATE, ITEM_SHARD + HEART_GREEN, 2, 4, 14}, {PLACE_GATE, ITEM_SHARD + HEART_YELLOW, 2, 4, 14},
  {PLACE_GATE, ITEM_ARROW_LUMEN, 4, 10, 16}, {PLACE_GATE, ITEM_STAR, 1, 1, 4}, {PLACE_GATE, ITEM_STEW, 1, 1, 10}};
#define CHEST_PLACES 24
#define FIND_LEAST 4                 /* piles in a chest */
#define FIND_MORE 4

void loot_chest(int X, int y, int Z, int place){
  unsigned dice = sb.seed * 40503u ^ (unsigned)X * 374761393u ^ (unsigned)Z * 668265263u ^ (unsigned)y * 2246822519u;
  unsigned words[CHEST_PLACES];
  int all = 0;
  fx_rand(&dice);
  for (int i = 0; i < CHEST_PLACES; ++i) words[i] = 0;
  for (int i = 0; i < FINDS; ++i) if (finds[i].place == place) all += finds[i].weight;
  if (!all) return;
  int piles = FIND_LEAST + fx_random(&dice, FIND_MORE);
  for (int k = 0; k < piles; ++k){
    int pick = fx_random(&dice, all);
    int i = 0;
    for (; i < FINDS - 1; ++i){
      if (finds[i].place != place) continue;
      pick -= finds[i].weight;
      if (pick < 0) break;
    }
    int n = finds[i].least + fx_random(&dice, finds[i].most - finds[i].least + 1);
    /* Of what is rare there is one: a second time it is coal. */
    int item = finds[i].item;
    int twice = 0;
    for (int j = 0; j < CHEST_PLACES; ++j) twice |= (int)(words[j] & 0xFFFF) == item;
    if (twice && item_info(item)->stack == 1) item = ITEM_COAL;
    int at = fx_random(&dice, CHEST_PLACES);
    if (words[at]) at = (at + 7) % CHEST_PLACES;
    words[at] = (unsigned)item | (unsigned)n << 16;
  }
  keep_note(X, y, Z, NOTE_CHEST, words, CHEST_PLACES);
}
