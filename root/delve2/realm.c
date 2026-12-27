/* Entering a region, and what belongs to one of them alone. */
#include "../crt/string.h"
#include "nightmare.h"
#include "realm.h"
#include "toy.h"
#include "body.h"
#include "ending.h"
#include "life.h"
#include "chart.h"

/* What each region is like as a whole. */
struct Realm {
  int dark;                          /* the colour of its darkness, r | g << 8 | b << 16 */
  short fog;                         /* light lost with a metre, 1/16 of 1/512 */
  short music;
  short layers;
  short room;                        /* where no "room" thing says otherwise */
  short step;                        /* the sound of steps */
  short spare;
};
static struct Realm realms[REGIONS] = {
  {0x2A1A10, 40, MUSIC_HOME, 3, ROOM_SMALL, SFX_STEP_WOOD, 0},
  {0x1A1410, 40, MUSIC_NONE, 0, ROOM_SHAFT, SFX_STEP_STONE, 0},
  {0x0C1218, 100, MUSIC_WORKINGS, 1, ROOM_MINE, SFX_STEP_GRAVEL, 0},
  {0x24140E, 60, MUSIC_HALLS, 1, ROOM_HALL, SFX_STEP_STONE, 0},
  {0x241E08, 44, MUSIC_SEA, 1, ROOM_SEA_CAVE, SFX_STEP_DUST, 0},
  {0x22101A, 44, MUSIC_WOOD, 1, ROOM_WOOD, SFX_STEP_DUST, 0},
  {0x0B0F18, 28, MUSIC_HOUSE, 1, ROOM_HOUSE, SFX_STEP_WOOD, 0},
  {0x121212, 60, MUSIC_SMALL, 1, ROOM_SMALL_PLACE, SFX_STEP_GRAVEL, 0},
};

char* region_file[REGIONS];

void files_ready(void){
  region_file[REGION_HOME] = st.own[REGION_HOME * 16 + 2] ? "/delve2/data/dawn.rgn" : "/delve2/data/home.rgn";
  region_file[REGION_SHAFT] = "/delve2/data/shaft.rgn";
  region_file[REGION_MINE] = "/delve2/data/mine.rgn";
  region_file[REGION_HALLS] = "/delve2/data/halls.rgn";
  region_file[REGION_SEA] = "/delve2/data/sea.rgn";
  region_file[REGION_WOOD] = "/delve2/data/wood.rgn";
  region_file[REGION_HOUSE] = "/delve2/data/house.rgn";
  region_file[REGION_SMALL] = "/delve2/data/small.rgn";
}

int named(int name, char* word){ return name >= 0 && !strcmp(region_name(name), word); }

void tell_named(char* word, int on){
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i)
    if (named(g_region.things[i].name, word)){
      tell_all(g_region.things[i].name, on);
      return;
    }
}

/* How dark it is now: the three colours of the darkness and the fog, in 1/256, and where they
 * are going. */
static int gloom[4];
static int gloom_to[4];
static int gloom_left;               /* ticks until they are there */
static int gloom_shown;              /* the darkness that the tables were made for */

static void gloom_set(int* to, int dark, int fog){
  if (dark < 0) dark = realms[st.region].dark;
  if (fog < 0) fog = realms[st.region].fog;
  for (int k = 0; k < 3; ++k) to[k] = (dark >> (8 * k) & 255) << 8;
  to[3] = fog << 8;
}

void realm_light(int dark, int fog, int ticks){
  gloom_set(gloom_to, dark, fog);
  gloom_left = fx_max(ticks, 1);
}

/* The tables of all processes are the same memory, so whoever changes them does it for all; a
 * picture that is being drawn meanwhile is off by a step that nobody sees. */
static void gloom_tick(void){
  if (!gloom_left) return;
  for (int k = 0; k < 4; ++k) gloom[k] += (gloom_to[k] - gloom[k]) / gloom_left;
  gloom_left -= 1;
  if (gloom_left % 6) return;
  int now = realm_dark();
  if (now != gloom_shown) draw_tables(now & 255, now >> 8 & 255, now >> 16 & 255);
  gloom_shown = now;
}

int realm_fog(void){ return gloom[3] >> 8; }
int realm_dark(void){ return gloom[0] >> 8 | gloom[1] >> 8 << 8 | gloom[2] >> 8 << 16; }
int realm_step(void){ return st.region == REGION_HOUSE ? house_step() : realms[st.region].step; }

int g_hint_sign = -1;

int realm_shown_sign(void){
  if (g_hint_sign >= 0) return g_hint_sign;
  int best = -1;
  int nearest = M(9);
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    if (g_region.things[i].kind != THING_SIGN) continue;
    int far = fx_near_hypot(items[i].x - pl.m.x, items[i].y - pl.m.y);
    if (far < nearest){
      nearest = far;
      best = g_region.things[i].p[0];
    }
  }
  return best;
}

