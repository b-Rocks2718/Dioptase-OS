/* Creative play at will (s_pack.h): one page with the hour of the day as a band in the colours
 * of the sky, the weather, how fast one flies, whether creatures come by themselves; the lands
 * and the places that one can go to at once; and all creatures, to be called with a click. */
#include "s_ui.h"
#include "s_pack.h"
#include "s_lore.h"
#include "s_mob.h"

#define PANE_X 6
#define PANE_Y 5
#define PANE_W 308
#define PANE_H 200
#define LINE_Y 208
#define BAND_X 16
#define BAND_Y 22
#define BAND_H 12
#define HOURS 48                     /* pieces of the band, six pixels each */
#define SKY_Y 42
#define LAND_X 16
#define LAND_Y 67
#define PLACE_Y 89
#define FIGURES_X 9
#define FIGURES_Y 116
#define FIGURE_STEP 43
#define LAND_COUNT 14
#define PLACES 12
#define AT_HOUR 0
#define AT_STILL 60
#define AT_WEATHER 70
#define AT_WING 80
#define AT_WILD 85
#define AT_BACK 90
#define AT_LAND 100
#define AT_PLACE 120
#define AT_FIGURE 140

static int made;                     /* steps of the figures that are drawn */
/* A search goes on for some ticks: for which land, and how far round it has come. */
static int seeking = -1;
static int ring;
static int along;
#define RING 56                      /* blocks from one ring to the next, and between two looks on it */
#define RINGS 80
#define LOOKS 40                     /* a tick */

/* A land and what it is known by. */
struct Goal {
  short what;                        /* BIOME_*, or PLACE_* */
  short sign;                        /* an item; or minus one of s_icons.h */
  char* name;                        /* of a place */
};
static struct Goal goals[LAND_COUNT] = {
  {BIOME_MEADOW, BLOCK_MEADOW, 0}, {BIOME_BROADWOOD, BLOCK_LEAVES, 0}, {BIOME_PINEFELL, BLOCK_SAPLING_PINE, 0}, {BIOME_WHITE_CROWN, BLOCK_SNOW, 0},
  {BIOME_DUNES, BLOCK_DUNE, 0}, {BIOME_REDSTEPS, BLOCK_REDROCK, 0}, {BIOME_CAPWOOD, BLOCK_CAP_RED, 0}, {BIOME_MIRE, BLOCK_LILYPAD, 0},
  {BIOME_SHARDLANDS, BLOCK_CRYSTAL_VIOLET, 0}, {BIOME_ASHLANDS, BLOCK_BASALT, 0}, {BIOME_BLOSSOM, BLOCK_BLOSSOM, 0}, {BIOME_SHALLOWS, BLOCK_CORAL_RED, 0},
  {BIOME_DEEP, BLOCK_WATER, 0}, {BIOME_BEACH, BLOCK_SAND, 0}};
static struct Goal places[PLACES] = {
  {PLACE_GEODE + HEART_GREEN, BLOCK_CRYSTAL_GREEN, "GREEN GEODE"}, {PLACE_GEODE + HEART_BLUE, BLOCK_CRYSTAL_BLUE, "BLUE GEODE"},
  {PLACE_GEODE + HEART_WHITE, BLOCK_CRYSTAL_WHITE, "WHITE GEODE"}, {PLACE_GEODE + HEART_YELLOW, BLOCK_CRYSTAL_YELLOW, "YELLOW GEODE"},
  {PLACE_GATE, BLOCK_SOCKET, "GATE"}, {PLACE_TOWER, BLOCK_OLD_PILLAR, "TOWER"}, {PLACE_TEMPLE, BLOCK_OLD_CARVED, "TEMPLE"}, {PLACE_HALL, BLOCK_CHEST, "HALL"},
  {PLACE_WORKSHOP, BLOCK_GEARWALL, "WORKSHOP"}, {PLACE_WRECK, BLOCK_SAILCLOTH, "WRECK"}, {PLACE_CAMP, BLOCK_TORCH, "CAMP"}, {PLACE_SMALL, BLOCK_OLD_BRICK, "RUIN"}};

