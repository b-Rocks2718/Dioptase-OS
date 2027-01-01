/* What happens to the player's body in the sandbox (sand.h): blows, health that comes back,
 * food and what it leaves behind, falling, breath, sleep, and dying.
 *
 * Nobody starves here, and nothing is lost for good: who dies wakes where they sleep, and
 * what they carried waits as a light where it happened. */
#include "game.h"
#include "sand.h"
#include "s_lore.h"

#define REST 480                     /* ticks without a blow until health comes back */
#define REGAIN 120                   /* then ticks for a point */
#define REGAIN_MOSS 60               /* with the charm or the food of that name, and at once */
#define HURT_SAFE 40                 /* ticks in which nothing else hits */
#define FALL_FREE 5                  /* blocks one may fall unharmed */
#define BREATH 1200                  /* ticks under water */
#define DROWN_PACE 60                /* and then for every two points */
#define PRICK_PACE 30                /* ticks between two pricks of a spike pillar */
#define BOON_TIME 7200               /* two minutes */
#define MOST_HEALTH 24
static int rested;                   /* ticks since the last blow */
static int top;                      /* the highest since one stood somewhere, 16.16 */
static int breath;                   /* ticks spent under water */
static int prick;

int sand_hurt(int points, int from_x, int from_z, int push){
  if (sb.mode == SB_CREATIVE || pl.lost || pl.safe || fight_dodges() || points <= 0) return 0;
  int off = sb.worn[WORN_COAT].count ? item_info(sb.worn[WORN_COAT].item)->value : 0;
  if (sb.level == SB_CALM) points = (points + 1) / 2;
  if (sb.level == SB_HARD) points = points * 3 / 2;
  points = fx_max((points * (100 - off) + 50) / 100, 1);
  sb.health = fx_max(sb.health - points, 0);
  rested = 0;
  pl.safe = HURT_SAFE;
  pl.hurt = 1;
  sand_hud_struck(from_x, from_z);
  if (charm_worn(CHARM_STONE)) push = 0;
  if (push){
    int dx = pl.x - from_x;
    int dz = pl.z - from_z;
    int far = fx_max(fx_near_hypot(dx, dz), 256);
    pl.vx += fx_mul(fx_div(dx, far), push);
    pl.vz += fx_mul(fx_div(dz, far), push);
    pl.vy = fx_max(pl.vy, push >> 1);
    pl.ground = 0;
  }
  audio_effect(SFX_PLAYER_HURT, 220);
  audio_moment(MOMENT_HURT, 0);
  if (!sb.health){
    pl.lost = 1;
    sb.count[COUNT_DEATHS] += 1;
    audio_moment(MOMENT_LAMP_OUT, 0);
  }
  return 1;
}

void sand_heal(int points){ sb.health = fx_min(sb.health + points, sb.most); }

/* ---- food ---- */

/* What each food leaves behind: BOON_*, or -1. */
struct Bite {
  short item;
  short boon;
};
#define BITES 9
static struct Bite bites[BITES] = {
  {ITEM_ROAST_TOADSTOOL, BOON_MOSS}, {ITEM_ROAST_MEAT, BOON_STRONG}, {ITEM_ROAST_FISH, BOON_STRONG}, {ITEM_BREAD, BOON_QUICK},
  {ITEM_HONEY_CAP, BOON_LIGHT}, {ITEM_PEPPER, BOON_WARM}, {ITEM_STEW, BOON_MOSS}, {ITEM_STEW, BOON_STRONG}, {ITEM_STEW, BOON_QUICK}};

int sand_eat(int item){
  struct ItemInfo* it = item_info(item);
  if (it->kind != KIND_FOOD) return 0;
  /* A dewstone makes room for more; everything else is wasted on whoever wants nothing. */
  int boon = 0;
  for (int i = 0; i < BITES; ++i) boon |= bites[i].item == item && sb.boon[bites[i].boon] < BOON_TIME / 2;
  if (item == ITEM_DEW ? sb.most >= MOST_HEALTH : sb.health >= sb.most && !boon) return 0;
  if (!pack_take(item, 1)) return 0;
  if (item == ITEM_DEW){
    sb.most = fx_min(sb.most + 2, MOST_HEALTH);
    sb.health = sb.most;
    spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0xFEA, 40, 5200, 6);
    audio_effect(SFX_DRINK, 200);
    return 1;
  }
  sand_heal(it->value);
  for (int i = 0; i < BITES; ++i) if (bites[i].item == item) sb.boon[bites[i].boon] = BOON_TIME;
  audio_effect(SFX_EAT, 180);
  return 1;
}

/* ---- every tick ---- */

int sand_breath(void){ return fx_clamp((BREATH - breath) * 256 / BREATH, 0, 256); }

/* Under water one has so much breath, more with the charm, as much as one likes with the
 * blue heart. */
