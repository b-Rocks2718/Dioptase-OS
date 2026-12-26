/* Free play (game.h): procedural island sandbox with all blocks, flying, a 12-minute
 * day-and-night cycle with dawn/sunset skies and stars, separate saves, ambient life,
 * and hidden sandbox secrets to discover. */
#include "game.h"
#include "air.h"
#include "icons.h"
#include "assets.h"
#include "crew.h"

#define FREE_DAY_TICKS 43200         /* 12 minutes at 60 Hz */
#define FREE_QUARTER 10800           /* 3 minutes per phase: dawn, noon, evening, night */

/* All-blocks picker layout: 10 categories, up to 13 blocks per row. */
#define PAL_ROWS 10
#define PAL_COLS 13
#define PAL_X0 66
#define PAL_Y0 14
#define PAL_DX 19
#define PAL_DY 18

static char* pal_names[PAL_ROWS] = {
  "EARTH", "STONE", "WOOD", "OLD", "METAL",
  "CLOTH", "GEM", "LIFE", "WIRE", "TOY"
};

static unsigned char pal_blocks[PAL_ROWS][PAL_COLS] = {
  /* EARTH */
  {BLOCK_GRASS, BLOCK_MEADOW, BLOCK_DIRT, BLOCK_LOAM, BLOCK_MOSS, BLOCK_SAND,
   BLOCK_GRAVEL, BLOCK_SNOW, BLOCK_SNOWY_GRASS, BLOCK_CLAY, BLOCK_PATH, BLOCK_ASH, BLOCK_WATER},
  /* STONE */
  {BLOCK_STONE, BLOCK_CLIFF, BLOCK_MUDSTONE, BLOCK_MOSSROCK, BLOCK_CHALK, BLOCK_SLATE,
   BLOCK_SEABED, BLOCK_TIDESTONE, BLOCK_CLOUDSTONE, BLOCK_BASALT, BLOCK_VIOLETROCK, BLOCK_NIGHTGLASS, BLOCK_BALLAST},
  /* WOOD */
  {BLOCK_LOG, BLOCK_LEAVES, BLOCK_PINE, BLOCK_PLANKS, BLOCK_BEAM, BLOCK_PALEWOOD,
   BLOCK_BLOSSOM, BLOCK_DEADWOOD, BLOCK_OLDROOT, BLOCK_STEM, BLOCK_CRATE, BLOCK_SHELF, 0},
  /* OLD */
  {BLOCK_OLD_BRICK, BLOCK_OLD_SLAB, BLOCK_OLD_PILLAR, BLOCK_OLD_TILE, BLOCK_OLD_CARVED, BLOCK_OLD_ROOF,
   BLOCK_OLD_PLASTER, BLOCK_OLD_WINDOW, BLOCK_STONEBRICK, BLOCK_REDBRICK, BLOCK_PLASTER, BLOCK_IVORY, 0},
  /* METAL */
  {BLOCK_IRON, BLOCK_RUST, BLOCK_BRASS, BLOCK_GRATING, BLOCK_SOOT, BLOCK_SOOTBRICK,
   BLOCK_PIPES, BLOCK_GEARWALL, BLOCK_CONCRETE, BLOCK_SLAG, BLOCK_CABLE, BLOCK_DIAL, 0},
  /* CLOTH */
  {BLOCK_CLOTH_WHITE, BLOCK_CLOTH_RED, BLOCK_CLOTH_ORANGE, BLOCK_CLOTH_YELLOW, BLOCK_CLOTH_GREEN, BLOCK_CLOTH_BLUE,
   BLOCK_CLOTH_VIOLET, BLOCK_CLOTH_BLACK, BLOCK_FELT, BLOCK_SAILCLOTH, BLOCK_ROPEWORK, BLOCK_GLASS, 0},
  /* GEM */
  {BLOCK_CRYSTAL_GREEN, BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_WHITE, BLOCK_CRYSTAL_YELLOW, BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_RED,
   BLOCK_CRYSTAL_OPAL, BLOCK_CRYSTAL_BLACK, BLOCK_STAR, BLOCK_STAR_OUT, BLOCK_BRITTLE0, BLOCK_BRITTLE1, BLOCK_BRITTLE2},
  /* LIFE */
  {BLOCK_SEED, BLOCK_ROOT, BLOCK_GLOWCAP, BLOCK_LANTERN, BLOCK_CAP_RED, BLOCK_CAP_BLUE,
   BLOCK_CAP_PALE, BLOCK_FERN, BLOCK_CORAL_RED, BLOCK_CORAL_GOLD, BLOCK_KELP, BLOCK_REED, BLOCK_BONE},
  /* WIRE */
  {BLOCK_SPARK, BLOCK_WIRE, BLOCK_SWITCH, BLOCK_PLATE, BLOCK_EYE, BLOCK_INVERTER,
   BLOCK_LAMP, BLOCK_GATE, BLOCK_MOVER, BLOCK_DRILL, BLOCK_FAN, BLOCK_HELM, BLOCK_WHEEL},
  /* TOY */
  {BLOCK_SPRING, BLOCK_EMBER, BLOCK_ICE, BLOCK_BLAST, BLOCK_FLOAT, BLOCK_BELL0,
   BLOCK_BELL1, BLOCK_BELL2, BLOCK_BELL3, BLOCK_BELL4, BLOCK_BELL5, BLOCK_BELL6, BLOCK_BELL7}
};