void will_show(void){
  made = 0;
  seeking = -1;
}

/* The colour of the sky at a piece of the band. */
static int hour_colour(int i){
  static short colours[HOURS] = {
    0x89D, 0xBAA, 0xCA8, 0xDA7, 0xEB7, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6,
    0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xEB6, 0xDA7, 0xCA8, 0xAAB, 0x89D, 0x78E, 0x76C, 0x859,
    0x745, 0x633, 0x522, 0x421, 0x421, 0x421, 0x421, 0x421, 0x421, 0x421, 0x421, 0x421, 0x522, 0x633, 0x745, 0x769};
  return colours[i];
}

/* The nearest place that a land is, some looks a tick: 1 when it has been found or given up. */
static int seek(void){
  int X = win_x + (pl.x >> FIX_SHIFT);
  int Z = win_z + (pl.z >> FIX_SHIFT);
  for (int n = 0; n < LOOKS; ++n){
    int side = along / (2 * ring);
    int at = (along % (2 * ring) - ring) * RING;
    int out = ring * RING;
    int x = X + (side == 0 ? at : side == 1 ? out : side == 2 ? -at : -out);
    int z = Z + (side == 0 ? -out : side == 1 ? at : side == 2 ? out : -at);
    /* Not its very edge: a little further on it should be the same. */
    if (terra_biome(x, z) == seeking && terra_biome(x + 14, z + 9) == seeking && terra_biome(x - 9, z - 14) == seeking){
      sand_travel(win_realm, x, 0, z);
      return 1;
    }
    along += 1;
    if (along < 8 * ring) continue;
    along = 0;
    ring += 1;
    if (ring > RINGS){
      audio_effect(SFX_MENU_BACK, 120);
      return 1;
    }
  }
  return 0;
}

/* Go to where a place is seen well: some way off, about as high, no trees between. */
static void before(int* place){
  int best = 1 << 20;
  int X = place[0];
  int Z = place[2];
  for (int i = 0; i < 48; ++i){
    int a = i * ANGLE_COUNT / 16 + i / 16 * 80 & ANGLE_MASK;
    int far = 15 + i / 16 * 5;
    int x = place[0] + (fx_cos(a) * far >> FIX_SHIFT);
    int z = place[2] + (fx_sin(a) * far >> FIX_SHIFT);
    int h = terra_height(x, z);
    int bad = fx_abs(h - place[1]) * 2 + (h < TERRA_SEA ? 30 : 0) + i / 16 * 2;
    for (int k = 0; k < 4; ++k) bad += fx_max(terra_far(x + (place[0] - x) * k / 6, z + (place[2] - z) * k / 6) - h - 1, 0) * 3;
    if (bad >= best) continue;
    best = bad;
    X = x;
    Z = z;
    pl.yaw = ((a + 2048) & ANGLE_MASK) << 4;
  }
  sb.yaw = pl.yaw;
  pl.pitch = 1000;
  sand_travel(win_realm, X, 0, Z);
}