static void breathe(void){
  if (pl.wet < 2 || power(HEART_BLUE)){
    breath = fx_max(breath - 12, 0);
    return;
  }
  breath += charm_worn(CHARM_TIDE) ? (g_ticks & 3) == 0 : 1;
  /* Breath, from below the eye and far enough before it that a bubble is not as large as the picture. */
  if (g_ticks % 40 == 0) spark(pl.x + look_x * 3 / 2 - look_z / 3, pl.y + pl.eye - 40000, pl.z + look_z * 3 / 2 + look_x / 3, 0, 900, 0, 0xFEC, 60, 2);
  if (breath > BREATH && (breath - BREATH) % DROWN_PACE == 0){
    pl.safe = 0;
    sand_hurt(2, pl.x, pl.z, 0);
  }
}

/* Is there one of these blocks at the player's sides or under them? */
static int beside(int type){
  int half = BODY_HALF + 5000;
  for (int y = (pl.y - 2000) >> FIX_SHIFT; y <= (pl.y + FIX_ONE) >> FIX_SHIFT; ++y){
    for (int z = (pl.z - half) >> FIX_SHIFT; z <= (pl.z + half) >> FIX_SHIFT; ++z){
      for (int x = (pl.x - half) >> FIX_SHIFT; x <= (pl.x + half) >> FIX_SHIFT; ++x) if (world_get(x, y, z) == type) return 1;
    }
  }
  return 0;
}

void health_put(void){
  top = pl.y;
  breath = 0;
}

/* How hard one has come down, once the feet, water or something to hold on to are there. */
static void land(void){
  int held = guard_carries() || pl.wet || pl.climbing || pl.flying || pl.glide || pl.lost;
  if (!pl.ground && !held && pl.vy <= 0) return;
  int fell = (top - pl.y) >> FIX_SHIFT;
  top = pl.y;
  if (!pl.ground || held || fell <= FALL_FREE || power(HEART_WHITE) || sb.boon[BOON_LIGHT]) return;
  int on = world_get(pl.x >> FIX_SHIFT, (pl.y - 9000) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  int soft = on == BLOCK_CLOUD || on == BLOCK_THATCH || on == BLOCK_SNOW || (g_blocks[on].flags & BF_CLIMB);
  audio_effect(SFX_LAND, 200);
  if (!soft) sand_hurt(fell - FALL_FREE, pl.x, pl.z, 0);
}

/* At the Edge there is nothing below. Whoever falls is back where they stood last with ground all
 * around them, a little weaker for it. */
#define CAUGHT_AT 8                  /* blocks over y 0 */
#define CAUGHT_SAFE 110              /* ticks in which nothing hits whoever has just been put back */
static struct Where stood;
static void catch_fall(void){
  int x = pl.x >> FIX_SHIFT;
  int y = pl.y >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (pl.lost) return;
  if (pl.ground && y > CAUGHT_AT + 2){
    int all = (g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID) != 0;
    for (int i = 0; i < 4; ++i) all &= (g_blocks[world_get(x + (i == 0) - (i == 1), y - 1, z + (i == 2) - (i == 3))].flags & BF_SOLID) != 0;
    if (all) where_is(&stood, x, y, z);
    return;
  }
  if (y >= CAUGHT_AT || pl.flying) return;
  if (stood.realm != SB_EDGE || !where_at(&stood, &x, &y, &z)){
    x = -win_x;
    y = terra_height(0, 4);
    z = 4 - win_z;
  }
  player_place((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, pl.yaw);
  if (sb.mode != SB_CREATIVE && sb.health > 3) sb.health -= 2;
  pl.safe = CAUGHT_SAFE;
  spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0xFCB, 50, 7000, 6);
  audio_effect(SFX_TRAVEL, 150);
}

void health_tick(void){
  if (pl.hurt && ++pl.hurt > 40) pl.hurt = 0;
  if (pl.safe > 0) pl.safe -= 1;
  for (int i = 0; i < BOONS; ++i) if (sb.boon[i] > 0) sb.boon[i] -= 1;
  rested += 1;
  int moss = sb.boon[BOON_MOSS] || charm_worn(CHARM_MOSS);
  if (moss ? g_ticks % REGAIN_MOSS == 0 : rested > REST && rested % REGAIN == 0) sand_heal(1);
  land();
  breathe();
  if (prick > 0) prick -= 1;
  else if (sb.mode != SB_CREATIVE && beside(BLOCK_SPIKEPILLAR)){
    sand_hurt(1, pl.x, pl.z, 0);
    prick = PRICK_PACE;
  }
  if (win_realm == SB_EDGE) catch_fall();
}

/* ---- sleep ---- */

void sand_sleep(int x, int y, int z){
  int mx;
  int my;
  int mz;
  struct Where before = sb.home;
  where_is(&sb.home, x, y, z);
  if (before.X != sb.home.X || before.y != sb.home.y || before.Z != sb.home.Z || before.realm != sb.home.realm) lore_home();
  if (sky_night() < 90 || mob_near(16, &mx, &my, &mz) >= 0){
    /* By day one only lies down for a moment; from now on one wakes here. */
    audio_effect(SFX_PLACE_SOFT, 120);
    return;
  }
  sand_dream();
}
