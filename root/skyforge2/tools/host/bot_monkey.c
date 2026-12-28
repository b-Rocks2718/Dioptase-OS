/* A monkey at the keys. It opens pages and leaves them, begins missions, races, the long day and the free flight, gives up in
 * the middle, switches the machine off, and flies: for a while by chance, for a while with the hands of the test pilots, so
 * that it gets somewhere. After every beat a list of things is looked at that must be true whatever anybody presses.
 *
 * All chance comes from one seed: `monkey SEED MINUTES` in a script (play.c) does the same every time. */
#include "host.h"
#include "bot_air.h"
#include "../../menu.h"
#include "../../course.h"
#include "../../save.h"
#include "../../race.h"
#include "../../lump.h"
#include "../../spark.h"
#include "../../plat.h"
#include "../../waves.h"

void bot_race_open(int skill, unsigned seed);
int bot_race_beat(int* pressed);
int monkey_beat(int held, int pressed);          /* play.c: 0 when the program has been left */
struct Frame* monkey_picture(void);

#define FAULTS_MOST 60
#define STILL_MOST 2400              /* beats that a mission may offer nothing to do */
#define SLOW_MOST 10800              /* beats after which one hears of a pilot who does not get on; often it is his own fault */

static unsigned dice;
static int beats;                    /* of the whole run */
static int faults;
static char* seen_faults[FAULTS_MOST];
static int seen_mission[FAULTS_MOST];

/* 0 .. n - 1, from dice of its own, so that the game's stay as they are. */
static int chance(int n){ return fx_random(&dice, n); }

/* Something is not as it must be: said once for each mission. */
static void fault(char* what, int a, int b, int c){
  for (int i = 0; i < faults; ++i) if (seen_faults[i] == what && seen_mission[i] == mission.number) return;
  if (faults == FAULTS_MOST) return;
  seen_faults[faults] = what;
  seen_mission[faults++] = mission.number;
  printf("NOT SO: %s (%d %d %d), beat %d, mode %d, page %d, mission %d phase %d since %d, race %d\n", what, a, b, c, beats, g_mode, menu_page(), mission.number, mission.phase, mission.since,
         race_active());
}

#define MUST(is, a, b, c) if (!(is)) fault(#is, a, b, c)

/* What must be true after every beat. */
static void look(void){
  struct Bird* b = &me.bird;
  MUST(b->x > -M(1400) && b->x < M(9592) && b->y > -M(1400) && b->y < M(9592), b->x >> 16, b->y >> 16, 0);
  static int below;                  /* a wall may swallow us for a few beats, no longer */
  below = b->z < land_ground(b->x, b->y) - M(4) && !me.falling ? below + 1 : 0;
  MUST(below < 12 && b->z <= M(CEILING), b->z >> 16, land_ground(b->x, b->y) >> 16, below);
  MUST(b->speed >= 0 && b->speed <= FASTEST, b->speed * 60 >> 16, 0, 0);
  MUST(b->boost >= 0 && b->boost <= BOOST_MOST, b->boost, 0, 0);
  MUST(me.hull >= 0 && me.hull <= 100, me.hull, g_target[TARGET_ME].hull, 0);
  MUST(me.falling || g_target[TARGET_ME].hull <= g_target[TARGET_ME].hull_most, g_target[TARGET_ME].hull, g_target[TARGET_ME].hull_most, 0);
  MUST(mission.points >= 0 && mission.points < 100000000, mission.points, 0, 0);
  MUST(mission.lives >= 0 && mission.lives <= 3, mission.lives, 0, 0);
  MUST((unsigned)arms.which < 2 && (unsigned)arms.special[0] < ARMS && (unsigned)arms.special[1] < ARMS, arms.which, arms.special[0], arms.special[1]);
  MUST((unsigned)arms.left[0] <= 99 && (unsigned)arms.left[1] <= 99 && (unsigned)arms.flares <= 9, arms.left[0], arms.left[1], arms.flares);
  MUST(arms.target >= NONE && arms.target < TARGETS && arms.target != TARGET_ME, arms.target, 0, 0);
  MUST((unsigned)g_events <= EVENTS, g_events, 0, 0);
  MUST((unsigned)g_springs <= SPRINGS_MAX && (unsigned)g_nears <= NEAR_MOST && (unsigned)g_columns_up <= COLUMNS_MAX, g_springs, g_nears, g_columns_up);
  MUST((unsigned)st.plane < 8 && (unsigned)st.arm[0] < ARMS && (unsigned)st.arm[1] < ARMS, st.plane, st.arm[0], st.arm[1]);
  MUST((unsigned)g_biome < BIOMES && g_time >= 0 && g_time <= NIGHT_STAGE * 256, g_biome, g_time, 0);
  /* Only what is flown runs. */
  static int last;
  MUST(!mission.number || g_mode == MODE_WAR || g_mode == MODE_DAY, last, mission.over, 0);
  MUST(!race_active() || g_mode == MODE_RACE, last, 0, 0);
  if (menu_page()) last = menu_page();
  for (int i = 0; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull_most) continue;
    MUST(t->hull >= 0 && t->hull <= t->hull_most, i, t->hull, t->hull_most);
    MUST(t->kind != KIND_NONE && t->side <= SIDE_WILD && t->name < NAMES, i, t->kind, t->side);
    MUST(t->x > -M(6000) && t->x < M(14200) && t->y > -M(6000) && t->y < M(14200) && t->z > -M(600) && t->z < M(9000), t->kind, t->x >> 16, t->y >> 16);
    MUST(t->lock >= 0 && t->lock <= 256, i, t->lock, t->kind);
  }
  for (int i = 0; i < MISSION_SLOTS; ++i) MUST((unsigned)st.medal[i] <= 4 && st.best[i] >= 0, i, st.medal[i], st.best[i]);
}