/* A click on something. 1: the page closes. */
static int choose(int id){
  char* name;
  if (id >= AT_HOUR && id < AT_HOUR + HOURS) sky_hour(id * (DAY_TICKS / HOURS));
  else if (id == AT_STILL) sb.still ^= 1;
  else if (id >= AT_WEATHER && id < AT_WEATHER + 4) sb.weather = id - AT_WEATHER;
  else if (id >= AT_WING && id < AT_WING + 4) sb.wing = (id - AT_WING) ^ (id - AT_WING < 2);
  else if (id == AT_WILD) sb.wild ^= 1;
  else if (id >= AT_LAND && id < AT_LAND + LAND_COUNT){
    seeking = goals[id - AT_LAND].what;
    ring = 1;
    along = 0;
  } else if (id >= AT_PLACE && id < AT_PLACE + PLACES){
    int out[3];
    if (!terra_nearest(places[id - AT_PLACE].what, win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT), 3000, out)){
      audio_effect(SFX_MENU_BACK, 120);
      return 0;
    }
    if (id - AT_PLACE < 4) sand_travel(win_realm, out[0] - 6, out[1], out[2]);        /* into the hall of the geode */
    else before(out);
    return 1;
  } else if (id >= AT_FIGURE && figure_kind(id - AT_FIGURE, &name)){
    int kind = figure_kind(id - AT_FIGURE, &name);
    int a = (pl.yaw >> 4) + mob_random(400) - 200;
    int far = 5 + mob_random(3);
    int x = pl.x + fx_cos(a & ANGLE_MASK) * far;
    int z = pl.z + fx_sin(a & ANGLE_MASK) * far;
    int y = pl.y + (kind == MOB_BIRD ? FIX_ONE * 4 : 4000);
    /* On a slope it stands on the slope. */
    for (int n = 0; n < 12 && !body_fits(x, y, z, mob_kinds[kind].half, mob_kinds[kind].height); ++n) y += FIX_ONE;
    int at = mob_new(kind, x, y, z);
    if (at >= 0) mobs[at].yaw = (a + 2048) & ANGLE_MASK;
  }
  return 0;
}

int will_tick(struct Input* in){
  if (made < FIGURE_STEPS) figure_make(made++);
  if (seeking >= 0 && seek()){
    seeking = -1;
    if (ring <= RINGS) return 1;
  }
  ui_clear();
  for (int i = 0; i < HOURS; ++i) ui_target(BAND_X + i * 6, BAND_Y - 9, 6, BAND_H + 11, AT_HOUR + i);
  ui_target(BAND_X, SKY_Y - 2, 22, 20, AT_STILL);
  for (int i = 0; i < 4; ++i) ui_target(BAND_X + 34 + i * 24, SKY_Y - 2, 24, 20, AT_WEATHER + i);
  for (int i = 0; i < 4; ++i) ui_target(BAND_X + 166 + i * 13, SKY_Y - 2, 13, 20, AT_WING + i);
  ui_target(BAND_X + 246, SKY_Y - 2, 42, 20, AT_WILD);
  for (int i = 0; i < LAND_COUNT; ++i) ui_target(LAND_X + i * 21, LAND_Y - 1, 21, 20, AT_LAND + i);
  for (int i = 0; i < PLACES; ++i) ui_target(LAND_X + 21 + i * 21, PLACE_Y - 1, 21, 20, AT_PLACE + i);
  char* name;
  for (int i = 0; figure_kind(i, &name); ++i) ui_target(FIGURES_X + i % 7 * FIGURE_STEP, FIGURES_Y + i / 7 * 43, 42, 41, AT_FIGURE + i);
  ui_target(PANE_X + 4, LINE_Y, 26, 21, AT_BACK);
  ui_look(in, 0);
  if (in->pressed & (IN_PALETTE | IN_MENU | IN_MAP | IN_BOOK)){
    audio_effect(SFX_MENU_BACK, 90);
    return 1;
  }
  /* The hour can be drawn along the band. */
  if (!ui.left && ui.over >= AT_HOUR && ui.over < AT_HOUR + HOURS && (in->held & IN_DIG)) choose(ui.over);
  if (!ui.left) return 0;
  audio_effect(SFX_MENU_PICK, 100);
  if (ui.over == AT_BACK){
    all_show();
    return 2;
  }
  return choose(ui.over);
}

