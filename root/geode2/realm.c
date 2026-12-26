/* A world as a whole (game.h): entering it, its lamps and suns, the day that comes, what
 * grows in the light, and its music. */
#include "game.h"
#include "plat.h"
#include "air.h"
#include "crew.h"
#include "body.h"
#include "models.h"

void life_clear(void);
void life_tick(void);
void life_draw(struct Frame* f);

/* What a world is called, hears and shines like. */
struct Realm {
  char* file;
  char* name;                        /* shown for a moment when one gets there; NULL: not */
  short music;
  short room;
  short note;                        /* audio.h: the world a moment is keyed to */
  short crystal;                     /* index into Lighting.crystal, -1 for all */
};
static struct Realm realms[WORLD_COUNT] = {
  {"/geode2/data/island.geo", "THE ISLAND", MUSIC_ISLAND, ROOM_ISLAND, 0, -1},
  {"/geode2/data/underwood.geo", "UNDERWOOD", MUSIC_UNDERWOOD, ROOM_UNDERWOOD, 1, 0},
  {"/geode2/data/still_sea.geo", "THE STILL SEA", MUSIC_STILL_SEA, ROOM_SEA_CAVE, 2, 1},
  {"/geode2/data/drift.geo", "THE DRIFT", MUSIC_DRIFT, ROOM_DRIFT, 3, 2},
  {"/geode2/data/works.geo", "THE WORKS", MUSIC_WORKS, ROOM_WORKS, 4, 3},
  {"/geode2/data/hush.geo", "THE HUSH", MUSIC_HUSH, ROOM_HUSH, 5, 4},
  {"/geode2/data/sampler.geo", NULL, MUSIC_UNDERWOOD, ROOM_UNDERWOOD, 1, 0},
  {"/geode2/data/ember.geo", "THE EMBER", MUSIC_EMBER, ROOM_SMALL, 6, 5},
  {"/geode2/data/nursery.geo", "THE NURSERY", MUSIC_NURSERY, ROOM_SMALL, 7, 6},
  {"/geode2/data/obsidian.geo", NULL, MUSIC_OBSIDIAN, ROOM_SMALL, 8, 7},
  {"/geode2/data/rind.geo", NULL, MUSIC_RIND, ROOM_RIND, 8, -1},
  {"/geode2/data/meadow.geo", NULL, MUSIC_TITLE, ROOM_DRIFT, 0, -1},
  {"/geode2/data/hearts.geo", NULL, MUSIC_NONE, ROOM_SMALL, 0, -1}};

/* How long a dawn takes, and how bright crystals are that sleep. */
#define DAWN 600
#define ASLEEP 80
/* What comes through of the day while a region sleeps, of 256: ground and walls that lie
 * open to the sky can just be told from what does not. In the Hush nothing. */
#define TWILIGHT 34
static int twilight(void){ return st.world == WORLD_HUSH ? 0 : TWILIGHT; }
static int rising;                   /* the region whose sun is rising, or -1 */
static int rise_time;
static int shown_day;                /* the day in the air, following the player slowly */
static int island_day;               /* what the island's light goes to */
static int stepped;                  /* when it took its last step */

void realm_day_to(int day){ island_day = day; }

int realm_awake(int region){ return g_lighting->awake[region]; }

int day_at(int x, int z){
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W) return 0;
  return g_day[CELL(x, z)];
}

/* The layers of the music by what shines. */
static void set_layers(void){
  int layers = 1;
  int lit = 0;
  for (int i = 1; i < LAMPS_MAX; ++i) lit += HERE->lamps >> i & 1;
  if (st.world == WORLD_ISLAND) layers = island_layers();
  else {
    if (lit >= 2) layers |= 2;
    for (int r = 1; r < 4; ++r) if (HERE->suns >> r & 1) layers |= 2 << r;
    if (HERE->suns & 1) layers |= 32;
  }
  audio_layers(layers);
}

/* How bright the crystals are: a little more with every sun. */
static void set_crystals(void){
  int bright = ASLEEP;
  for (int r = 0; r < 4; ++r) bright += g_lighting->awake[r] * 44 >> 8;
  int which = realms[st.world].crystal;
  if (st.world == WORLD_ISLAND) return;                              /* w_island.c */
  for (int i = 0; i < 8; ++i) if (which < 0 || i == which) air_crystal(i, which < 0 ? 200 : bright);
}