/* What must be true of a picture. */
static void look_at_picture(void){
  struct Frame* f = monkey_picture();
  MUST((unsigned)f->figures <= DRAWN_FIGURES && (unsigned)f->glows <= GLOWS_MAX && (unsigned)f->strokes <= STROKES_MAX, f->figures, f->glows, f->strokes);
  MUST((unsigned)f->casts <= CASTS_MAX && (unsigned)f->flats <= FLATS_MAX, f->casts, f->flats, 0);
  /* So full that something may have been left out. */
  MUST(f->flats < FLATS_MAX, f->flats, 0, 0);
}

/* ---- A mission that stands still ---- */

/* Whether there is anything that somebody could do or wait for: an enemy that can be hurt, a mark, a clock, a voice, a gate. */
static int something(void){
  if (mission_time() || radio_busy() || scene_runs() || me.leads || me.falling || g_waves) return 1;
  for (int i = 0; i < HUD_MARKS; ++i) if (hud.mark[i].x) return 1;
  for (int i = 1; i < TARGETS; ++i) if (g_target[i].hull && g_target[i].side != SIDE_US && !(g_target[i].bits & (TARGET_CLOSED | TARGET_HIDDEN))) return 1;
  return 0;
}

/* Something must happen in a mission all the time, or there must be something to do. A pilot who only circles is told
 * but is no fault of the game. */
static void look_for_stillness(int pilot){
  static int still, slow, phase, points, number;
  if (!mission.number || mission.over || menu_page()){
    still = 0;
    if (!mission.number || mission.over) slow = 0;
    return;
  }
  still = something() ? 0 : still + 1;
  MUST(still < STILL_MOST, still, 0, 0);
  if (mission.number != number || mission.phase != phase || mission.points != points) slow = 0;
  number = mission.number;
  phase = mission.phase;
  points = mission.points;
  if (pilot) ++slow;
  if (still == STILL_MOST || slow == SLOW_MOST) printf("  goals %d of %d, %d of %d, %d flyers; we at %d %d %d with %d of %d, %d of %d; mark %d %d; pilot %d\n", hud.goal[0].count, hud.goal[0].need, hud.goal[1].count, hud.goal[1].need, flyers_left(SIDE_FOE),
                                                      me.bird.x >> 16, me.bird.y >> 16, me.bird.z >> 16, arms.left[0], arms.special[0], arms.left[1], arms.special[1], hud.mark[0].x, hud.mark[0].y, bot_air_skill);
  if (slow == SLOW_MOST || still == STILL_MOST) for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (t->hull && t->side != SIDE_US) printf("  still there: %d, kind %d side %d hull %d of %d bits %d, at %d %d %d; we at %d %d %d with %d of %d, %d of %d\n", i, t->kind, t->side, t->hull, t->hull_most, t->bits, t->x >> 16, t->y >> 16, t->z >> 16,
                                                             me.bird.x >> 16, me.bird.y >> 16, me.bird.z >> 16, arms.left[0], arms.special[0], arms.left[1], arms.special[1]);
  }
  if (slow == SLOW_MOST) printf("  a pilot does not get on: mission %d phase %d\n", mission.number, mission.phase);
}

/* ---- Hands ---- */

static int keys_by_chance(void){
  static int all[14] = {IN_UP | IN_LIST_DOWN, IN_DOWN | IN_LIST_UP, IN_LEFT, IN_RIGHT, IN_FIRE, IN_PUSH, IN_BRAKE, IN_DROP, IN_ROLL, IN_FLARE, IN_LOOP, IN_SWAP, IN_NEXT, IN_BACK};
  int k = 0;
  for (int n = chance(4); n > 0; --n) k |= all[chance(14)];
  if (chance(12) == 0) k |= IN_CAMERA;
  if (chance(20) == 0) k |= IN_MAP;
  return k;
}