void will_draw(struct Frame* f){
  ui_pane(f, PANE_X, PANE_Y, PANE_W, PANE_H);
  ui_pane(f, PANE_X, LINE_Y, PANE_W, 22);
  for (int i = 0; i < HOURS; ++i) hud_box(f, BAND_X + i * 6, BAND_Y, 6, BAND_H, hour_colour(i), 0);
  int x = BAND_X + sb.time / (DAY_TICKS / 288);
  hud_box(f, x - 1, BAND_Y - 1, 3, BAND_H + 2, 0x211, 0);
  hud_box(f, x, BAND_Y - 1, 1, BAND_H + 2, UI_GOLD, 0);
  ui_sign(f, sb.time >= NIGHT_FROM ? SICON_MOON : SICON_SUN, fx_clamp(x - 5, BAND_X, BAND_X + 277), BAND_Y - 13, 0);
  int id = ui.over;
  /* Time stands still, or goes on. */
  ui_sign(f, SICON_TIME, BAND_X + 4, SKY_Y + 2, sb.still ? 5 : id == AT_STILL ? 0 : 1);
  if (sb.still) ui_sign(f, SICON_CROSS, BAND_X + 10, SKY_Y + 6, 0);
  static short weathers[4] = {SICON_DICE, SICON_SUN, SICON_CLOUD, SICON_RAIN};
  for (int i = 0; i < 4; ++i){
    ui_sign(f, weathers[i], BAND_X + 40 + i * 24, SKY_Y + 2, i == sb.weather ? 0 : id == AT_WEATHER + i ? 2 : 5);
    if (i == sb.weather) hud_box(f, BAND_X + 39 + i * 24, SKY_Y + 15, 13, 1, UI_GOLD, 0);
  }
  ui_sign(f, SICON_BOON_LIGHT, BAND_X + 147, SKY_Y, 0);
  for (int i = 0; i < 4; ++i) hud_box(f, BAND_X + 167 + i * 13, SKY_Y + 11 - i * 3, 10, 4 + i * 3, i <= (sb.wing ^ (sb.wing < 2)) ? 0x7CF : id == AT_WING + i ? 0x998 : 0x544, 0);
  ui_thing(f, ITEM_GLOOM, 0, BAND_X + 248, SKY_Y, sb.wild ? 0 : 4);
  ui_sign(f, sb.wild ? SICON_TICK : SICON_CROSS, BAND_X + 270, SKY_Y + 4, id == AT_WILD ? 0 : 1);
  for (int i = 0; i < LAND_COUNT; ++i) ui_thing(f, goals[i].sign, 0, LAND_X + 2 + i * 21, LAND_Y, 0);
  for (int i = 0; i < PLACES; ++i) ui_thing(f, places[i].sign, 0, LAND_X + 23 + i * 21, PLACE_Y, 0);
  char* name = 0;
  char* here = 0;
  for (int i = 0; figure_kind(i, &name); ++i){
    x = FIGURES_X + i % 7 * FIGURE_STEP;
    int y = FIGURES_Y + i / 7 * 43;
    hud_box(f, x, y, 42, 41, 0x544, 0);
    if (made > i * 3 + 2) figure_draw(f, i, x - 2, y + 2);
    if (id != AT_FIGURE + i) continue;
    ui_frame(f, x, y, 42, 41, UI_PALE);
    here = name;
  }
  if (id >= AT_LAND && id < AT_LAND + LAND_COUNT){
    ui_frame(f, LAND_X + 1 + (id - AT_LAND) * 21, LAND_Y - 1, 18, 18, UI_PALE);
    here = land_name(goals[id - AT_LAND].what);
  }
  if (id >= AT_PLACE && id < AT_PLACE + PLACES){
    ui_frame(f, LAND_X + 22 + (id - AT_PLACE) * 21, PLACE_Y - 1, 18, 18, UI_PALE);
    here = places[id - AT_PLACE].name;
  }
  ui_sign(f, SICON_BACK, PANE_X + 9, LINE_Y + 7, id == AT_BACK ? 0 : 4);
  if (seeking >= 0){
    /* It looks round for it: three dots that go on. */
    here = land_name(seeking);
    for (int i = 0; i < 3; ++i) if ((g_ticks >> 4) % 4 > i) hud_box(f, PANE_X + PANE_W - 26 + i * 6, LINE_Y + 10, 3, 3, UI_GOLD, 0);
  }
  if (here) hud_text(f, PANE_X + 34, LINE_Y + 5, here, 0);
  ui_pointer(f, NULL);
}