/* How long the parts of the last world's coming up have taken (geode2 visit). */
int realm_took[REALM_PARTS];
static int part_since;
/* Record how many jiffies the given world-loading stage took in realm_took and reset the stage timer. */
static void part_done(int part){
  int now = plat_clock();
  realm_took[part] = now - part_since;
  part_since = now;
}

/* The columns and colours of a world whose blocks are there; its light follows when
 * everything that shines has been put into it (light_world). */
static void raise(int world){
  crew_job(JOB_COLUMNS, 0, WORLD_W / FOUND_ROWS);
  light_begin();
  part_done(1);
  air_world(world);
  part_done(2);
}

/* Read a world. 0, or -1 if there is no such file. */
static int load(int world){
  part_since = plat_clock();
  /* The last world's light may still be in somebody's hands. */
  crew_settle();
  edit_clear();
  if (world_read(realms[world].file)) return -1;
  save_edits_read(world);
  edit_apply();
  for (int r = 0; r < 4; ++r) g_lighting->awake[r] = (HERE->suns >> r & 1) || ending_running() ? 256 : twilight();
  world_prepare();
  island_day = g_lighting->awake[0];
  part_done(0);
  raise(world);
  return 0;
}

int realm_enter(int world, int entry, int number){
  int came_from = st.world;
  int x = 120 << FIX_SHIFT;
  int y = 60 << FIX_SHIFT;
  int z = 120 << FIX_SHIFT;
  int yaw = 0;
  if (!ending_running()) audio_music(MUSIC_NONE);
  if (g_edit_count && came_from != world) save_edits_write(came_from);
  st.world = world;
  if (load(world)) return -1;
  /* Where to stand. */
  int found = 0;
  for (int pass = 0; pass < 2 && !found; ++pass){
    for (int i = 0; i < g_mark_count && !found; ++i){
      struct Mark* m = &g_marks[i];
      if (pass == 0 ? m->kind != entry || (entry == MARK_LAMP && m->p[0] != number) || (entry == MARK_EXIT && m->name != number) : m->kind != MARK_START) continue;
      x = m->x;
      y = m->y;
      z = m->z;
      yaw = m->yaw << 4;
      found = 1;
      if (pass == 0 && entry == MARK_LAMP) x += FIX_ONE + FIX_HALF;
    }
  }
  player_place(x, y, z, yaw);
  sparks_clear();
  sim_find();
  body_clear();
  body_from_marks();
  save_bodies_back();
  things_from_marks();
  life_clear();
  rising = -1;
  HERE->seen += 1;
  world_begin();
  part_done(3);
  water_settle();
  part_done(4);
  light_world();
  part_done(5);
  shown_day = day_at(x >> FIX_SHIFT, z >> FIX_SHIFT);
  set_crystals();
  air_settle();
  while (air_day(shown_day & ~7));
  part_done(6);
  audio_room(realms[world].room);
  if (!ending_running()){
    audio_music(realms[world].music);
    set_layers();
    if (realms[world].name) game_title(realms[world].name);
  }
  return 0;
}

/* Generate a procedural free-play island from `seed`, apply any saved free edits,
 * light it, settle its springs/brooks, and place the player at the scenic start. */
int realm_enter_free(int seed){
  audio_music(MUSIC_NONE);
  crew_settle();
  st.world = WORLD_ISLAND;
  edit_clear();
  land_make(seed);
  save_edits_read(WORLD_ISLAND);
  edit_apply();
  if (!g_edit_count) land_stocks();
  for (int r = 0; r < 4; ++r) g_lighting->awake[r] = 240;
  island_day = 240;
  raise(WORLD_ISLAND);
  int x = 120 << FIX_SHIFT;
  int y = 60 << FIX_SHIFT;
  int z = 120 << FIX_SHIFT;
  int yaw = 0;
  for (int i = 0; i < g_mark_count; ++i){
    if (g_marks[i].kind != MARK_START) continue;
    x = g_marks[i].x;
    y = g_marks[i].y;
    z = g_marks[i].z;
    yaw = g_marks[i].yaw << 4;
    break;
  }
  player_place(x, y, z, yaw);
  sparks_clear();
  sim_find();
  body_clear();
  body_from_marks();
  save_bodies_back();
  things_from_marks();
  life_clear();
  rising = -1;
  HERE->seen += 1;
  water_settle();
  light_world();
  shown_day = day_at(x >> FIX_SHIFT, z >> FIX_SHIFT);
  for (int i = 0; i < 8; ++i) air_crystal(i, 220);
  air_settle();
  while (air_day(shown_day & ~7));
  audio_room(ROOM_ISLAND);
  audio_music(MUSIC_ISLAND);
  audio_layers(0x1FF);
  return 0;
}