/* Every page can be left: P goes back until one flies or sees the title. */
static void way_out(void){
  int from = menu_page();
  for (int n = 0; n < 900; ++n){
    int page = menu_page();
    if (!page || page == PAGE_TITLE) return;
    if (!monkey_beat(0, n % 30 == 0 ? IN_MENU : 0)) break;
    ++beats;
  }
  fault("every page can be left", from, menu_page(), 0);
}

/* As the shop has it, or as somebody has it who has won much. */
static void riches(void){
  int rich = chance(4);
  for (int m = 1; m < MISSION_SLOTS; ++m) if (rich && chance(4) < rich + 1) st.medal[m] = chance(5);
  if (rich > 1){
    st.arms = 31;
    st.planes = 255;
  }
}

/* Where it has been, so that one knows what it has not tried. */
static int phases_seen[MISSION_SLOTS], pages_seen, wins, losses, races;
/* Remembers what has been seen, for the line at the end. */
static void been(void){
  static int over, racing;
  phases_seen[mission.number] = fx_max(phases_seen[mission.number], mission.number ? mission.phase + 1 : 0);
  pages_seen |= 1 << menu_page();
  if (mission.over && !over) ++*(mission.over > 0 ? &wins : &losses);
  if (race_active() && !racing) ++races;
  over = mission.over;
  racing = race_active();
}

/* The random player for so many minutes of game time; returns how many rules were broken. */
int monkey(unsigned seed, int minutes){
  int end = minutes * 3600, hands = 0, left = 0, held = 0, wants = 0, pilot = 0, number = 0, raced = 0;
  dice = seed * 7919 + 17;
  beats = 0;
  faults = 0;
  riches();
  while (beats < end){
    ++beats;
    int pressed = 0;
    if (menu_page()){
      /* Pages: a key every now and then, more often forward than back. */
      static int often[9] = {IN_OK, IN_OK, IN_OK, IN_LIST_DOWN | IN_UP, IN_LIST_DOWN | IN_UP, IN_LIST_UP | IN_DOWN, IN_LEFT, IN_RIGHT, IN_MENU};
      if (--wants <= 0){
        pressed = often[chance(9)];
        wants = 2 + chance(chance(3) ? 14 : 80);
      }
      held = pressed;
      left = 0;
      if (chance(3000) == 0) way_out();
    } else {
      if (--left <= 0){
        /* Another pair of hands. */
        hands = chance(5);
        left = hands > 1 ? 300 + chance(chance(3) ? 1500 : 60000) : 20 + chance(400);
        if (chance(3) == 0) riches();
      }
      if (mission.number != number || race_active() != raced){
        number = mission.number;
        raced = race_active();
        pilot = chance(4);
        bot_air_open(pilot, dice);
        if (raced) bot_race_open(pilot, dice);
        /* Some of them are to see the end. */
        if (chance(2)){
          hands = 2;
          left = 40000;
        }
      }
      if (hands > 1 && mission.number) held = bot_air_beat(&pressed);
      else if (hands > 1 && race_active()) held = bot_race_beat(&pressed);
      else if (hands == 0 || --wants <= 0){
        wants = 3 + chance(50);
        held = keys_by_chance();
        pressed = held;
      }
      /* The test pilots fly as the settings are at first. */
      if (hands > 1 && g_invert && held & (IN_UP | IN_DOWN)) held ^= IN_UP | IN_DOWN;
      if (hands == 0 && beats % 3) pressed = 0;
      /* P in the middle of everything; now and then for good. */
      if (chance(hands > 1 ? 30000 : 3000) == 0) pressed |= IN_MENU;
    }
    host_room = chance(20000) == 0 ? chance(9000) : chance(4000) == 0 ? -1 : host_room;
    int goes_on = monkey_beat(held | pressed, pressed);
    been();
    look();
    look_for_stillness(hands > 1 && mission.number && pilot < 2);
    if (chance(40) == 0) look_at_picture();
    /* The program has been left, or somebody has pulled the plug. */
    if (!goes_on || chance(60000) == 0){
      int medals = 0, now = 0, whole = goes_on == 0 && host_room < 0;
      for (int m = 1; m <= MISSIONS; ++m) medals += st.medal[m];
      if (!goes_on) course_shut();
      /* A new process knows of nothing that ran in the old one. */
      if (mission.number) mission_shut();
      if (race_active()) race_shut();
      g_mode = MODE_TITLE;
      fill_words((unsigned*)&st, 0, sizeof(struct State) / 4);
      course_open();
      for (int m = 1; m <= MISSIONS; ++m) now += st.medal[m];
      if (whole && now != medals) fault("what has been won is kept", medals, now, 0);
      if (now == 0) riches();
    }
  }
  host_room = -1;
  printf("monkey %d: %d minutes, %d faults; phases of missions", (int)seed, minutes, faults);
  for (int m = 1; m < MISSION_SLOTS; ++m) printf(" %d", phases_seen[m]);
  printf("; won %d, lost %d, races %d, pages %x\n", wins, losses, races, pages_seen);
  return faults;
}