/* What stands under the page for the block that is chosen, in the same order. */
#define PAL_WORDS 130                /* PAL_ROWS * PAL_COLS */
static char* pal_words[PAL_WORDS] = {
  "GRASS", "MEADOW", "EARTH", "LOAM", "MOSS", "SAND", "GRAVEL",
  "SNOW", "SNOWY GRASS", "CLAY", "PATH", "ASH", "WATER",
  "STONE", "CLIFF", "MUDSTONE", "MOSSROCK", "CHALK", "SLATE", "SEABED",
  "TIDESTONE", "CLOUDSTONE", "BASALT", "VIOLET ROCK", "NIGHT GLASS", "BALLAST",
  "LOG", "LEAVES", "PINE", "PLANKS", "BEAM", "PALE WOOD", "BLOSSOM",
  "DEAD WOOD", "OLD ROOT", "STEM", "CRATE", "SHELF", "",
  "OLD BRICK", "OLD SLAB", "OLD PILLAR", "OLD TILE", "OLD CARVING", "OLD ROOF", "OLD PLASTER",
  "OLD WINDOW", "STONE BRICK", "RED BRICK", "PLASTER", "IVORY", "",
  "IRON", "RUST", "BRASS", "GRATING", "SOOT", "SOOT BRICK", "PIPES",
  "GEARS", "CONCRETE", "SLAG", "CABLE", "DIAL", "",
  "WHITE CLOTH", "RED CLOTH", "ORANGE CLOTH", "YELLOW CLOTH", "GREEN CLOTH", "BLUE CLOTH", "VIOLET CLOTH",
  "BLACK CLOTH", "FELT", "SAILCLOTH", "ROPES", "GLASS", "",
  "GREEN CRYSTAL", "BLUE CRYSTAL", "WHITE CRYSTAL", "YELLOW CRYSTAL", "VIOLET CRYSTAL", "RED CRYSTAL", "OPAL",
  "BLACK CRYSTAL", "STAR", "STAR GONE OUT", "BRITTLE GLASS", "THIN BRITTLE GLASS", "CRACKED GLASS",
  "SEED", "ROOT", "GLOWCAP", "LANTERN", "RED CAP", "BLUE CAP", "PALE CAP",
  "FERN", "RED CORAL", "GOLD CORAL", "KELP", "REED", "BONE",
  "SPARK", "WIRE", "SWITCH", "PLATE", "EYE", "INVERTER", "LAMP",
  "GATE", "MOVER", "DRILL", "FAN", "HELM", "WATER WHEEL",
  "SPRING", "EMBER", "ICE", "BLAST", "FLOAT", "VIOLET BELL", "BLUE BELL",
  "GREEN BELL", "AMBER BELL", "RED BELL", "PINK BELL", "PALE BELL", "LIME BELL"
};

/* Palette UI state. */
static int pal_open;
static int pal_row;
static int pal_col;
static int pal_mx;                   /* virtual cursor in pixels * 16 */
static int pal_my;
static int pal_repeat;

/* Sky stars (72 fixed directions across the upper dome). */
#define FREE_STARS 72
#define FREE_STAR_DIRS 216
static int star_dir[FREE_STAR_DIRS];
static short star_col[FREE_STARS];
static int stars_ready;

/* Day/night tracking and music layers. */
static int last_music_layers;
static int sky_update_t;

/* Free-play secrets runtime state. */
static int melody_step;              /* 0..8 bells struck in melody order */
static int melody_t;                 /* ticks since last right bell */
static int aurora_t;                 /* ticks of golden aurora shimmer remaining */
static int chorus_step;              /* 0..8 cascading 8-crystal arpeggio */
static int chorus_t;
static int chorus_x;
static int chorus_y;
static int chorus_z;

#define SHOOTERS_MAX 6
struct Shooter {
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int life;
};
static struct Shooter shooters[SHOOTERS_MAX];

/* ---- helpers ---- */

