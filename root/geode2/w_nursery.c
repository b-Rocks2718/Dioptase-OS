/* The Nursery: eight coloured cloth blocks placed along the bed shelf in the
 * order of the ceiling mobile wake the bedside night-light sun; each block set
 * into its right place answers with a note of the melody. Once the room floods
 * with opal light, the heart in the rocking chair leaves GIFT_BLANKET. */
#include "game.h"
#include "models.h"
#include "icons.h"

#ifndef GIFT_BLANKET
#define GIFT_BLANKET 16
#endif

/* Expected cloth blocks at signal 60..67, left to right across the bed shelf,
 * matching the eight miniatures of the ceiling mobile. */
static short shelf_want[8] = {
  BLOCK_CLOTH_GREEN, BLOCK_CLOTH_BLUE, BLOCK_CLOTH_WHITE, BLOCK_CLOTH_YELLOW,
  BLOCK_CLOTH_VIOLET, BLOCK_CLOTH_RED, BLOCK_CLOTH_ORANGE, BLOCK_CLOTH_BLACK};

/* Home positions of the eight loose coloured cloth blocks around the room so
 * burnt, dropped, or taken-away blocks are quietly replenished while unsolved. */
static short loose_pos[8][3] = {
  {92, 36, 147}, {168, 35, 112}, {155, 28, 144}, {99, 32, 137},
  {81, 36, 128}, {150, 50, 86}, {100, 40, 102}, {131, 32, 133}};

/* The colours of these, 0xBGR, for the drops that fall on a place where one is missing. */
static short shelf_colour[8] = {0x6D7, 0xF95, 0xFFF, 0x5DF, 0xF7C, 0x55F, 0x4AF, 0x857};
#define SHELF_TOP (66 << FIX_SHIFT)  /* the drops begin so high that they are down before the next ones set out */
#define SHELF_TURNS 4                /* every fourth place has its drop at the same time */
#define SHELF_TRAIL 44               /* ticks for which their trail glows */

static int matched;                  /* bit i: slot i currently holds its right block */
static int flood_ticks;              /* ticks of spreading light after the night light wakes */

/* True if the player currently carries at least one block of `type` in their belt. */
static int carries_block(int type){
  for (int i = 0; i < BELT; ++i){
    if (st.count[i] > 0 && st.kind[i] == type) return 1;
  }
  return 0;
}

/* Replenish any missing loose cloth block, shelf pad, or headboard climb strip
 * while the shelf puzzle is unsolved so fire or digging can never softlock it. */
static void replenish_nursery(void){
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  for (int i = 0; i < 8; ++i){
    struct Thing* s = thing_find(THING_SIGNAL, 60 + i);
    if (s){
      int sx = s->x >> FIX_SHIFT;
      int sy = (s->y >> FIX_SHIFT) - 1;
      int sz = s->z >> FIX_SHIFT;
      int pad = world_get(sx, sy, sz);
      if (!(g_blocks[pad].flags & BF_SOLID) && (fx_abs(px - sx) > 2 || fx_abs(pz - sz) > 2)){
        set_block(sx, sy, sz, BLOCK_OLD_SLAB);
      }
    }
    if (matched >> i & 1) continue;
    if (carries_block(shelf_want[i])) continue;
    int lx = loose_pos[i][0];
    int ly = loose_pos[i][1];
    int lz = loose_pos[i][2];
    if (fx_abs(px - lx) < 8 && fx_abs(pz - lz) < 8) continue;
    if (world_get(lx, ly, lz) == BLOCK_AIR){
      if (!(g_blocks[world_get(lx, ly - 1, lz)].flags & BF_SOLID)){
        set_block(lx, ly - 1, lz, BLOCK_PALEWOOD);
      }
      set_block(lx, ly, lz, shelf_want[i]);
    }
  }
  /* Keep the headboard ropework climb to the shelf intact if fire reached it. */
  if (fx_abs(px - 76) >= 8 || fx_abs(pz - 84) >= 8){
    for (int y = 40; y <= 48; ++y){
      if (world_get(76, y, 84) == BLOCK_AIR) set_block(76, y, 84, BLOCK_ROPEWORK);
    }
  }
}