void realm_start(void){
  struct Mark* m = mark_find(MARK_START, 0);
  if (m) player_place(m->x, m->y, m->z, m->yaw << 4);
  sparks_clear();
  audio_music(realms[st.world].music);
  set_layers();
  if (realms[st.world].name) game_title(realms[st.world].name);
}

/* ---- light that comes ---- */

/* A few sparks go from a lamp to the next ones that are dark. */
void realm_point(struct Thing* t, int count){
  int top = t->y + 176000;
  for (int k = 1; k < 6 && t->mark; ++k){
    struct Thing* next = t->mark->p[k] ? thing_find(THING_LAMP, t->mark->p[k]) : NULL;
    if (!next || next->state) continue;
    int far = fx_near_hypot(next->x - t->x, next->z - t->z) >> FIX_SHIFT;
    for (int i = 0; i < count; ++i) spark_fly(t->x, top, t->z, next->x, next->y + 176000, next->z, 0x6CF, 100 + far * 4 + i * 28);
  }
}

void realm_lamp(struct Thing* t){
  st.worlds[st.world].lamp = t->number;
  if (t->state){
    pl.lamp = lamp_full();
    game_lamps();
    return;
  }
  t->state = 1;
  HERE->lamps |= 1u << t->number;
  light_add(t->x >> FIX_SHIFT, (t->y >> FIX_SHIFT) + 2, t->z >> FIX_SHIFT, 16, HUE_WARM);
  int top = t->y + 176000;
  spark_burst(t->x, top, t->z, 0x7CF, 40, 5000, 6);
  audio_moment(MOMENT_LAMP, realms[st.world].note);
  pl.lamp = lamp_full();
  realm_point(t, 4);
  set_layers();
  world_lamp(t);
  save_write();
}

void realm_sun(int region){
  if (HERE->suns >> region & 1) return;
  HERE->suns |= 1 << region;
  if (region) world_sun(region);
  rising = region;
  rise_time = 0;
  struct Thing* t = thing_find(THING_SUN, region);
  if (t){
    t->state = 1;
    t->timer = 0;
    spark_burst(t->x, t->y, t->z, 0xEFE, 120, 9000, 8);
  }
  audio_moment(region ? MOMENT_SUN : MOMENT_HEART, realms[st.world].note);
  g_quake = 60;
  save_write();
}

void realm_heart(void){ world_heart(); }

/* What grows in the light: the dead ground of a world becomes this. */
static int grown(int world, int type, int chance){
  if (world == WORLD_UNDERWOOD || world == WORLD_SAMPLER){
    if (type == BLOCK_HUMUS || type == BLOCK_LOAM) return chance < 190 ? BLOCK_MOSS : 0;
    if (type == BLOCK_MUDSTONE) return chance < 90 ? BLOCK_MOSSROCK : 0;
  } else if (world == WORLD_STILL_SEA){
    if (type == BLOCK_CORAL_DEAD) return chance < 128 ? BLOCK_CORAL_RED : BLOCK_CORAL_GOLD;
  } else if (world == WORLD_DRIFT){
    if (type == BLOCK_CLOUDSTONE) return chance < 100 ? BLOCK_WINDGRASS : 0;
  }
  return 0;
}

/* The same number for the same column at any time: 0..255. */
static int chance_of(int x, int z){
  unsigned h = (unsigned)(x * 374761393 + z * 668265263);
  h = (h ^ h >> 13) * 1274126177u;
  return (int)(h >> 24);
}

/* Some columns get what they have coming to them, if it is day there and the wave that
 * goes out from the sun's foot has reached them. */
