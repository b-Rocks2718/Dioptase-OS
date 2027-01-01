/* The sandbox as a whole (sand.h): beginning and going on, a tick, a picture, saving. */
#include "game.h"
#include "sand.h"
#include "air.h"
#include "body.h"
#include "crew.h"
#include "plat.h"
#include "far.h"
#include "s_build.h"
#include "s_hint.h"
#include "s_lore.h"
#include "s_dawn.h"
#include "s_end.h"

struct Sand sb;
int sand_on;

#define SAND_MAGIC 0x31424E53        /* "SNB1" */
#define FADE 24
#define STILL_TIME 9                 /* pictures behind a page that show the same world */
#define SAVE_EVERY 18000             /* ticks: five minutes */
static int saved_as;                 /* the place it is saved in, or -1 */
static int fade;                     /* 0 all there .. FADE black */
static int fading;                   /* 1 going dark, -1 coming back */
static struct Where going;           /* where to when it is dark; realm -1: to where one wakes; */
#define SLEEPS -2                    /* or nowhere, and it is morning */

static int sight = SAND_SEES;

int power(int heart){ return sb.mode == SB_CREATIVE || (sb.hearts >> heart & 1); }
int sand_flies(void){ return sb.mode == SB_CREATIVE || (sb.beaten >> 8 & 1); }

void where_is(struct Where* w, int x, int y, int z){
  w->realm = win_realm;
  w->X = win_x + x;
  w->y = y;
  w->Z = win_z + z;
}

int where_at(struct Where* w, int* x, int* y, int* z){
  *x = w->X - win_x;
  *y = w->y;
  *z = w->Z - win_z;
  return w->realm == win_realm && *x >= 0 && *z >= 0 && *x < WORLD_W && *z < WORLD_W && win_ready(*x, *z);
}

/* ---- coming and going ---- */

/* The highest place one can stand on in a column of the window; where there is a roof over the
 * whole world, the lowest. */
static int floor_at(int x, int z){
  int y = WORLD_H - 3;
  if (win_realm == SB_HOLLOW){
    /* From the floor of the land up to where there is room. */
    int least = fx_clamp(terra_height(win_x + x, win_z + z), 4, WORLD_H - 16);
    for (y = least; y < least + 12 && (g_blocks[world_get(x, y, z)].flags | g_blocks[world_get(x, y + 1, z)].flags) & BF_SOLID; ) y += 1;
  }
  while (y > 1 && !(g_blocks[world_get(x, y - 1, z)].flags & (BF_SOLID | BF_LIQUID))) y -= 1;
  return y;
}

/* The same for the nearest column to a place where one's feet are on a real block and nothing but
 * air is around one: not on a street lamp, nor in a bush. */
static int clear_near(int* to_x, int* to_z){
  for (int r = 0; r < 12; ++r) for (int i = 0; i < 8; ++i){
    int x = *to_x + (fx_cos(i * 512) * r >> FIX_SHIFT);
    int z = *to_z + (fx_sin(i * 512) * r >> FIX_SHIFT);
    int y = floor_at(x, z);
    int under = g_blocks[world_get(x, y - 1, z)].flags;
    if (y < 2 || !(under & (BF_SOLID | BF_LIQUID)) || under & BF_SHAPE || world_get(x, y - 1, z) == BLOCK_LAVA || world_get(x, y, z) != BLOCK_AIR || world_get(x, y + 1, z) != BLOCK_AIR) continue;
    *to_x = x;
    *to_z = z;
    return y;
  }
  return floor_at(*to_x, *to_z);
}

/* Which way somebody looks who comes to a place for the first time: where the land lies most
 * open, and towards the morning sun rather than away from it. What stands closer than twenty
 * blocks counts most, because that is what hides everything else. */
#define HEADINGS 32
static int best_view(int x, int y, int z){
  int open[HEADINGS];
  for (int i = 0; i < HEADINGS; ++i){
    int a = i * (ANGLE_COUNT / HEADINGS);
    int d = 1;
    while (d < 60 && !(g_blocks[world_get(x + ((fx_cos(a) * d) >> FIX_SHIFT), y + 1 + (d >> 4), z + ((fx_sin(a) * d) >> FIX_SHIFT))].flags & BF_SOLID)) d += 1;
    open[i] = d + 3 * fx_min(d, 20);
  }
  int best = 0;
  int most = -1;
  for (int i = 0; i < HEADINGS; ++i){
    int score = 200 - 12 * fx_abs(((i + HEADINGS / 2) & (HEADINGS - 1)) - HEADINGS / 2);
    for (int k = -4; k <= 4; ++k) score += open[(i + k) & (HEADINGS - 1)] * (5 - fx_abs(k));
    if (score > most){
      most = score;
      best = i;
    }
  }
  return best * (ANGLE_COUNT / HEADINGS);
}