/* Precompute 72 starry-sky unit vectors and tint colors once. */
static void init_stars(void){
  if (stars_ready) return;
  unsigned rng = 0x51A4B7C3u;
  static short tints[6] = {0xFFF, 0xEFF, 0xDFE, 0xFED, 0xCDF, 0xFFD};
  for (int i = 0; i < FREE_STARS; ++i){
    int yaw = (int)(fx_rand(&rng) & ANGLE_MASK);
    int elev = 120 + (int)(fx_rand(&rng) % 820u);  /* ~10..82 degrees above horizon */
    int flat = fx_cos(elev);
    star_dir[i * 3] = fx_mul(fx_cos(yaw), flat);
    star_dir[i * 3 + 1] = fx_sin(elev);
    star_dir[i * 3 + 2] = fx_mul(fx_sin(yaw), flat);
    star_col[i] = tints[i % 6];
  }
  stars_ready = 1;
}

/* Linearly interpolate two 0xRRGGBB colors for t in 0..256. */
static int lerp_rgb(int a, int b, int t){
  int r = ((a >> 16) & 255) + ((((b >> 16) & 255) - ((a >> 16) & 255)) * t >> 8);
  int g = ((a >> 8) & 255) + ((((b >> 8) & 255) - ((a >> 8) & 255)) * t >> 8);
  int bl = (a & 255) + (((b & 255) - (a & 255)) * t >> 8);
  return (r << 16) | (g << 8) | bl;
}

/* Count valid blocks in palette row `r`. */
static int row_len(int r){
  int n = 0;
  while (n < PAL_COLS && pal_blocks[r][n] != 0) n += 1;
  return n;
}

/* ---- day and night cycle ---- */

/* After T the hours fly by, HURRY ticks at a time, until this time of the day; -1 when
 * they do not. */
#define HURRY 72
static int hurry_to = -1;

int free_hurries(void){ return hurry_to >= 0; }

/* Compute daylight (44..256) and sky/fog colors for the current free_time. */
static void free_sky_colors(int t, int* out_day, int* out_below, int* out_level, int* out_above, int* out_water, int* out_sea){
  /* Four keyframe skies: 0 dawn, 1 noon, 2 evening, 3 night. */
  static int k_day[4]   = {148, 256, 144,  44};
  static int k_above[4] = {0x3A5894, 0x4688D4, 0x2A2658, 0x030612};
  static int k_level[4] = {0xE89868, 0xB8DAF2, 0xDE6A48, 0x0B1328};
  static int k_below[4] = {0x9C5848, 0x7EB4D8, 0x723446, 0x050814};
  static int k_water[4] = {0x1A4C66, 0x20688A, 0x183854, 0x040E1A};
  /* From above, as the water before the edge of the world looks (measured there). */
  static int k_sea[4]   = {0x253135, 0x285E74, 0x25262E, 0x000306};

  int q = (t / FREE_QUARTER) & 3;
  int next = (q + 1) & 3;
  int frac = ((t % FREE_QUARTER) * 256) / FREE_QUARTER;

  int day = k_day[q] + (((k_day[next] - k_day[q]) * frac) >> 8);
  int above = lerp_rgb(k_above[q], k_above[next], frac);
  int level = lerp_rgb(k_level[q], k_level[next], frac);
  int below = lerp_rgb(k_below[q], k_below[next], frac);
  int water = lerp_rgb(k_water[q], k_water[next], frac);

  /* Golden aurora shimmer after playing the eight-bell melody. */
  if (aurora_t > 0){
    int a = fx_min(aurora_t, 96);
    above = lerp_rgb(above, 0x3A8A78, a);
    level = lerp_rgb(level, 0xF0C878, a >> 1);
    day = fx_max(day, 150);
  }

  *out_day = day;
  *out_below = below;
  *out_level = level;
  *out_above = above;
  *out_water = water;
  *out_sea = lerp_rgb(k_sea[q], k_sea[next], frac);
}

/* Update the sky colors, ambient light target, and time-of-day music layers. */
static void update_day_state(int immediate){
  int day;
  int below;
  int level;
  int above;
  int water;
  int sea;
  free_sky_colors(st.free_time, &day, &below, &level, &above, &water, &sea);
  air_sea(FREE_SEA + 1, sea);
  realm_day_to(day);
  if (immediate){
    g_lighting->awake[0] = day;
    air_sky(below, level, above, water);
    while (air_day(day & ~7));
    crew_job(JOB_FACES, 0, WORLD_W / 2);
  } else if (sky_update_t <= 0){
    air_sky(below, level, above, water);
    sky_update_t = hurry_to < 0 ? 36 : 6;
  }

  /* Music: MUSIC_ISLAND voices rise with daylight and hush at night. */
  int layers = day >= 220 ? 0x1FF : day >= 165 ? 0x7F : day >= 110 ? 0x1F : 0x03;
  if (aurora_t > 0) layers = 0x1FF;
  if (layers != last_music_layers){
    audio_layers(layers);
    last_music_layers = layers;
  }
}