static void grow(void){
  for (int i = 0; i < 40; ++i){
    int x = fx_random(&g_seed, WORLD_W);
    int z = fx_random(&g_seed, WORLD_W);
    if (day_at(x, z) < 150) continue;
    int floor = (int)MARCH_FLOOR(g_march[CELL(x, z)]);
    if (floor < 1) continue;
    int to = grown(st.world, VOX(x, floor - 1, z), chance_of(x, z));
    if (!to || VOX(x, floor, z) != BLOCK_AIR) continue;
    set_passing(x, floor - 1, z, to);
    int px = pl.x >> FIX_SHIFT;
    int pz = pl.z >> FIX_SHIFT;
    if (fx_abs(px - x) < 30 && fx_abs(pz - z) < 30) spark((x << FIX_SHIFT) + FIX_HALF, floor << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, 0, 700, 0, 0x5E9, 40, 3);
  }
}

/* The dawn goes on, whenever the crew has done with the last step of it. */
static void dawn(void){
  if (st.world == WORLD_ISLAND){
    int now = g_lighting->awake[0];
    int gap = !st.free ? 30 : free_hurries() ? 0 : 180;
    int step = free_hurries() ? 28 : 12;
    if (now == island_day || crew_later_left() || g_ticks - stepped < gap) return;
    stepped = g_ticks;
    g_lighting->awake[0] = now < island_day ? fx_min(now + step, island_day) : fx_max(now - step, island_day);
    crew_later(JOB_FACES, 0, WORLD_W / 2);
    return;
  }
  if (rising < 0) return;
  rise_time += 1;
  if (crew_later_left()) return;
  /* By sixteenths: a colour on the screen has no more steps. */
  int now = fx_max(fx_min(rise_time * 256 / DAWN, 256) & ~15, twilight());
  if (now == g_lighting->awake[rising]){
    if (now < 256) return;
    rising = -1;
    set_layers();
    return;
  }
  g_lighting->awake[rising] = now;
  crew_later(JOB_FACES, 0, WORLD_W / 2);
  set_crystals();
}

/* ---- wind ---- */

/* The zones of wind: a tube along the yaw of its mark, half as wide, high and long as the
 * mark says; with flag 1 it blows upwards. */
#define WIND_NEAR (16 << FIX_SHIFT)
#define WIND_SEEN (40 << FIX_SHIFT)
#define WIND_LIGHT 0xFEC
void realm_wind(int x, int y, int z, int* push_x, int* push_y, int* push_z){
  static int windy;
  int loud = 0;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_ZONE || m->p[0] != ZONE_WIND) continue;
    int dx = x - m->x;
    int dy = y - m->y;
    int dz = z - m->z;
    int c = fx_cos(m->yaw);
    int s = fx_sin(m->yaw);
    int along = fx_mul(dx, c) + fx_mul(dz, s);
    int aside = fx_mul(dz, c) - fx_mul(dx, s);
    int wide = m->p[1] << FIX_SHIFT;
    int high = m->p[2] << FIX_SHIFT;
    int length = m->p[3] << FIX_SHIFT;
    int near = fx_abs(along) < length && fx_abs(dy) < high && fx_abs(aside) < wide;
    /* What it carries shows where it is and where it goes: more of it to whoever is near, or
     * they would believe that the ground moves. */
    int far = fx_near_hypot(dx, dz) - length;
    if (g_ticks % (far < WIND_NEAR ? 3 : 8) == 0 && far < WIND_SEEN){
      int a = fx_random(&g_seed, 2 * length) - length;
      int b = fx_random(&g_seed, 2 * wide) - wide;
      int sx = m->x + fx_mul(a, c) - fx_mul(b, s);
      int sz = m->z + fx_mul(a, s) + fx_mul(b, c);
      int sy = m->y + fx_random(&g_seed, 2 * high) - high;
      /* Three behind each other: a streak. */
      for (int k = 0; k < 3; ++k){
        int back = k * 14000;
        if (m->flags & 1) spark(sx, sy - back, sz, 0, 7000, 0, WIND_LIGHT, 50 - 8 * k, 6 - 2 * k);
        else spark(sx - fx_mul(back, c), sy, sz - fx_mul(back, s), c >> 3, 0, s >> 3, WIND_LIGHT, 50 - 8 * k, 6 - 2 * k);
      }
    }
    loud = fx_max(loud, 230 - (fx_near_hypot(fx_near_hypot(dx, dz), dy) >> FIX_SHIFT) * 230 / (m->p[3] + 14));
    if (!near) continue;
    if (m->flags & 1) *push_y += 700;
    else {
      /* On the island it is only a breath out of the cave, and in the last meadow a breeze:
       * they carry a kite, but nobody who stands on the ground. */
      int breath = st.world == WORLD_ISLAND || st.world == WORLD_MEADOW;
      if (breath && pl.ground) continue;
      *push_x += c >> (breath ? 10 : 7);
      *push_z += s >> (breath ? 10 : 7);
      if (st.world != WORLD_MEADOW) *push_y += 150;
    }
  }
  if (g_ticks % 8 == 0 && (loud || windy)){
    windy = loud > 0;
    audio_hum(HUM_WIND, fx_clamp(loud, 0, 230));
  }
}

