/* Free flight. Nobody wins or loses here: whoever is shot down stands in the air again where that happened. */
#include "free.h"
#include "mission.h"
#include "region.h"
#include "giant.h"

#define PEACE_BEATS 2100             /* between two swarms */
#define BORDER_BEATS 45              /* so long one has to be in a zone before the world takes its colours */
#define FLASH_BEATS 24
#define EDGE 150                     /* metres beyond the land at which we are turned round, */
#define BACK_IN 350                  /* and within it at which the stick is ours again */

static int zones[REGIONS] = {BIOME_EMERALD, BIOME_CITADEL, BIOME_SHALLOWS, BIOME_CALDERA, BIOME_CALDERA, BIOME_CALDERA, BIOME_CRYO, BIOME_TAKEN, BIOME_CRYO, BIOME_SHALLOWS};
static int peace;                    /* beats until the next swarm */
static int across;                   /* beats that we have been in another zone */
static int flash;                    /* beats left of the change */

void free_open(void){
  peace = PEACE_BEATS / 2;
  across = 0;
  flash = 0;
  me.leads = 0;
  mission.middle[0] = mission.middle[1] = LAND_SIZE * CELL_M / 2;     /* where to one is turned */
  camp_open(CAMP_RAIL, SIDE_FOE);
  camp_open(CAMP_FLEET, SIDE_FOE);
  camp_open(CAMP_SUPPLY, SIDE_FOE);
}

int free_flash(void){ return flash ? 16 - fx_abs(flash - FLASH_BEATS / 2) * 16 / (FLASH_BEATS / 2) : 0; }

/* A swarm comes from ahead, a little higher; the longer one flies, the larger. */
static void swarm(void){
  static int kinds[4] = {KIND_SPARROW, KIND_SPARROW, KIND_DART, KIND_WASP};
  struct Bird* b = &me.bird;
  int yaw = b->yaw + (int)fx_random(&g_seed, DEGREES(70)) - DEGREES(35);
  int x = fx_clamp((b->x >> 16) + (fx_cos(yaw) * 1500 >> 14), 200, 7990), y = fx_clamp((b->y >> 16) + (fx_sin(yaw) * 1500 >> 14), 200, 7990);
  int kind = kinds[fx_random(&g_seed, 4)], many = 3 + (int)fx_random(&g_seed, 4);
  flyer_squad(kind, SIDE_FOE, many, x, y, fx_max(mission_over(x, y, 120), (b->z >> 16) + 40), (yaw + ANGLE_HALF) & ANGLE_MASK, ORDER_FREE, NONE, NULL);
}

void free_beat(void){
  if (us_inside() < -EDGE) me.leads = LEADS_BACK;
  else if (me.leads == LEADS_BACK && us_inside() > BACK_IN) me.leads = 0;
  if (flash && --flash == FLASH_BEATS / 2){
    g_biome = zones[region_here()];
    me.cut = 1;
    across = 0;
  }
  if (!flash && zones[region_here()] != g_biome && ++across > BORDER_BEATS) flash = FLASH_BEATS;
  else if (zones[region_here()] == g_biome) across = 0;
  if (flyers_left(SIDE_FOE)) peace = PEACE_BEATS;
  else if (--peace <= 0) swarm();
}