void free_set_phase(int phase){
  st.free_time = ((phase & 3) * FREE_QUARTER) % FREE_DAY_TICKS;
  sky_update_t = 0;
  update_day_state(1);
}

/* Let the time run to the next quarter (morning, noon, evening, night), or one further
 * if it is running already. */
static void next_phase(void){
  int from = hurry_to < 0 ? st.free_time : hurry_to;
  hurry_to = ((from / FREE_QUARTER + 1) & 3) * FREE_QUARTER;
  audio_effect(SFX_TIME_TURN, 165);
}

/* The time goes on by a tick, or by more. */
static void pass_time(void){
  if (hurry_to < 0){
    st.free_time = (st.free_time + 1) % FREE_DAY_TICKS;
    if (g_ticks % 20 == 0) update_day_state(0);
    return;
  }
  int left = (hurry_to - st.free_time + FREE_DAY_TICKS) % FREE_DAY_TICKS;
  st.free_time = (st.free_time + fx_min(left, HURRY)) % FREE_DAY_TICKS;
  if (left <= HURRY){
    hurry_to = -1;
    audio_hum(HUM_WIND, 0);
    audio_effect(SFX_TIME_TURN, 90);
  } else {
    audio_hum(HUM_WIND, 170);
  }
  update_day_state(0);
  /* The fog keeps up with the sky (realm_tick makes one more level). */
  for (int i = 0; i < 4; ++i) air_day(0);
}

/* ---- lifecycle ---- */

/* Give an inviting starter set of nine building blocks on a fresh island. */
static void give_starter_belt(void){
  static unsigned char starter[BELT] = {
    BLOCK_STONE, BLOCK_PLANKS, BLOCK_GLASS, BLOCK_LANTERN,
    BLOCK_FLOAT, BLOCK_FAN, BLOCK_HELM, BLOCK_WIRE, BLOCK_BELL0
  };
  for (int i = 0; i < BELT; ++i){
    st.kind[i] = starter[i];
    st.count[i] = 1;
  }
  st.slot = 0;
}

/* Common setup after entering a free-play island. */
static void free_begin_common(void){
  init_stars();
  pal_open = 0;
  pal_row = 0;
  pal_col = 0;
  pal_mx = (PAL_X0 + 8) << 4;
  pal_my = (PAL_Y0 + 8) << 4;
  pal_repeat = 0;
  last_music_layers = -1;
  sky_update_t = 0;
  hurry_to = -1;
  melody_step = 0;
  melody_t = 0;
  aurora_t = 0;
  chorus_step = 0;
  chorus_t = 0;
  for (int i = 0; i < SHOOTERS_MAX; ++i) shooters[i].life = 0;
  st.pick = 3;
  st.gifts = GIFT_BREATH | GIFT_KITE | GIFT_BELL | GIFT_WARMTH | GIFT_BLANKET;
  pl.lamp = LAMP_WARM;
  pl.flying = 0;
  /* Light Lamp 1 on the starting overlook immediately. */
  struct Thing* lamp = thing_find(THING_LAMP, 1);
  if (lamp && !lamp->state){
    lamp->state = 1;
    HERE->lamps |= 2u;
    HERE->lamp = 1;
    light_add(lamp->x >> FIX_SHIFT, (lamp->y >> FIX_SHIFT) + 2, lamp->z >> FIX_SHIFT, 16, HUE_WARM);
  }
  update_day_state(1);
}

int free_new(int seed){
  if (seed < 0) seed = -seed;
  seed = seed % 1000000;
  save_free_new(seed);
  st.free = 1;
  st.free_seed = seed;
  st.free_time = FREE_QUARTER - 1800; /* bright golden morning approaching noon */
  st.world = WORLD_ISLAND;
  st.pick = 3;
  st.gifts = GIFT_BREATH | GIFT_KITE | GIFT_BELL | GIFT_WARMTH | GIFT_BLANKET;
  give_starter_belt();
  if (realm_enter_free(seed)) return -1;
  free_begin_common();
  save_write();
  return 0;
}

int free_load(void){
  if (save_free_read()) return -1;
  int x = st.x;
  int y = st.y;
  int z = st.z;
  int yaw = st.yaw;
  int pitch = st.pitch;
  if (realm_enter_free(st.free_seed)) return -1;
  player_place(x, y, z, yaw);
  pl.pitch = pitch;
  free_begin_common();
  return 0;
}

/* ---- all-blocks palette (B key) ---- */

int free_palette_open(void){ return st.free && pal_open; }