/* Advance per-tick world updates: dawn transitions, queued relighting, ambient air colour, light-driven growth, and world/life ticks. */
void realm_tick(void){
  dawn();
  if (rising < 0 && light_waiting() && !crew_later_left()) crew_later(JOB_RELIGHT, 0, 1);
  /* The colour of the air follows the place. */
  int day = day_at(pl.x >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  if (g_ticks % 4 == 0) shown_day += day > shown_day ? fx_min(day - shown_day, 3) : fx_max(day - shown_day, -3);
  air_day(shown_day & ~7);
  if (g_ticks & 1) air_step();
  grow();
  world_tick();
  life_tick();
}

/* ---- what stands about in the light ---- */

/* The small plants of a world by the block they stand on: model, first pose, and in how
 * many of 256 columns. */
struct Plant {
  short world;
  short block;
  short model;
  short pose;
  short share;
};
#define PLANTS 9
static struct Plant plants[PLANTS] = {
  {WORLD_UNDERWOOD, BLOCK_MOSS, MODEL_FERN, 0, 16},
  {WORLD_UNDERWOOD, BLOCK_MOSS, MODEL_MOSS_CUSHION, 0, 9},
  {WORLD_UNDERWOOD, BLOCK_MOSS, MODEL_MUSHROOM_TINY, 1, 8},
  {WORLD_UNDERWOOD, BLOCK_MOSS, MODEL_MUSHROOM_SMALL, 0, 5},
  {WORLD_ISLAND, BLOCK_GRASS, MODEL_FERN, 1, 5},
  {WORLD_ISLAND, BLOCK_MEADOW, MODEL_WIND_FLOWER, 0, 12},
  {WORLD_STILL_SEA, BLOCK_SEABED, MODEL_SEA_GRASS, 0, 18},
  {WORLD_STILL_SEA, BLOCK_CORAL_RED, MODEL_CORAL_FAN, 0, 40},
  {WORLD_DRIFT, BLOCK_WINDGRASS, MODEL_WIND_FLOWER, 0, 18}};
#define PLANT_RANGE 13

void realm_draw(struct Frame* f){
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int room = DRAWN_MODELS - 20;
  for (int z = pz - PLANT_RANGE; z <= pz + PLANT_RANGE; ++z){
    if (z < 0 || z >= WORLD_W) continue;
    for (int x = px - PLANT_RANGE; x <= px + PLANT_RANGE; ++x){
      if (x < 0 || x >= WORLD_W) continue;
      int chance = chance_of(z, x);
      if (chance > 45 || day_at(x, z) < 160 || f->models >= room) continue;
      int cell = CELL(x, z);
      int floor = (int)MARCH_FLOOR(g_march[cell]);
      if (floor < 1 || (fx_abs((floor << FIX_SHIFT) - pl.y) > 14 << FIX_SHIFT)) continue;
      int block = g_vox[(cell << COLUMN_SHIFT) + floor - 1];
      int over = g_vox[(cell << COLUMN_SHIFT) + floor];
      if (over != BLOCK_AIR && over != BLOCK_WATER) continue;
      int left = chance;
      for (int i = 0; i < PLANTS; ++i){
        struct Plant* p = &plants[i];
        if (p->world != st.world || p->block != block) continue;
        if (left >= p->share){
          left -= p->share;
          continue;
        }
        struct ModelDraw* m = &f->model[f->models];
        f->models += 1;
        m->model = p->model;
        m->pose = p->pose;
        m->x = (x << FIX_SHIFT) + 20000 + chance * 97;
        m->y = floor << FIX_SHIFT;
        m->z = (z << FIX_SHIFT) + 44000 - chance * 83;
        m->yaw = (short)(chance * 331 & ANGLE_MASK);
        m->hue = HUE_OWN;
        m->bright = 0;
        break;
      }
    }
  }
  life_draw(f);
}