/* Bring up a realm around a place and put the player there; y 0: on the ground, and in the Hollow
 * -1: where a gate would stand well. */
static void enter(int realm, int X, int y, int Z){
  audio_music(MUSIC_NONE);
  crew_settle();
  win_close();
  sparks_clear();
  body_clear();
  things_clear();
  mob_clear();
  guard_clear();
  power_clear();
  build_clear();
  if (realm == SB_HOLLOW && y <= 0){
    int high = y < 0;
    y = 0;
    terra_begin(realm, sb.seed);     /* win_open does it again: what is begun is not what it was told */
    terra_arrive(&X, &y, &Z, high);
  }
  win_open(realm, sb.seed, X, Z);
  int x = X - win_x;
  int z = Z - win_z;
  if (y <= 0) y = clear_near(&x, &z);
  player_place((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, sb.yaw);
  loot_back();
  sb.realm = realm;
  health_put();
  sky_begin();
  sound_begin();
}

/* What both ways of beginning have in common, before the land is there. */
static void begin(int slot){
  crew_settle();
  edit_clear();
  sand_on = 1;
  saved_as = slot;
  st.free = 1;
  st.world = WORLD_SAND;
  st.pick = 3;
  st.gifts = GIFT_WARMTH;
  g_lighting->awake[0] = 256;
  blocks_use(SET_SAND);
  air_far(sight);
  air_world(WORLD_ISLAND);
  air_sea(0, 0);
  pl.lamp = LAMP_FULL;
  pl.flying = 0;
  pl.hurt = 0;
  pl.safe = 0;
  fading = -1;
  fade = FADE;
  pack_hide();
  loot_clear();
  secret_clear();
  heart_clear();
  hint_clear();
  lore_clear();
  dawn_mark();
  gate_clear();
}

int sand_new(int slot, char* name, unsigned seed, int mode, int level){
  unsigned char* p = (unsigned char*)&sb;
  for (int i = 0; i < (int)sizeof(struct Sand); ++i) p[i] = 0;
  for (int i = 0; i < 15 && name[i]; ++i) sb.name[i] = name[i];
  sb.seed = seed;
  sb.mode = mode;
  sb.level = level;
  sb.time = 1500;
  sb.most = 12;
  sb.health = 12;
  sb.home.realm = -1;
  sb.grave.realm = -1;
  for (int i = 0; i < SAND_LAMPS; ++i) sb.lamps[i].realm = -1;
  if (keep_open(slot, 1, &sb, sizeof(struct Sand))) return -1;
  chart_begin(slot, 1);
  begin(slot);
  int X;
  int y;
  int Z;
  int yaw;
  terra_begin(SB_SURFACE, seed);
  terra_start(&X, &y, &Z, &yaw);
  sb.yaw = yaw << 4;
  sb.home.realm = SB_SURFACE;
  sb.home.X = X;
  sb.home.y = y;
  sb.home.Z = Z;
  if (mode == SB_CREATIVE){
    static unsigned char first[BELT] = {BLOCK_GRASS, BLOCK_STONE, BLOCK_PLANKS, BLOCK_GLASS, BLOCK_LOG, BLOCK_TORCH, BLOCK_REDBRICK, BLOCK_LEAVES, BLOCK_WATER};
    for (int i = 0; i < BELT; ++i){
      sb.pack[i].item = first[i];
      sb.pack[i].count = 1;
    }
  }
  enter(SB_SURFACE, X, y, Z);
  pl.yaw = best_view(X - win_x, y, Z - win_z) << 4;
  sb.yaw = pl.yaw;
  return 0;
}

static char save_name[] = "/geode2/sand0.sav";
static void name_for(int slot){ save_name[12] = (char)('0' + slot); }

static int is_sand(struct Sand* s){ return s->magic == SAND_MAGIC && s->bytes == sizeof(struct Sand); }

int sand_there(int slot, struct Sand* out){
  name_for(slot);
  if (plat_read_file(save_name, out, sizeof(struct Sand)) == sizeof(struct Sand) && is_sand(out)) return 1;
  /* This file has been lost or cut off. The last whole save has the same words. */
  int found = keep_open(slot, 0, out, sizeof(struct Sand));
  if (found == 0 && is_sand(out)){
    plat_write_file(save_name, out, sizeof(struct Sand));
    plat_text_wipe();
    return 1;
  }
  return found == KEPT_NOTHING ? 0 : -1;
}

int sand_load(int slot, int bare){
  if (sand_there(slot, &sb) != 1) return -1;
  int found = keep_open(slot, 0, &sb, sizeof(struct Sand));
  if (found && (found < 0 || !bare)) return found < 0 ? -1 : 1;
  chart_begin(slot, 0);
  int part_x = sb.part_x;
  int part_z = sb.part_z;
  int y = sb.y;
  begin(slot);
  enter(sb.realm, sb.X, (y >> FIX_SHIFT) + 1, sb.Z);
  pl.x = (pl.x & ~FIX_MASK) + part_x;
  pl.z = (pl.z & ~FIX_MASK) + part_z;
  if (body_fits(pl.x, y, pl.z, BODY_HALF, BODY_HEIGHT)) pl.y = y;
  pl.pitch = sb.pitch;
  /* In a low tunnel there was no room a block higher, and one was put over the ground: coming down
   * from there is no fall. */
  health_put();
  /* Whoever left while dying goes on with that. */
  if (sb.mode == SB_SURVIVAL && sb.health <= 0) pl.lost = 1;
  return 0;
}

void sand_save(void){
  guard_award();
  pack_settle();
  if (saved_as < 0) return;
  sb.magic = SAND_MAGIC;
  sb.bytes = sizeof(struct Sand);
  sb.X = win_x + (pl.x >> FIX_SHIFT);
  sb.Z = win_z + (pl.z >> FIX_SHIFT);
  sb.part_x = pl.x & FIX_MASK;
  sb.part_z = pl.z & FIX_MASK;
  sb.y = pl.y;
  sb.yaw = pl.yaw;
  sb.pitch = pl.pitch;
  loot_keep();
  name_for(saved_as);
  plat_write_file(save_name, &sb, sizeof(struct Sand));
  keep_write(&sb, sizeof(struct Sand));
  chart_keep();
  /* If the disk is full the system has said so all over the picture. */
  plat_text_wipe();
}

int sand_may_leave(void){
  int told = keep_failed();
  if (!sand_on || saved_as < 0) return 1;
  sand_save();
  keep_flush();
  return told || !keep_failed();
}

int sand_slot(void){ return sand_on ? saved_as : -1; }

void sand_sight(int blocks){
  if (sight == blocks) return;
  sight = blocks;
  if (!sand_on) return;
  air_far(sight);
  air_water(g_lighting->under);
  far_again();
}

void sand_leave(void){
  if (!sand_on) return;
  sand_save();
  keep_flush();
  crew_settle();
  win_leave();
  air_far(0);
  sand_on = 0;
  st.free = 0;
  far_show(0);
  tables_glow(-1);
  blocks_use(SET_STORY);
}

void sand_travel(int realm, int X, int y, int Z){
  if (fading > 0) return;
  fading = 1;
  going.realm = realm;
  going.X = X;
  going.y = y;
  going.Z = Z;
}

void sand_dream(void){
  if (fading > 0) return;
  fading = 1;
  going.realm = SLEEPS;
  audio_moment(MOMENT_SAND_SLEEP, 0);
}

/* It is dark: be where one was going. */
static void arrive(void){
  int x;
  int y;
  int z;
  int dies = going.realm < 0;
  if (going.realm == SLEEPS){
    sb.day += sb.time > DAY_TICKS / 2;
    sky_hour(600);
    sb.health = sb.most;
    audio_moment(MOMENT_SAND_WAKE, 0);
    dawn_begin();
    return;
  }
  if (going.realm < 0){
    /* Awake again where one sleeps, or, with no bed in this world, before the gate one has come
     * by: one's things lie in this world. Before the shell of a geode if its guardian was too
     * strong. */
    if (!guard_again(&going)){
      grave_dig();
      if (!gate_wakes(&going)) going = sb.home;
      if (win_realm == SB_EDGE){
        /* There one begins again before the gate one has come by. */
        going.realm = SB_EDGE;
        going.X = 0;
        going.y = 0;
        going.Z = 4;
      }
    }
    pl.lost = 0;
    sb.health = sb.most;
  }
  if (where_at(&going, &x, &y, &z) && x > 60 && z > 60 && x < WORLD_W - 60 && z < WORLD_W - 60){
    if (y <= 0) y = clear_near(&x, &z);
    player_place((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, pl.yaw);
  } else {
    /* What flies to them comes along; the rest lies there until somebody comes back. */
    if (!dies) loot_gather();
    loot_keep();
    enter(going.realm, going.X, going.y, going.Z);
  }
  gate_arrive();
  health_put();
}

/* ---- a tick ---- */

/* 1: nothing but the world is shown, for a picture of what one has built: H, until H again or a
 * page opens. */
static int bare;

/* The pack, the map or the book is open. Nobody is struck while they read: creatures, guardians
 * and the hours wait. */
int sand_page(void){ return pack_open() || map_open() || lore_open(); }

void sand_tick(struct Input* in){
  g_ticks += 1;
  sb.ticks += 1;
  fx_rand(&g_seed);
  if (fading){
    if (!dawn_tick(in)) fade = fx_clamp(fade + fading, 0, FADE);
    if (fade == FADE && fading > 0){
      arrive();
      fading = -1;
    } else if (fade == 0) fading = 0;
  }
  if (in->pressed & IN_BARE) bare ^= 1;
  if (pl.lost || sand_page()) bare = 0;
  hint_tick(in);
  end_page_tick(in);
  struct Input calm;
  calm.held = 0;
  calm.pressed = 0;
  calm.turn = 0;
  calm.look = 0;
  calm.slot = 0;
  calm.scroll = 0;
  if (pack_open() || map_open() || lore_open() || fading > 0 || dawn_shown() || end_shown()){
    if (pack_open()) pack_tick(in);
    else if (map_open()) map_tick(in);
    else if (lore_open()) lore_tick(in);
    in = &calm;
  } else if (in->pressed & IN_PALETTE) pack_show(0, 0, 0, 0);
  else if (in->pressed & IN_MAP) map_toggle();
  else if (in->pressed & IN_BOOK) lore_toggle();
  body_tick();
  if (player_move(in)) hand_tick(in);
  hands_sand_tick();
  int reads = sand_page();
  if (!reads) health_tick();
  power_tick(in);
  gate_tick();
  if (pl.lost == 90 && fading <= 0){
    going.realm = -1;
    fading = 1;
  }
  if (sand_flies() && (in->pressed & IN_TIME)) sky_hour((sb.time / 7200 + 1) * 7200);
  sim_tick();
  fix_tick();
  loot_tick();
  if (!reads){
    mob_tick();
    guard_tick();
  }
  win_tick();
  sky_tick();
  heart_tick();
  secret_tick();
  sound_tick();
  rings_tick();
  sparks_tick();
  sand_hud_tick();
  if (g_quake > 0) g_quake -= 1;
  if (sb.ticks % SAVE_EVERY == 0) sand_save();
}

/* ---- a picture ---- */

void sand_draw(struct Frame* f){
  game_camera(f);
  f->dark = fade * 16 / FADE;
  f->white = fx_max(gate_white(), end_white());
  if (pl.lost) f->dark = fx_max(f->dark, fx_min(pl.lost / 6, 15));
  f->box = 0;
  sky_draw(f);
  secret_draw(f);
  body_draw(f);
  mob_draw(f);
  guard_draw(f);
  fix_draw(f);
  heart_draw(f);
  loot_draw(f);
  power_draw(f);
  sparks_draw(f);
  if (!dawn_shown() && !end_shown() && !bare) hands_sand_draw(f);
  fight_draw(f);
  if (!bare){
    hand_draw(f);
    build_draw(f);
    sand_hud_draw(f);
  }
  if (keep_failed()) hud_text(f, 4, 4, "DISK FULL, NOT SAVED", 0);
  if (map_open()) map_draw(f);
  if (pack_open()) pack_draw(f);
  if (lore_open()) lore_draw(f);
  dawn_draw(f);
  end_page_draw(f);
  /* Behind a page the world is drawn a few times a second only; at once when the page has just
   * opened or something has happened to the player. */
  static int since;
  int page = sand_page();
  since = !page ? STILL_TIME : !fade && !pl.hurt && !pl.lost && since < STILL_TIME ? since + 1 : 0;
  f->still = !page ? 0 : since ? STILL_AGAIN : STILL_KEEP;
}