void free_palette_toggle(void){
  if (!st.free) return;
  pal_open ^= 1;
  audio_effect(pal_open ? SFX_MENU_OPEN : SFX_MENU_BACK, 130);
}

void free_palette_pick(int block_type){
  if (!st.free || block_type <= 0 || block_type >= BLOCK_COUNT) return;
  st.kind[st.slot] = (unsigned char)block_type;
  st.count[st.slot] = 1;
}

/* Drive the dimmed all-blocks overlay with keyboard or mouse while the world ticks behind. */
void free_palette_tick(struct Input* in){
  if (!pal_open) return;
  if (in->slot) st.slot = in->slot - 1;
  if (in->scroll) st.slot = ((st.slot + in->scroll) % BELT + BELT) % BELT;

  /* Close on B, menu/backspace, or right-click. */
  if (in->pressed & (IN_PALETTE | IN_MENU | IN_PUT)){
    pal_open = 0;
    audio_effect(SFX_MENU_BACK, 130);
    return;
  }

  /* Mouse motion shifts virtual cursor over the grid. */
  if (in->turn || in->look){
    pal_mx = fx_clamp(pal_mx + (in->turn >> 3), PAL_X0 << 4, (PAL_X0 + PAL_COLS * PAL_DX - 1) << 4);
    pal_my = fx_clamp(pal_my - (in->look >> 3), PAL_Y0 << 4, (PAL_Y0 + PAL_ROWS * PAL_DY - 1) << 4);
    int nr = fx_clamp(((pal_my >> 4) - PAL_Y0) / PAL_DY, 0, PAL_ROWS - 1);
    int nc = fx_clamp(((pal_mx >> 4) - PAL_X0) / PAL_DX, 0, row_len(nr) - 1);
    if (nr != pal_row || nc != pal_col){
      pal_row = nr;
      pal_col = nc;
      audio_effect(SFX_MENU_MOVE, 70);
    }
  }

  /* WASD or directional controls step cells with clean key-repeat. */
  int moved = 0;
  int want_r = pal_row;
  int want_c = pal_col;
  if (pal_repeat > 0) pal_repeat -= 1;
  int step = (in->pressed & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT)) ||
             (pal_repeat == 0 && (in->held & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT)));
  if (step){
    if (in->held & IN_FORWARD) want_r = (pal_row + PAL_ROWS - 1) % PAL_ROWS;
    if (in->held & IN_BACK) want_r = (pal_row + 1) % PAL_ROWS;
    int len = row_len(want_r);
    if (want_c >= len) want_c = len - 1;
    if (in->held & IN_LEFT) want_c = (want_c + len - 1) % len;
    if (in->held & IN_RIGHT) want_c = (want_c + 1) % len;
    moved = want_r != pal_row || want_c != pal_col;
    if (moved){
      pal_row = want_r;
      pal_col = want_c;
      pal_mx = (PAL_X0 + pal_col * PAL_DX + 8) << 4;
      pal_my = (PAL_Y0 + pal_row * PAL_DY + 8) << 4;
      pal_repeat = (in->pressed & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT)) ? 14 : 6;
      audio_effect(SFX_MENU_MOVE, 90);
    }
  }

  /* E or left click puts the highlighted block into the active belt slot. */
  if (in->pressed & (IN_USE | IN_DIG)){
    int block = pal_blocks[pal_row][pal_col];
    if (block){
      free_palette_pick(block);
      audio_effect(SFX_MENU_PICK, 150);
    }
  }
}

/* ---- sandbox secrets ---- */

/* Launch a streaking shooting star across the high sky dome. */
static void launch_shooter(int yaw_off){
  for (int i = 0; i < SHOOTERS_MAX; ++i){
    if (shooters[i].life > 0) continue;
    int a = ((pl.yaw >> 4) + yaw_off + fx_random(&g_seed, 512) - 256) & ANGLE_MASK;
    int side = (a + 1024) & ANGLE_MASK;
    shooters[i].x = pl.x + fx_cos(a) * 64 - fx_cos(side) * 28;
    shooters[i].y = pl.y + (54 << FIX_SHIFT) + fx_random(&g_seed, 16 << FIX_SHIFT);
    shooters[i].z = pl.z + fx_sin(a) * 64 - fx_sin(side) * 28;
    shooters[i].vx = fx_cos(side) * 2;
    shooters[i].vy = -32000;
    shooters[i].vz = fx_sin(side) * 2;
    shooters[i].life = 45 + fx_random(&g_seed, 25);
    return;
  }
}