int realm_in_sight(int sign){
  if (g_hint_sign >= 0 && g_hint_sign >> 1 == sign >> 1) return 1;
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = &g_region.things[i];
    if ((t->kind != THING_SIGN && t->kind != THING_FACE) || t->p[0] >> 1 != sign >> 1) continue;
    int dx = items[i].x - pl.m.x;
    int dy = items[i].y - pl.m.y;
    if (fx_near_hypot(dx, dy) < M(12) && fx_abs(items[i].z - pl.m.z) < M(6) && fx_abs(fx_turn(pl.yaw, fx_atan2(dy, dx))) < 10000) return 1;
  }
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->mood != MOOD_WRITE || beast_far(b) > M(25)) continue;
    if ((b->sign != SIGN_NONE && b->sign >> 1 == sign >> 1) || (b->sign2 != SIGN_NONE && b->sign2 >> 1 == sign >> 1)) return 1;
  }
  return 0;
}

static int room_last = -1;

int realm_enter(int region, int thing){
  files_ready();
  if (g_region.head->nthing) chart_count();
  audio_pad();
  if (region < 0 || region >= REGIONS || region_take(region_file[region], realms[region].dark)) return -1;
  st.region = region;
  st.been |= 1 << region;
  /* Games that were saved before the flags for this existed. */
  if (st.own[REGION_SEA * 16 + 9] >= 2) st.flags |= SAVED_SEA;
  if (st.own[REGION_WOOD * 16 + 1] == 2) st.flags |= SAVED_WOOD;
  g_hint_sign = -1;
  hud_title(NULL);
  g_progress = g_ticks;
  gloom_set(gloom, -1, -1);
  gloom_left = 0;
  gloom_shown = realms[region].dark;
  clip_region();
  ways_region();
  beasts_clear();
  shots_clear();
  loose_clear();
  runes_clear();
  sparks_clear();
  things_region();
  int at = thing;
  if (at < -1) at = thing_of(THING_BED, -2 - at);
  if (at < 0 || at >= g_region.head->nthing) at = thing_of(THING_START, 0);
  if (at < 0) at = 0;
  if (g_region.head->nthing){
    struct Thing* t = thing_at(at);
    int x = FROM_UNITS(t->x);
    int y = FROM_UNITS(t->y);
    int yaw = t->yaw << 4;
    if (t->kind == THING_BED){
      /* Beside it, not in it. */
      x += BYDIR(CM(110), fx_cos(yaw));
      y += BYDIR(CM(110), fx_sin(yaw));
    }
    player_place(x, y, FROM_UNITS(t->z), yaw);
  }
  hums_clear();
  room_last = -1;
  if (!(region == REGION_HOME && ending_morning())){
    audio_music(realms[region].music);
    if (realms[region].layers) audio_layers(realms[region].layers);
    audio_room(realms[region].room);
  }
  realm_begin();
  life_region();
  /* The dog comes along. */
  if ((st.flags & SAVED_DOG) && region != REGION_HOME && region != REGION_SHAFT && region != REGION_SMALL && !beast_find(BEAST_GOODDOG)) beast_new(BEAST_GOODDOG, pl.m.x - fx_cos(pl.yaw) * 5, pl.m.y - fx_sin(pl.yaw) * 5, pl.m.z, pl.yaw, -1);
  return 0;
}

void realm_begin(void){
  switch (st.region){
  case REGION_HOME: home_begin(); break;
  case REGION_SHAFT: shaft_begin(); break;
  case REGION_MINE: mine_begin(); break;
  case REGION_HALLS: halls_begin(); break;
  case REGION_SEA: sea_begin(); break;
  case REGION_WOOD: wood_begin(); break;
  case REGION_HOUSE: house_begin(); break;
  case REGION_SMALL: small_begin(); break;
  }
}

/* The room one is in sounds like it. */
static void rooms(void){
  if (g_harder || ending_morning() || st.region == REGION_SMALL) return;
  if (pl.zone == room_last || g_ticks % 10) return;
  room_last = pl.zone;
  int room = realms[st.region].room;
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i)
    if (g_region.things[i].kind == THING_ROOM && g_region.things[i].zone == pl.zone) room = g_region.things[i].p[0];
  audio_room(room);
}

/* When nothing has come of anything for a while, two notes are heard, and the way shows itself
 * for once without having been asked. The same two notes are what one writes to ask for it. */