/* What is missing on the shelf asks for itself, as in all the worlds: drops of light fall on
 * the empty places, each in the colour that belongs there, two at a time along the shelf. */
static void shelf_asks(void){
  for (int i = g_ticks / DROP_PACE % SHELF_TURNS; i < 8; i += SHELF_TURNS){
    struct Thing* s = thing_find(THING_SIGNAL, 60 + i);
    if (s && !(matched >> i & 1)) colour_drips(s->x, SHELF_TOP, s->z, 0, 0, shelf_colour[i], SHELF_TRAIL);
  }
}

/* Flood warm opal light from the bedside night light once region 1 is awake. */
static void night_light_glow(void){
  struct Thing* sun = thing_find(THING_SUN, 1);
  if (!sun) return;
  light_add(sun->x >> FIX_SHIFT, sun->y >> FIX_SHIFT, sun->z >> FIX_SHIFT, 26, HUE_OPAL);
}

/* Count which of the eight shelf slots currently hold their matching block. */
static int scan_shelf(int chime){
  int now = 0;
  for (int i = 0; i < 8; ++i){
    struct Thing* s = thing_find(THING_SIGNAL, 60 + i);
    if (!s) continue;
    int bx = s->x >> FIX_SHIFT;
    int by = s->y >> FIX_SHIFT;
    int bz = s->z >> FIX_SHIFT;
    if (world_get(bx, by, bz) != shelf_want[i]) continue;
    now |= 1 << i;
    if (chime && !(matched >> i & 1)){
      sound_at(SFX_BELL_0 + i, s->x, s->y + FIX_HALF, s->z, 230);
      spark_burst(s->x, s->y + FIX_HALF, s->z, 0xDCF, 18, 3600, 6);
    }
  }
  return now;
}

void nursery_begin(void){
  matched = scan_shelf(0);
  flood_ticks = 0;
  for (int i = 0; i < thing_count; ++i){
    if (things[i].kind == THING_PROP && things[i].model == MODEL_GRANDMOTHER) things[i].pose = POSE_GRANDMOTHER_SIT;
  }
  if (HERE->suns & 2) night_light_glow();
}

void nursery_tick(void){
  if (flood_ticks > 0){
    flood_ticks -= 1;
    struct Thing* sun = thing_find(THING_SUN, 1);
    if (sun && flood_ticks % 4 == 0){
      spark(sun->x + fx_random(&g_seed, 12 << FIX_SHIFT) - (6 << FIX_SHIFT),
            sun->y + fx_random(&g_seed, 6 << FIX_SHIFT) - (2 << FIX_SHIFT),
            sun->z + fx_random(&g_seed, 12 << FIX_SHIFT) - (6 << FIX_SHIFT),
            fx_random(&g_seed, 1200) - 600, 900, fx_random(&g_seed, 1200) - 600, 0xEFF, 55, 6);
    }
  }
  if (HERE->suns & 2) return;
  shelf_asks();
  if (g_ticks % 240 == 120) replenish_nursery();
  if (g_ticks % 12 != 0) return;
  int now = scan_shelf(1);
  matched = now;
  if (now != 255) return;
  /* All eight blocks stand in order: wake the night-light sun and flood the room. */
  realm_sun(1);
  night_light_glow();
  flood_ticks = 240;
}

void nursery_heart(void){
  if (HERE->suns & 1) return;
  if (!(HERE->suns & 2)){
    audio_effect(SFX_LAMP_FADE, 160);
    return;
  }
  realm_sun(0);
  st.gifts |= GIFT_BLANKET;
  game_gift(ICON_SIGN_OPAL, 420);
}