/* Secret 1 & 4: eight-bell melody triggers aurora + meadow bloom; all 8 crystals around a bell chime. */
void free_bell(int pitch, int x, int y, int z){
  if (!st.free || pitch < 0 || pitch > 7) return;
  int fx = (x << FIX_SHIFT) + FIX_HALF;
  int fy = (y << FIX_SHIFT) + FIX_HALF;
  int fz = (z << FIX_SHIFT) + FIX_HALF;

  /* Secret 1: play bell0..bell7 in order within 12 seconds per note. */
  if (pitch == melody_step){
    melody_step += 1;
    melody_t = 720;
    if (melody_step >= 8){
      melody_step = 0;
      aurora_t = 600;
      audio_moment(MOMENT_HEART, 0);
      static short hues[8] = {0x8E5, 0xFB5, 0xFEE, 0x5DF, 0xF6B, 0x45F, 0xDCF, 0xEFF};
      for (int k = 0; k < 8; ++k) spark_burst(fx, fy + FIX_ONE, fz, hues[k], 14, 5200 + k * 450, 7);
      /* Bloom a ring of wildflower meadow on natural grass around the bell. */
      edit_begin();
      for (int oz = -5; oz <= 5; ++oz){
        for (int ox = -5; ox <= 5; ++ox){
          if (ox * ox + oz * oz > 25) continue;
          int gx = x + ox;
          int gz = z + oz;
          for (int gy = y + 2; gy >= y - 4; --gy){
            if (world_get(gx, gy, gz) == BLOCK_GRASS && world_get(gx, gy + 1, gz) == BLOCK_AIR){
              set_block(gx, gy, gz, BLOCK_MEADOW);
              break;
            }
          }
        }
      }
      edit_end();
    }
  } else {
    melody_step = pitch == 0 ? 1 : 0;
    melody_t = melody_step ? 720 : 0;
  }

  /* Secret 4: check if all 8 crystal hues stand within 5 blocks of this bell. */
  int mask = 0;
  for (int oy = -3; oy <= 3; ++oy){
    for (int oz = -5; oz <= 5; ++oz){
      for (int ox = -5; ox <= 5; ++ox){
        int b = world_get(x + ox, y + oy, z + oz);
        if (b >= BLOCK_CRYSTAL_GREEN && b <= BLOCK_CRYSTAL_BLACK) mask |= 1 << (b - BLOCK_CRYSTAL_GREEN);
      }
    }
  }
  if (mask == 255 && chorus_step == 0){
    chorus_step = 1;
    chorus_t = 12;
    chorus_x = fx;
    chorus_y = fy;
    chorus_z = fz;
  }
}

/* Secret 2: a living root grown from a seed under 8 lamps blossoms into a great glowing tree. */
void free_root(int x, int y, int z){
  if (!st.free) return;
  int lamps = 0;
  for (int oy = -4; oy <= 6; ++oy){
    for (int oz = -8; oz <= 8; ++oz){
      for (int ox = -8; ox <= 8; ++ox){
        int b = world_get(x + ox, y + oy, z + oz);
        if (b == BLOCK_LANTERN || b == BLOCK_LAMP_ON) lamps += 1;
      }
    }
  }
  if (lamps < 8) return;
  /* Avoid re-growing if a palewood crown is already directly overhead. */
  if (world_get(x, y + 6, z) == BLOCK_PALEWOOD) return;
  edit_begin();
  for (int dy = 1; dy <= 10; ++dy){
    if (y + dy < WORLD_H - 4 && world_get(x, y + dy, z) == BLOCK_AIR) set_block(x, y + dy, z, BLOCK_PALEWOOD);
  }
  for (int dy = 7; dy <= 13; ++dy){
    int r = dy == 13 ? 2 : dy >= 11 ? 3 : 4;
    for (int oz = -r; oz <= r; ++oz){
      for (int ox = -r; ox <= r; ++ox){
        if (ox * ox + oz * oz > r * r + 1) continue;
        if (y + dy >= WORLD_H - 2 || world_get(x + ox, y + dy, z + oz) != BLOCK_AIR) continue;
        int b = ((ox + oz + dy) & 3) == 0 ? BLOCK_BLOSSOM : BLOCK_LEAVES;
        set_block(x + ox, y + dy, z + oz, b);
      }
    }
  }
  /* Hang four glowing teal glowcaps beneath the canopy rim. */
  for (int d = 0; d < 4; ++d){
    int gx = x + dir_x[d] * 3;
    int gz = z + dir_z[d] * 3;
    if (world_get(gx, y + 6, gz) == BLOCK_AIR) set_block(gx, y + 6, gz, BLOCK_GLOWCAP);
  }
  edit_end();
  audio_moment(MOMENT_FOUND, 0);
  spark_burst((x << FIX_SHIFT) + FIX_HALF, (y + 8) << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, 0xDF8, 48, 6000, 7);
}