#define WANDERS 6600                 /* ticks: 110 seconds */
static void calls(void){
  int x;
  int y;
  int z;
  if (g_ticks < g_progress) g_progress = g_ticks;
  if (g_ticks - g_progress < WANDERS || pl.dead || pl.held || game_fading() || scene_running() || !realm_goal(&x, &y, &z)) return;
  for (int i = 0; i < BEASTS_MAX; ++i)
    if (beasts[i].kind && beasts[i].mood > MOOD_LOOK && beasts[i].mood < MOOD_CALM && beast_far(&beasts[i]) < M(25)) return;
  g_progress = g_ticks - WANDERS / 3;
  audio_call(CALL_HELLO, 230);
  trail_begin();
}

void realm_tick(void){
  rooms();
  calls();
  gloom_tick();
  switch (st.region){
  case REGION_HOME: home_tick(); break;
  case REGION_SHAFT: shaft_tick(); break;
  case REGION_MINE: mine_tick(); break;
  case REGION_HALLS: halls_tick(); break;
  case REGION_SEA: sea_tick(); break;
  case REGION_WOOD: wood_tick(); break;
  case REGION_HOUSE: house_tick(); break;
  case REGION_SMALL: small_tick(); break;
  }
}

void realm_draw(struct Frame* f){
  switch (st.region){
  case REGION_HOME: home_draw(f); break;
  case REGION_SHAFT: shaft_draw(f); break;
  case REGION_MINE: mine_draw(f); break;
  case REGION_HALLS: halls_draw(f); break;
  case REGION_SEA: sea_draw(f); break;
  case REGION_WOOD: wood_draw(f); break;
  case REGION_HOUSE: house_draw(f); break;
  case REGION_SMALL: small_draw(f); break;
  }
}

int realm_sign(int sign, int x, int y, int z){
  switch (st.region){
  case REGION_HOME: return home_sign(sign, x, y, z);
  case REGION_SHAFT: return shaft_sign(sign, x, y, z);
  case REGION_MINE: return mine_sign(sign, x, y, z);
  case REGION_HALLS: return halls_sign(sign, x, y, z);
  case REGION_SEA: return sea_sign(sign, x, y, z);
  case REGION_WOOD: return wood_sign(sign, x, y, z);
  case REGION_HOUSE: return house_sign(sign, x, y, z);
  case REGION_SMALL: return small_sign(sign, x, y, z);
  }
  return 0;
}

int realm_self(int sign){
  switch (st.region){
  case REGION_SHAFT: return shaft_self(sign);
  case REGION_HOUSE: return house_self(sign);
  case REGION_SMALL: return small_self(sign);
  }
  return 0;
}

void realm_struck(int x, int y, int z){
  if (st.region == REGION_HOUSE) toy_struck(x, y, z);
  if (st.region == REGION_WOOD) wood_struck(x, y, z);
}

int realm_meets(int* at){ return st.region == REGION_WOOD && wood_meets(at); }

void realm_signal(int name, int on){
  /* A goal is reached when its target is told on. */
  if (on) for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i)
    if (g_region.things[i].kind == THING_GOAL && items[i].state != 1 && g_region.things[i].target >= 0 && named(name, region_name(g_region.things[i].target))) thing_state(i, 1);
  switch (st.region){
  case REGION_HOME: home_signal(name, on); break;
  case REGION_SHAFT: shaft_signal(name, on); break;
  case REGION_MINE: mine_signal(name, on); break;
  case REGION_HALLS: halls_signal(name, on); break;
  case REGION_SEA: sea_signal(name, on); break;
  case REGION_WOOD: wood_signal(name, on); break;
  case REGION_HOUSE: house_signal(name, on); break;
  case REGION_SMALL: small_signal(name, on); break;
  }
}

void realm_beast(struct Beast* b, int what){
  if (g_harder && (what == BEAST_DIED || what == BEAST_CALMED) &&
      b->kind == BEAST_BIGDOG + st.region - REGION_MINE){
    nightmare_end(1);
    return;
  }
  switch (st.region){
  case REGION_HOME: home_beast(b, what); break;
  case REGION_MINE: mine_beast(b, what); break;
  case REGION_HALLS: halls_beast(b, what); break;
  case REGION_SEA: sea_beast(b, what); break;
  case REGION_WOOD: wood_beast(b, what); break;
  case REGION_HOUSE: house_beast(b, what); break;
  }
}

int realm_goal(int* x, int* y, int* z){
  if (st.region == REGION_HOUSE && house_goal(x, y, z)) return 1;
  if (st.region == REGION_HALLS && halls_goal(x, y, z)) return 1;
  if (st.region == REGION_SHAFT) return shaft_goal(x, y, z);
  int best = -1;
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_GOAL || items[i].state == 1) continue;
    if (best < 0 || t->p[0] < g_region.things[best].p[0]) best = i;
  }
  if (best < 0) return 0;
  *x = items[best].x;
  *y = items[best].y;
  *z = items[best].z;
  return 1;
}