/* Secret 3: ringing one's own bell high in the sky calls silver shooting stars. */
void free_own_bell(void){
  if (!st.free) return;
  if (pl.y >= (80 << FIX_SHIFT)){
    for (int i = 0; i < 4; ++i) launch_shooter(i * 140 - 210);
    audio_effect(SFX_MENU_OPEN, 170);
  }
}

/* ---- per-tick and per-frame hooks ---- */

void free_tick(struct Input* in){
  if (!st.free) return;
  pl.lamp = LAMP_WARM;
  pl.lost = 0;

  if (in->pressed & IN_TIME) next_phase();

  if (sky_update_t > 0) sky_update_t -= 1;
  pass_time();

  if (melody_t > 0 && --melody_t == 0) melody_step = 0;
  if (aurora_t > 0) aurora_t -= 1;

  /* Advance 8-crystal arpeggio chorus if active. */
  if (chorus_step > 0){
    if (--chorus_t <= 0){
      static short hues[8] = {0x8E5, 0xFB5, 0xFEE, 0x5DF, 0xF6B, 0x45F, 0xDCF, 0xEFF};
      int idx = chorus_step - 1;
      sound_at(SFX_BELL_0 + idx, chorus_x, chorus_y, chorus_z, 210);
      spark_burst(chorus_x, chorus_y + FIX_ONE, chorus_z, hues[idx], 16, 4600, 7);
      chorus_step += 1;
      chorus_t = 9;
      if (chorus_step > 8) chorus_step = 0;
    }
  }

  /* Advance shooting stars. */
  for (int i = 0; i < SHOOTERS_MAX; ++i){
    if (shooters[i].life <= 0) continue;
    shooters[i].x += shooters[i].vx;
    shooters[i].y += shooters[i].vy;
    shooters[i].z += shooters[i].vz;
    shooters[i].life -= 1;
  }
}

/* Emit a sky spot at unit direction (dx, dy, dz) * 96 blocks from camera. */
static void put_sky_spot(struct Frame* f, int dx, int dy, int dz, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots++];
  s->x = f->cam.x + dx * 96;
  s->y = f->cam.y + dy * 96;
  s->z = f->cam.z + dz * 96;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

/* The path that a low sun or the moon draws on the sea: small lights that come and go on
 * the water below it, all the way to the horizon. (x, y, z) is the way to the sun. */
#define GLINTS 56
#define GLINT_TIME 32                /* ticks from one place to the next */
#define GLINT_ROWS 100               /* no farther than this below the horizon */
#define GLINT_HIGH 45000             /* the sun's height (16.16 of the whole sky) at which there are none left */
#define SKY_FAR 94                   /* blocks: what is farther away is shown here, and as large */
static void draw_glitter(struct Frame* f, int x, int y, int z, int colour){
  int high = (f->cam.y >> 8) - ((FREE_SEA + 1) << 8);                      /* the eye over the water, 24.8 */
  int flat = fx_near_hypot(x, z);
  if (y > GLINT_HIGH || y < -3000 || high < 256 || flat < 4096 || g_lighting->under) return;
  int to_x = fx_div(x, flat);
  int to_z = fx_div(z, flat);
  int count = 8 + (GLINTS - 8) * (GLINT_HIGH - y) / (GLINT_HIGH + 3000);
  for (int i = 0; i < count && f->spots < SPOTS_MAX; ++i){
    int t = g_ticks + i * 53;
    unsigned dice = (unsigned)(t / GLINT_TIME * 769 + i * 7919);
    int bright = fx_sin(t % GLINT_TIME * (ANGLE_COUNT / 2) / GLINT_TIME) >> 13;       /* 0..7 */
    fx_random(&dice, 2);
    /* As many in every row of the picture, and the path is a little wider close by. */
    int row = 1 + fx_random(&dice, GLINT_ROWS);
    int aside = fx_random(&dice, 256) - 128;
    aside = aside * fx_abs(aside) / 128 * (5 + row / 3) / 128;
    int far = high * FOCAL / row;                                         /* where this row meets the sea, 24.8 */
    int px = f->cam.x + fx_mul(to_x, far << 8) - fx_mul(to_z, aside * (far / FOCAL) << 8);
    int pz = f->cam.z + fx_mul(to_z, far << 8) + fx_mul(to_x, aside * (far / FOCAL) << 8);
    int bx = px >> FIX_SHIFT;
    int bz = pz >> FIX_SHIFT;
    if (bx >= 0 && bx < WORLD_W && bz >= 0 && bz < WORLD_W && (world_get(bx, FREE_SEA, bz) != BLOCK_WATER || world_get(bx, FREE_SEA + 1, bz) != BLOCK_AIR)) continue;
    int near = fx_min(far, SKY_FAR << 8);
    struct Spot* s = &f->spot[f->spots++];
    s->x = f->cam.x + fx_mul(px - f->cam.x, fx_div(near, far));
    s->z = f->cam.z + fx_mul(pz - f->cam.z, fx_div(near, far));
    s->y = f->cam.y - (row * near / FOCAL << 8);
    s->size = (short)fx_max(near >> 10, 3);
    s->colour = (short)colour;
    s->glow = (short)(1 + bright);
    s->over = 0;
  }
}

void free_draw(struct Frame* f){
  if (!st.free) return;
  init_stars();

  /* Solar/lunar arc tilted ~35 deg so both sun and moon ride gracefully across the view. */
  int ang = (st.free_time * ANGLE_COUNT) / FREE_DAY_TICKS;
  int sun_y = (fx_sin(ang) * 3) >> 2;
  int sun_x = fx_cos(ang);
  int sun_z = (fx_sin(ang) * 2) / 3;

  /* Draw sun when above horizon (or just kissing it at dawn/dusk). */
  if (sun_y > -4000){
    int low = sun_y < 22000;
    int col = low ? 0x5AF : 0xBEF;
    int core = low ? 0x8DF : 0xEFF;
    put_sky_spot(f, sun_x, sun_y, sun_z, low ? 260 : 210, col, 7);
    put_sky_spot(f, sun_x, sun_y, sun_z, 68, core, 8);
    draw_glitter(f, sun_x, sun_y, sun_z, col);
  }

  /* Draw luminous pale moon on the opposite side of the sky at night/twilight. */
  if (-sun_y > -2000){
    put_sky_spot(f, -sun_x, -sun_y, -sun_z, 190, 0xFED, 6);
    put_sky_spot(f, -sun_x, -sun_y, -sun_z, 54, 0xFFF, 8);
    draw_glitter(f, -sun_x, -sun_y, -sun_z, 0xBA9);
  }

  /* Twinkling night stars fade in smoothly when daylight drops below 170. */
  int day = g_lighting->awake[0];
  if (day < 170 || aurora_t > 0){
    int count = day < 80 ? FREE_STARS : day < 125 ? 48 : 24;
    for (int i = 0; i < count && f->spots + 1 < SPOTS_MAX; ++i){
      int tw = fx_sin((g_ticks * 11 + i * 971) & ANGLE_MASK) >> 14;
      int sz = (i % 5 == 0) ? 40 + tw * 5 : 22 + tw * 3;
      put_sky_spot(f, star_dir[i * 3], star_dir[i * 3 + 1], star_dir[i * 3 + 2], sz, star_col[i], 7 + tw);
    }
  }

  /* Draw any streaking shooting stars. */
  for (int i = 0; i < SHOOTERS_MAX; ++i){
    if (shooters[i].life <= 0 || f->spots + 2 > SPOTS_MAX) continue;
    struct Spot* s = &f->spot[f->spots++];
    s->x = shooters[i].x; s->y = shooters[i].y; s->z = shooters[i].z;
    s->size = 44; s->colour = 0xFFF; s->glow = 8; s->over = 0;
    s = &f->spot[f->spots++];
    s->x = shooters[i].x - shooters[i].vx * 2;
    s->y = shooters[i].y - shooters[i].vy * 2;
    s->z = shooters[i].z - shooters[i].vz * 2;
    s->size = 24; s->colour = 0xFED; s->glow = 5; s->over = 0;
  }

  /* Draw the dimmed all-blocks palette overlay when B is open. */
  if (!pal_open) return;
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 3);
  for (int r = 0; r < PAL_ROWS; ++r){
    int y = PAL_Y0 + r * PAL_DY;
    hud_text(f, 8, y + 4, pal_names[r], r == pal_row ? 0 : 4);
    int len = row_len(r);
    for (int c = 0; c < len; ++c){
      int x = PAL_X0 + c * PAL_DX;
      if (r == pal_row && c == pal_col){
        hud_box(f, x - 2, y - 1, 18, 18, 0x7DF, 0);
        hud_box(f, x - 1, y, 16, 16, 0x223, 0);
      }
      if (f->flats < FLATS_MAX){
        struct Flat* fl = &f->flat[f->flats++];
        fl->kind = FLAT_CUBE;
        fl->what = pal_blocks[r][c];
        fl->x = (short)x;
        fl->y = (short)y;
        fl->w = 0;
        fl->h = 0;
        fl->colour = 0;
        fl->fade = 0;
      }
    }
  }
  char* word = pal_words[pal_row * PAL_COLS + pal_col];
  hud_text(f, (VIEW_W - hud_width(word)) / 2, PAL_Y0 + PAL_ROWS * PAL_DY + 2, word, 0);
}
