/* Plays the game on the development machine by a script: the same beats as on the machine, without a display, without
 * time.
 *
 *   play [-root SKYFORGE2] [-pics DIR] [-save DIR] SCRIPT
 *
 * One command a line, # begins a remark:
 *   place X Y ABOVE YAW         metres, degrees (0 east, 90 north)
 *   hold KEYS SECONDS           w nose down, s up, a d, j guns, f special, ^ boost, b brake, z look back, - nothing
 *   press KEYS                  for one beat; also q roll, e flares, x half loop, u other special, t next target, c camera, p pause, ! enter
 *   to X Y HEIGHT [KEYS]        somebody flies there, HEIGHT metres over the ground, holding KEYS; until 40 m away
 *   line X Y Z [KEYS]           the same in a straight line to that height (metres over the datum): for channels
 *   wait SECONDS                the same as hold -
 *   time STAGE                  of the day; 2.5 is between two stages
 *   stage N                     set progression, light, springs and tide together
 *   camp N SIDE                  deploy the land formation; expect units KIND SIDE N or expect losses HOW AT_LEAST
 *   highsea                     start with the five waters and final sea level; expect breach X
 *   spring X Y RATE FROM        a new one
 *   shot NAME                   a picture, twice as large
 *   film N                      one every N beats, f0000.png ...; 0 stops
 *   top NAME X Y METRES         the land from above, that many metres wide
 *   plane N                      fly this one of the hangar's eight
 *   loadout A B                  choose the two ARM_* numbers for the next mission
 *   mission N [PHASE]           begin a mission, or one of its phases
 *   won N                       the first N missions have been won, with some medals, cups and scores: for the pages
 *   lose                        the mission is over: shot down
 *   key N                       show the hint of a key (KEY_* of hud.h)
 *   title                       the program as it starts: the title over the land that is kept (needs -save DIR)
 *   aim SECONDS [HELD [PRESSED]]      a helping hand steers at the chosen target or mark, or along the course of a race
 *   bot NAME SKILL [SECONDS [SEED]]    fly the active mission, using its own instructions for special goals
 *                               careful middling careless blind
 *   skill N                     how hard it is: 80 easy, 128 normal, 190 hard
 *   trace 1                     say what happens meanwhile
 *   wins N SKILL TRIES          a test pilot flies mission N until it is won, so many times at most: else a failure
 *   restart                     after title: the program ends and starts again, with what is kept
 *   crash                       the same as when somebody has switched the machine off
 *   ending                      after title: the film after the last mission
 *   monkey SEED MINUTES         after title: somebody presses anything anywhere for so long (bot_monkey.c)
 *   disk N                      only N more bytes find room on the disk; -1: as many as you like
 *   spoil FILE cut N | word N V a file of the game is only N bytes long now, or its word N is V (needs -save DIR)
 *   probe X0 Y0 X1 Y1 [N]       ground and water in N places from the one to the other
 *   tell                        where the bird is and how it goes
 *   expect rack A B FLARES      remaining ammunition in both racks and flares
 *   sample I X Y                remember terrain height at the given place, slot 0..7
 *   expect cut I LOW HIGH       depth below the recorded terrain height in metres
 *   expect numbers kept         the number of a flier or a unit that is gone is never given to another
 *   expect giant N | arrived N | under LOW HIGH | page N (PAGE_*) | mode N (MODE_*) | medal MISSION AT_LEAST [AT_MOST]
 *   expect WHAT ...             above LOW HIGH | speed LOW HIGH | water X Y FROM | dry X Y : else say so and end with 1 */
#include "host.h"
#include "../../game.h"
#include "../../land_load.h"
#include "../../plat.h"
#include "../../course.h"
#include "../../save.h"
#include "../../race.h"
void bot_race_open(int skill, unsigned seed);
int bot_race_beat(int* pressed);
#include "../../scene.h"
#include "../../mission.h"
#include "bot.h"
#include "bot_air.h"
#include "../../sea_run.h"
#include "../../region.h"
#include "../../harbour.h"
#include "../../ground.h"
#include "../../hud.h"
#include "../../menu.h"
#include "../../ending.h"
#include "../../menu.h"
#include "../../ending.h"

/* All blocks by one hand. */
void course_land(void){ land_unpack(0, LAND_BLOCKS); }

static char pics[400] = ".";
static struct Frame frame;
static unsigned short picture[VIEW_W * VIEW_H];
static unsigned short depth[VIEW_W * VIEW_H];
static int film_every;
static int film_count;
#define SAMPLES 8
static int sample[SAMPLES][4];       /* x, y, original height and whether the script has set the slot */
static int failures;
static int ground_losses[HOW_RAY+1];  /* cumulative kills by cause in this flight */
static int whole;                    /* the whole program with its pages, not only the game */
static int line_number;
static int started;

/* ---- Pictures ---- */

/* Use the same geometry and drawing passes as the crew. */
static void shoot(char* path){
  int first = !started;
  if (first){
    if (relief_init() || sky_init() || march_init()){ printf("no memory for the picture\n"); exit(1); }
    started = 1;
  }
  if (whole) course_draw(&frame);
  else game_draw(&frame);
  static struct Hour before;
  int hour_changed = first || memcmp(&before, &frame.hour, sizeof before);
  before = frame.hour;
  if (hour_changed){
    relief_hour(&frame.hour);
    sky_paint(&frame.hour, RING_TURN, frame.time);
  }
  relief_time(frame.time);
  relief_follow(&frame.cam, hour_changed || frame.reset);
  g_pic = picture;
  g_deep = depth;
  picture_prepare(&frame);
  march_dive(&frame.cam, frame.under, first || frame.reset);
  march_begin(&frame.cam, &frame.hour, frame.time);
  march_columns(0, g_columns);
  warp_rows(&frame.cam, 0, VIEW_H);
  picture_draw(&frame, 0, VIEW_H);
  if (path) host_png(path, picture, VIEW_W, VIEW_H, 2);
}

/* The land from above: heights as light, water blue. */
static void top(char* path, int x, int y, int wide){
  static unsigned short map[480 * 480];
  for (int j = 0; j < 480; ++j) for (int i = 0; i < 480; ++i){
    int cx = (x - wide / 2 + i * wide / 480) / 4, cy = (y + wide / 2 - j * wide / 480) / 4;
    int at = land_at(cx, cy), e = land_at(cx + 1, cy), n = land_at(cx, cy + 1);
    int light = fx_clamp(8 + (g_ground[at] - g_ground[e]) / 14 + (g_ground[n] - g_ground[at]) / 18, 1, 15);
    struct Cover* c = &g_covers[g_cover[at]];
    int r = c->r * light >> 8, g = c->g * light >> 8, b = c->b * light >> 8;
    if (g_water[at]){
      int deep = fx_min(g_water[at] >> 4, 40);
      r = 2;
      g = 11 - deep / 6;
      b = 14 - deep / 8;
      if (g_flow[at]){ r = 9; g = 14; b = 15; }
    }
    map[j * 480 + i] = (unsigned short)(b << 8 | g << 4 | r);
  }
  host_png(path, map, 480, 480, 1);
}

/* ---- Hands ---- */

static void beat(int held, int pressed){
  struct Input in;
  in.held = held | pressed;
  in.pressed = pressed;
  if (whole) course_beat(&in);
  else game_beat(&in);
  for (int j = 0; j < g_events; ++j){
    struct Event* e = &g_event[j];
    if (e->what == EVENT_DOWN && e->kind >= KIND_TANK && e->kind <= KIND_LIGHT && (unsigned)e->how <= HOW_RAY)
      ++ground_losses[e->how];
  }
  static int played;
  /* While a film runs every second beat is drawn, as the picture is made anew only bit by bit. */
  if (film_every && played % 2 == 0 && played % film_every) shoot(NULL);
  if (film_every && played++ % film_every == 0){
    char path[600];
    sprintf(path, "%s/f%04d.png", pics, film_count++);
    shoot(path);
  }
}

/* For the monkey: the same, and whether the program goes on. */
int monkey(unsigned seed, int minutes);
/* The random player's way into the game: one beat with these keys (IN_*). */
int monkey_beat(int held, int pressed){
  struct Input in;
  in.held = held;
  in.pressed = pressed;
  return course_beat(&in);
}

/* What would be drawn now. */
struct Frame* monkey_picture(void){
  course_draw(&frame);
  return &frame;
}

/* Letters of a script to IN_* bits; the list is at the top of the file. */
static int keys(char* s){
  int k = 0;
  /* W and S as on the keyboard; w and s are older and mean the nose. */
  for (; *s; ++s)
    k |= *s == 'W' ? IN_UP | IN_LIST_UP : *s == 'S' ? IN_DOWN | IN_LIST_DOWN : *s == 'w' ? IN_DOWN | IN_LIST_UP : *s == 's' ? IN_UP | IN_LIST_DOWN : *s == 'a' ? IN_LEFT : *s == 'd' ? IN_RIGHT : *s == 'e' ? IN_FLARE
       : *s == 'f' ? IN_DROP : *s == '^' ? IN_PUSH : *s == 'q' ? IN_ROLL : *s == 'j' ? IN_FIRE : *s == 'b' ? IN_BRAKE : *s == 'x' ? IN_LOOP : *s == 't' ? IN_NEXT
       : *s == 'u' ? IN_SWAP : *s == 'm' ? IN_MAP : *s == 'p' ? IN_MENU : *s == 'c' ? IN_CAMERA : *s == 'z' ? IN_BACK : *s == '!' ? IN_OK : 0;
  return k;
}

/* A number with a point, times 65536. */
static int number(char* s){
  int minus = *s == '-';
  if (*s == '-' || *s == '+') ++s;
  int whole = 0, part = 0, scale = 1;
  while (*s >= '0' && *s <= '9') whole = whole * 10 + *s++ - '0';
  if (*s == '.') for (++s; *s >= '0' && *s <= '9' && scale < 10000; ++s){ part = part * 10 + *s - '0'; scale *= 10; }
  int v = whole * 65536 + part * 65536 / scale;
  return minus ? -v : v;
}

/* Fly to a place: `z` over the datum, or metres over the ground if `over`. Steers with the same keys as anybody. */
static void go(int x, int y, int z, int over, int held){
  struct Bird* b = &me.bird;
  int x0 = b->x, y0 = b->y, z0 = b->z;
  int whole = fx_hypot(x - x0, y - y0);
  for (int n = 0; n < 60 * 240; ++n){
    int dx = x - b->x, dy = y - b->y;
    int far = fx_hypot(dx, dy);
    if (far < M(over ? 40 : 14)) return;
    /* In a line: towards a point of it some way ahead. */
    int ax = dx, ay = dy;
    if (!over){
      int done = whole - far, next = fx_min(done + M(60), whole);
      ax = x0 + fx_mul(x - x0, fx_div(next, whole)) - b->x;
      ay = y0 + fx_mul(y - y0, fx_div(next, whole)) - b->y;
    }
    int off = fx_turn(b->yaw, fx_atan2(ay, ax));
    int k = 0;
    if (off > DEGREES(3) + b->bank / -6) k |= IN_LEFT;
    else if (off < -DEGREES(3) - b->bank / 6) k |= IN_RIGHT;
    int goal;
    if (over) goal = land_surface(b->x + BYDIR(M(60), fx_cos(b->yaw)), b->y + BYDIR(M(60), fx_sin(b->yaw))) + z;
    else goal = z0 + fx_mul(z - z0, fx_div(fx_max(whole - far, 0), whole)) + (z - z0) / fx_max(whole >> 16, 1) * 12;
    int rise = goal - b->z - b->climb * (over ? 90 : 40);
    if (rise > M(1)) k |= IN_UP;
    else if (rise < -M(1)) k |= IN_DOWN;
    beat(k | held, 0);
  }
  printf("line %d: did not arrive\n", line_number);
  ++failures;
}

/* Whoever keeps the number of a flier or a unit that is gone finds nobody, also when the next one has got its place. A
 * mission that counts its Blooms by their numbers would never end otherwise. */
static int numbers_kept(void){
  int first = flyer_new(KIND_SPARROW, SIDE_FOE, 4000, 4000, 900, 0);
  flyer_withdraw(first);
  int next = flyer_new(KIND_SPARROW, SIDE_FOE, 4000, 4000, 900, 0);
  int ok = first != NONE && flyer_target(first) == NONE && flyer_target(next) != NONE;
  flyer_withdraw(next);
  first = unit_new(KIND_TANK, SIDE_FOE, 0, M(4000), M(4000), 0);
  target_gone(unit_target(first));
  ground_beat();
  next = unit_new(KIND_TANK, SIDE_FOE, 0, M(4000), M(4000), 0);
  ok &= first != NONE && unit_target(first) == NONE && unit_target(next) != NONE;
  target_gone(unit_target(next));
  ground_beat();
  return ok;
}

/* `expect WHAT ...`: if it is not so the script goes on, and the program ends with 1. */
static void expect(int n, char w[][80]){
  struct Bird* b = &me.bird;
  int ok = 1;
  if (!strcmp(w[1], "above")) ok = b->above >= number(w[2]) && b->above <= number(w[3]);
  else if (!strcmp(w[1], "speed")) ok = b->speed * 60 >= number(w[2]) && b->speed * 60 <= number(w[3]);
  else if (!strcmp(w[1], "under") && n >= 4) ok = b->under >= number(w[2]) && b->under <= number(w[3]);
  else if (!strcmp(w[1], "rack") && n >= 5){
    ok = arms.left[0] == atoi(w[2]) && arms.left[1] == atoi(w[3]) && arms.flares == atoi(w[4]);
    if (!ok) printf("  observed %d and %d rounds, %d flares\n",arms.left[0],arms.left[1],arms.flares);
  }
  else if (!strcmp(w[1], "cut") && n >= 5 && (unsigned)atoi(w[2]) < SAMPLES){
    int i = atoi(w[2]);
    int depth = sample[i][2]-land_ground(sample[i][0],sample[i][1]);
    ok = sample[i][3] && depth >= number(w[3]) && depth <= number(w[4]);
    if (!sample[i][3]) printf("  record the ground with sample %d X Y first\n",i);
    else if (!ok) printf("  ground sample %d at %d %d fell by %d cm\n",i,sample[i][0]>>16,sample[i][1]>>16,depth/(M(1)/100));
  }
  else if (!strcmp(w[1], "units") && n >= 5) ok = units_left(atoi(w[2]),atoi(w[3])) == atoi(w[4]);
  else if (!strcmp(w[1], "losses") && n >= 4 && (unsigned)atoi(w[2]) <= HOW_RAY){
    int lost = ground_losses[atoi(w[2])];
    printf("ground losses by %d: %d\n",atoi(w[2]),lost);
    ok = lost >= atoi(w[3]);
  }
  else if (!strcmp(w[1], "breach")){
    int x = atoi(w[2]);
    int canal = LAND_AT(4300/4,3300/4), moat = LAND_AT(4786/4,4002/4);
    ok = x ? fx_abs(sea_breach()-x) <= 16 && harbour_level() == g_sea &&
             g_ground[canal]+g_water[canal] == g_sea && g_ground[moat]+g_water[moat] == g_sea :
             !sea_breach() && harbour_level() < g_sea && !g_water[canal];
    if (!ok) printf("breach x=%d, sea %d, canal %d, moat %d (1/32 m)\n",sea_breach(),g_sea,
                    g_ground[canal]+g_water[canal],g_ground[moat]+g_water[moat]);
  }
  else if (!strcmp(w[1], "numbers")) ok = numbers_kept();
  else if (!strcmp(w[1], "crossing")) ok = wave_state()==atoi(w[2]);
  else if (!strcmp(w[1], "safe")) ok = fleet_safe()==atoi(w[2]);
  else if (!strcmp(w[1], "won")) ok = mission.over > 0 && mission.number == atoi(w[2]);
  else if (!strcmp(w[1], "giant")) ok = st.giants >> atoi(w[2]) & 1;
  else if (!strcmp(w[1], "page")){
    ok = menu_page() == atoi(w[2]);
    if (!ok) printf("  page %d is open\n", menu_page());
  } else if (!strcmp(w[1], "mode")) ok = g_mode == atoi(w[2]);
  else if (!strcmp(w[1], "medal") && n >= 4) ok = st.medal[fx_clamp(atoi(w[2]), 0, MISSION_SLOTS - 1)] >= atoi(w[3]) && (n < 5 || st.medal[fx_clamp(atoi(w[2]), 0, MISSION_SLOTS - 1)] <= atoi(w[4]));
  else if (!strcmp(w[1], "arrived")) ok = st.waters >> atoi(w[2]) & 1;
  else if (!strcmp(w[1], "water")){
    int at = land_at(atoi(w[2]) / 4, atoi(w[3]) / 4);
    ok = g_water[at] > 0 && (n < 5 || HAS_WATER(at, atoi(w[4])));
  } else if (!strcmp(w[1], "dry")) ok = !g_water[land_at(atoi(w[2]) / 4, atoi(w[3]) / 4)];
  else ok = 0;
  if (!ok){
    printf("line %d: NOT SO: %s %s %s %s\n", line_number, w[1], n > 2 ? w[2] : "", n > 3 ? w[3] : "", n > 4 ? w[4] : "");
    ++failures;
  }
}

static int traces;
/* careful, middling, careless, blind. */
static int skill_of(char* s){ return *s == 'c' && s[4] == 'f' ? BOT_CAREFUL : *s == 'm' ? BOT_MIDDLING : *s == 'c' ? BOT_CARELESS : BOT_BLIND; }

/* Run many trials of a closed-loop race course, reporting win/podium rates and pack spread. */
static void run_races(int skill, int many, int cup, int course, int cls){
  static char* names[4] = {"careful", "middling", "careless", "blind"};
  int wins = 0, pods = 0, fin = 0, sum_p = 0, sum_t = 0, sum_lap = 0, sum_s = 0;
  for (int i = 0; i < many; ++i){
    if (race_land_dirty()) course_land();
    g_seed = (unsigned)(i * 1777 + cls * 3571 + course * 997 + 23);
    race_begin(cup, course, cls);
    bot_race_open(skill, (unsigned)(i + 1 + cls * 100));
    struct RaceResult res;
    for (int b = 0; b < 60 * 300; ++b){
      int pressed = 0, held = bot_race_beat(&pressed);
      beat(held, pressed);
      if (race_over(&res)){
        ++fin;
        sum_p += res.place;
        sum_t += res.total_beats;
        sum_lap += res.best_lap;
        int first = res.times[0], last = first;
        for (int k = 1; k < RACE_PLANES; ++k){
          first = fx_min(first, res.times[k]);
          last = fx_max(last, res.times[k]);
        }
        sum_s += last - first;
        if (res.place == 1) ++wins;
        if (res.place <= 3) ++pods;
        break;
      }
    }
    race_shut();
  }
  printf("cup %d course %d (%s) class %d (%-8s): fin %d/%d, wins %d, pods %d, avg P%d.%d, avg %d.%ds (best lap %d.%ds), %ds from the first to the last\n",
         cup, course, g_courses[fx_clamp(cup * 4 + course, 0, RACE_COURSES - 1)].name, cls, names[skill],
         fin, many, wins, pods, fin ? sum_p / fin : 0, fin ? (sum_p * 10 / fin) % 10 : 0,
         fin ? (sum_t / fin) / 60 : 0, fin ? ((sum_t / fin) % 60) / 6 : 0,
         fin ? (sum_lap / fin) / 60 : 0, fin ? ((sum_lap / fin) % 60) / 6 : 0, fin ? sum_s / fin / 60 : 0);
  if (fin < many){
    printf("line %d: NOT SO: every race comes to its end\n", line_number);
    ++failures;
  }
}

/* Something to look at on the pages. */
static void won(int many){
  for (int m = 1; m <= many && m <= MISSIONS; ++m){
    st.medal[m] = 1 + m * 7 % 4;
    st.best[m] = 7000 + m * 7919 % 14000;
    int prize = mission_prize(m);
    if (prize >= 16) st.arms |= 1 << (prize - 16);
    else if (prize) st.planes |= 1 << (prize - 1);
  }
  st.cup[1] = 1;
  st.cup[4] = 3;
  st.lap[0] = 2475;
  st.lap[1] = 2611;
  st.day[0] = 48250;
  st.day[1] = 31900;
  st.planes |= 1 | 32;
}

/* Fly the currently active race with bot_race so films and scripts match human controls. */
static void fly_race(int skill, int seconds, unsigned seed){
  if (!race_active()){
    printf("line %d: race_bot needs an active race (call race_begin or race_trial first)\n", line_number);
    ++failures;
    return;
  }
  bot_race_open(skill, seed);
  struct RaceResult res;
  for (int b = 0; b < seconds * 60; ++b){
    int pressed = 0, held = bot_race_beat(&pressed);
    beat(held, pressed);
    if (race_over(&res)){
      printf("race finished P%d (+%d pts) in %d.%ds (best lap %d.%ds)\n",
             res.place, res.points, res.total_beats / 60, (res.total_beats % 60) / 6,
             res.best_lap / 60, (res.best_lap % 60) / 6);
      return;
    }
  }
  printf("race still running after %ds (P%d lap %d/%d)\n", seconds, g_race_hud.place, g_race_hud.lap, g_race_hud.laps);
}

/* ---- Yellow means: this counts ---- */

/* Whoever wears the colour of a goal (TARGET_GOAL) must count for one that is shown when he falls, and whoever counts must
 * have worn it. Each loss of the enemy's waits a few beats for a count that goes up, a new phase or the end; what is left
 * over on either side is an exception, summed up by phase and kind. */
#define WAITS 4
#define PENDING 64
static struct {int kind, goal, phase, age;} pending[PENDING];
static int npending;
static unsigned char wore[TARGETS];  /* the bits as they were a beat ago */
static int counted;                  /* the sum of the goals' counts, likewise, */
static int needed;                   /* and of what they ask for: a new goal begins at 0 */
static int in_phase;
static char* asked;                  /* the first goal's words */
static int lies[2][8][KIND_GIANT+1]; /* 0: yellow and did not count, 1: counted and was not yellow; by phase and kind */

static void colours_open(void){
  memset(lies, 0, sizeof lies);
  npending = counted = needed = 0;
  in_phase = -1;
}

/* Checks that the colour of goals tells the truth: whoever is shown as one counts when brought down, and nobody else
 * does. A count may come some beats after the fall. */
static void colours_beat(void){
  int sum = 0, need = 0;
  for (int i = 0; i < HUD_GOALS; ++i) if (hud.goal[i].text){
    sum += hud.goal[i].count;
    need += hud.goal[i].need;
  }
  int all = mission.over || mission.phase != in_phase || scene_runs() || hud.goal[0].text != asked;     /* whatever fell just now has moved things on */
  int up = need == needed || sum > counted ? fx_max(0, sum - counted) : 0;
  if (in_phase < 0) npending = 0;
  for (int j = 0; j < g_events && in_phase >= 0; ++j){
    struct Event* e = &g_event[j];
    if (e->what != EVENT_DOWN || e->a <= 0 || e->kind == KIND_FRIEND || e->kind == KIND_WING || e->kind == KIND_MINE || npending >= PENDING) continue;
    if (g_target[e->a].hull_most && g_target[e->a].side == SIDE_US) continue;
    pending[npending].kind = fx_min(e->kind, KIND_GIANT);
    pending[npending].goal = wore[e->a] & TARGET_GOAL;
    pending[npending].phase = fx_min(in_phase, 7);
    pending[npending++].age = 0;
  }
  if (all) npending = 0;
  for (int want = 1; want >= 0 && up; --want) for (int i = 0; i < npending && up; ++i){
    if (pending[i].age < 0 || (pending[i].goal != 0) != want) continue;
    if (!want) ++lies[1][pending[i].phase][pending[i].kind];
    pending[i].age = -1;
    --up;
  }
  int n = 0;
  for (int i = 0; i < npending; ++i){
    if (pending[i].age < 0) continue;
    if (++pending[i].age > WAITS){
      if (pending[i].goal) ++lies[0][pending[i].phase][pending[i].kind];
      continue;
    }
    pending[n++] = pending[i];
  }
  npending = n;
  asked = hud.goal[0].text;
  counted = sum;
  needed = need;
  in_phase = mission.phase;
  for (int i = 0; i < TARGETS; ++i) wore[i] = g_target[i].bits;
}

/* Where that was not so, by phase and kind. */
static void colours_tell(void){
  for (int how = 0; how < 2; ++how) for (int p = 0; p < 8; ++p) for (int k = 0; k <= KIND_GIANT; ++k)
    if (lies[how][p][k]) printf("  colour: phase %d kind %d %s, %d times\n", p, k, how ? "counted and was not yellow" : "was yellow and did not count", lies[how][p][k]);
}

/* Fly a whole mission with the usual beat function so films and input
 * timing match an ordinary hand-flown script. */
/* What a flight has cost, by the kind of whoever did it and by how: hull points. */
static int harm[64][8];
static char ends[200];               /* phase, kind and cause of every blow that brought us down */
static void harmed(int was){
  int much = was - g_target[TARGET_ME].hull;
  if (much <= 0 || me.falling > 1) return;
  for (int i = g_events - 1; i >= 0; --i) if (g_event[i].a == TARGET_ME){
    int by = g_event[i].by, kind = by > 0 && by < TARGETS ? g_target[by].kind & 63 : g_event[i].how == HOW_RAM && me.bird.bump != 2 && g_giant.who != NONE ? KIND_GIANT : 0;
    if (me.falling && strlen(ends) < sizeof ends - 20)
      sprintf(ends + strlen(ends), " %d:%d:%d", mission.phase, kind, g_event[i].how & 7);
    harm[kind][g_event[i].how & 7] += much;
    return;
  }
}

/* What has cost the test pilot hull, and what has brought them down. */
static void harm_tell(void){
  static char* how[8] = {"gun", "missile", "bomb", "blade", "flood", "wall", "ram", "ray"};
  printf("  hurt by");
  for (int k = 0; k < 64; ++k) for (int h = 0; h < 8; ++h) if (harm[k][h]) printf(" kind %d %s %d,", k, how[h], harm[k][h]);
  printf("\n  brought down (phase:kind:how)%s\n", ends);
}

/* Quiet time: nothing hostile within 700 m ahead of the nose, no warning, and nobody has hit anybody for two seconds. A
 * little of it is a breath; much of it in one piece is a mission in which one waits. */
#define QUIET_AFTER 120
/* How long a mission leaves its player without anything to do. */
struct Quiet {
  int since;                         /* beats since something happened */
  int all;                           /* quiet beats altogether */
  int most;                          /* the longest stretch, and when it ended and in which phase */
  int at;
  int phase;
  int beats;
  int warned;                        /* beats with an alarm that something follows us, */
  int silent;                        /* beats since the last one, */
  int alarm;                         /* how long it has been going on, with gaps of less than half a second, and at the most */
  int longest;
};
static struct Quiet quiet;

/* Whether something happens in this beat that keeps a player busy. */
static int busy(void){
  if (arms.warned || me.falling) return 1;
  /* A crest spans nearly three kilometres, so use its closest point,
   * including the second wave of a pair. A ground mark only counts
   * during an approach to an outstanding demolition objective. */
  struct Bird* b = &me.bird;
  if (mission.number == 24 && g_waves && wave_state() == WAVE_RUNNING){
    int d = RUN(b->x,b->y)-g_crest;
    int v = fx_max(0,fx_abs(PORT(b->x,b->y))-M(1432));
    if (fx_hypot(fx_min(fx_abs(d),fx_abs(d-g_second)),v) < M(900)) return 1;
  }
  if (mission.number == 22 || mission.number == 24){
    for (int j = 0; j < 3; ++j){
      char* s = hud.mark[j].text;
      if (!s || (strcmp(s,"SPRING") && strcmp(s,"DAM") && strcmp(s,"BOMB") &&
          strcmp(s,"DROP") && strcmp(s,"SLUICE"))) continue;
      int dx = M(hud.mark[j].x)-b->x, dy = M(hud.mark[j].y)-b->y;
      if (fx_near_hypot(dx,dy) < M(900) && fx_abs(fx_turn(b->yaw,fx_atan2(dy,dx))) < DEGREES(45)) return 1;
    }
  }
  for (int i = 0; i < g_events; ++i) if (g_event[i].a == TARGET_ME || g_event[i].by == TARGET_ME) return 1;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side == SIDE_US || t->bits & (TARGET_CLOSED | TARGET_HIDDEN)) continue;
    int dx = t->x - me.bird.x, dy = t->y - me.bird.y;
    if (fx_near_hypot(dx, dy) < M(700) && fx_abs(fx_turn(me.bird.yaw, fx_atan2(dy, dx))) < DEGREES(35)) return 1;
  }
  return 0;
}

/* Counts one beat of the flight that began at `start`. */
static void quiet_beat(int start){
  ++quiet.beats;
  if (arms.warned) ++quiet.warned;
  quiet.silent = arms.warned ? 0 : quiet.silent + 1;
  quiet.alarm = quiet.silent < 30 ? quiet.alarm + 1 : 0;
  quiet.longest = fx_max(quiet.longest, quiet.alarm);
  quiet.since = busy() ? 0 : quiet.since + 1;
  if (quiet.since > QUIET_AFTER) ++quiet.all;
  if (quiet.since > quiet.most){
    quiet.most = quiet.since;
    quiet.at = g_ticks - start;
    quiet.phase = mission.phase;
  }
}

/* A test pilot flies the running mission to its end, or for so many seconds, and the numbers of that flight are
 * printed. */
static void fly_mission(int skill, int seconds, unsigned seed){
  if (!mission.number){
    printf("line %d: bot needs a running mission, use mission N first\n",line_number);
    ++failures;
    return;
  }
  bot_air_open(skill,seed);
  memset(harm, 0, sizeof harm);
  colours_open();
  ends[0] = 0;
  memset(&quiet, 0, sizeof quiet);
  quiet.silent = 30;
  g_seed = seed*977+5;
  int start = g_ticks, lives = mission.lives;
  int falls[4] = {0,0,0,0}, took[4] = {0,0,0,0};
  while (!mission.over && g_ticks-start < seconds*60){
    int pressed = 0, held = bot_air_beat(&pressed);
    if (traces && (g_ticks-start)%180 == 0)
      printf("  %ds phase %d, at %d %d %d, hull %d, foes %d, target %d (kind %d), lock %d, rounds %d, giant act %d open %d hits %d\n",
             (g_ticks-start)/60,mission.phase,me.bird.x>>16,me.bird.y>>16,me.bird.z>>16,
             me.hull,flyers_left(SIDE_FOE),arms.target,arms.target > 0 ? g_target[arms.target].kind : 0,arms.tone,arms.left[arms.which],
             g_giant.who != NONE ? g_giant.act : 0,g_giant.who != NONE ? g_giant.open : 0,g_giant.who != NONE ? g_giant.hits : 0);
    int before = mission.lives, phase = fx_clamp(mission.phase,0,3), hull = g_target[TARGET_ME].hull;
    beat(held,pressed);
    colours_beat();
    harmed(hull);
    quiet_beat(start);
    ++took[phase];
    if (mission.lives < before) falls[phase] += before-mission.lives;
  }
  printf("mission %d %s after %ds, phase %d, falls %d, points %d, hull %d\n",mission.number,
         mission.over > 0 ? "won" : mission.over < 0 ? "lost" : "timed out",
         (g_ticks-start)/60,mission.phase,lives-mission.lives,mission.points,me.hull);
  printf("  quiet %d%%, longest %ds before second %d in phase %d\n", quiet.all*100/fx_max(1,quiet.beats), quiet.most/60, quiet.at/60, quiet.phase);
  printf("  alarm %d%%, longest %ds\n", quiet.warned*100/fx_max(1,quiet.beats), quiet.longest/60);
  printf("  falls by phase %d %d %d %d+\n",falls[0],falls[1],falls[2],falls[3]);
  printf("  seconds by phase %d %d %d %d+, bonus %d\n",took[0]/60,took[1]/60,took[2]/60,took[3]/60,mission.bonus);
  harm_tell();
  colours_tell();
}

static int armed;                    /* a loadout has been asked for: a mission does not bring its own */

/* What a bad disk or an older game may have left. */
static void spoil(char* name, char* how, int at, int value){
  static int file[65536];
  char path[600];
  sprintf(path, "%s/%s", host_saves ? host_saves : ".", name);
  void* f = fopen(path, "rb");
  int bytes = f ? (int)fread(file, 1, sizeof file, f) : 0;
  if (f) fclose(f);
  if (!strcmp(how, "cut")) bytes = fx_min(bytes, at);
  else if (at * 4 < bytes) file[at] = value;
  f = fopen(path, "wb");
  if (!host_saves || !f || at < 0){
    printf("line %d: NOT SO: %s can be changed\n", line_number, path);
    ++failures;
    return;
  }
  fwrite(file, 1, bytes, f);
  fclose(f);
}

/* A mission from its beginning, with the weapons that are proposed for it unless others have been asked for. */
static void begin_mission(int which, int phase){
  missions_introduce();
  for (int k = 0; !armed && k < 2 && (unsigned)which < MISSION_SLOTS; ++k) st.arm[k] = g_missions[which].special[k];
  mission_from(which, phase);
}

/* Whether a test pilot wins a mission within so many flights, each with other luck. */
static void wins(int which, int skill, int tries){
  for (int i = 1; i <= tries; ++i){
    begin_mission(which, 0);
    fly_mission(skill, 900, (unsigned)i);
    if (mission.over <= 0) continue;
    /* The Centipede can fall into the gap as a whole, and a good shot has the Runner before the final stretch: then the last
     * phase is not needed. */
    int early = (which == 9 || which == 3) && mission.phase + 1 < g_missions[which].phases;
    if (!early && mission.phase + 1 != g_missions[which].phases){
      printf("line %d: NOT SO: mission %d has %d phases, not %d (mission_table.c)\n", line_number, which, mission.phase + 1, g_missions[which].phases);
      ++failures;
    }
    return;
  }
  printf("line %d: NOT SO: a test pilot wins mission %d within %d flights\n", line_number, which, tries);
  ++failures;
}

/* A helping hand for those who play by turns and cannot keep a nose on something from one second to the next: for so many
 * beats it steers as a middling pilot would, at the chosen target, or at the nearest mark if there is none, in a race along
 * the course. Guns, weapons, speed, rolls, flares and the choice of the target are up to the keys. */
static void aim(int beats, int held, int pressed){
  static int ready;
  if (!ready){
    bot_air_open(BOT_MIDDLING, 7);
    bot_race_open(BOT_MIDDLING, 7);
    ready = 1;
  }
  for (int i = 0; i < beats; ++i){
    int k = 0, unused = 0;
    if (menu_page() || me.falling || me.leads || scene_runs()) k = 0;
    else if (race_active()) k = bot_race_beat(&unused);
    else if (arms.target != NONE) k = bot_air_attack(arms.target, &unused);
    else {
      int near = 1 << 30, best = NONE;
      for (int m = 0; m < HUD_MARKS; ++m) if (hud.mark[m].x){
        int far = fx_near_hypot(M(hud.mark[m].x) - me.bird.x, M(hud.mark[m].y) - me.bird.y);
        if (far < near){
          near = far;
          best = m;
        }
      }
      if (best != NONE) k = bot_air_to(M(hud.mark[best].x), M(hud.mark[best].y), M(hud.mark[best].z), 0);
    }
    beat((k & (IN_LEFT | IN_RIGHT | IN_UP | IN_DOWN)) | held, i ? 0 : pressed);
  }
}

/* One line of a script; the first word says which. */
static void command(char* line){
  char w[8][80];
  int n = sscanf(line, "%79s %79s %79s %79s %79s %79s %79s %79s", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
  if (n < 1 || w[0][0] == '#') return;
  if (!strcmp(w[0], "place") && n >= 5) game_place(number(w[1]), number(w[2]), number(w[3]), DEGREES(atoi(w[4])));
  else if (!strcmp(w[0], "hold") && n >= 3) for (int i = number(w[2]) * 60 >> 16; i > 0; --i) beat(keys(w[1]), 0);
  else if (!strcmp(w[0], "press") && n >= 2) beat(0, keys(w[1]));
  else if (!strcmp(w[0], "aim") && n >= 2) aim(number(w[1]) * 60 >> 16, n > 2 ? keys(w[2]) : 0, n > 3 ? keys(w[3]) : 0);
  else if (!strcmp(w[0], "wait") && n >= 2) for (int i = number(w[1]) * 60 >> 16; i > 0; --i) beat(0, 0);
  else if (!strcmp(w[0], "to") && n >= 4) go(number(w[1]), number(w[2]), number(w[3]), 1, n > 4 ? keys(w[4]) : 0);
  else if (!strcmp(w[0], "line") && n >= 4) go(number(w[1]), number(w[2]), number(w[3]), 0, n > 4 ? keys(w[4]) : 0);
  else if (!strcmp(w[0], "time") && n >= 2){
    g_time = number(w[1]) >> 8;
    day_wind(g_time);
  } else if (!strcmp(w[0], "stage") && n >= 2){
    st.stage = fx_clamp(atoi(w[1]), 0, STAGES_OF_DAY - 2);
    st.waters = ((1 << st.stage) - 1) << 1;
    g_springs_stage = st.stage;
    g_time = st.stage * 256;
    g_sea_goal = day_sea(g_time);
    day_wind(g_time);
  } else if (!strcmp(w[0], "camp") && n >= 3){
    if (!camp_open(atoi(w[1]),atoi(w[2]))){
      printf("line %d: camp %s unavailable, rebuild land or free unit slots\n",line_number,w[1]);
      ++failures;
    }
  } else if (!strcmp(w[0], "highsea")){
    st.stage = 5;
    st.waters = 62;
    g_time = (STAGES_OF_DAY-1)*256;
    g_sea = g_sea_goal = day_sea(g_time);
    harbour_open();
  } else if (!strcmp(w[0], "spring") && n >= 5 && g_springs < SPRINGS_MAX){
    struct Spring* s = &g_spring[g_springs++];
    s->x = (short)(atoi(w[1]) / 4);
    s->y = (short)(atoi(w[2]) / 4);
    s->rate = (short)atoi(w[3]);
    s->from = (short)atoi(w[4]);
  } else if (!strcmp(w[0], "shot") && n >= 2){
    char path[600];
    sprintf(path, "%s/%s.png", pics, w[1]);
    shoot(path);
  } else if (!strcmp(w[0], "film") && n >= 2) film_every = atoi(w[1]);
  else if (!strcmp(w[0], "top") && n >= 5){
    char path[600];
    sprintf(path, "%s/%s.png", pics, w[1]);
    top(path, atoi(w[2]), atoi(w[3]), atoi(w[4]));
  } else if (!strcmp(w[0], "trace") && n >= 2) traces = atoi(w[1]);
  else if (!strcmp(w[0], "skill") && n >= 2) g_skill = atoi(w[1]);
  else if (!strcmp(w[0], "won") && n >= 2) won(atoi(w[1]));
  else if (!strcmp(w[0], "lose")) mission_lost("SHOT DOWN");
  else if (!strcmp(w[0], "key") && n >= 2) hud_key(atoi(w[1]));
  else if (!strcmp(w[0], "bot") && n >= 3) fly_mission(skill_of(w[2]), n > 3 ? atoi(w[3]) : 480, n > 4 ? (unsigned)atoi(w[4]) : 1);
  else if (!strcmp(w[0], "races") && n >= 3) run_races(skill_of(w[1]), atoi(w[2]), n > 3 ? atoi(w[3]) : 0, n > 4 ? atoi(w[4]) : 0, n > 5 ? atoi(w[5]) : RACE_OPEN);
  else if (!strcmp(w[0], "race_begin") && n >= 4) race_begin(atoi(w[1]), atoi(w[2]), atoi(w[3]));
  else if (!strcmp(w[0], "race_trial") && n >= 4) race_trial(atoi(w[1]), atoi(w[2]), atoi(w[3]));
  else if (!strcmp(w[0], "race_bot") && n >= 2) fly_race(skill_of(w[1]), n > 2 ? atoi(w[2]) : 200, n > 3 ? (unsigned)atoi(w[3]) : 42);
  else if (!strcmp(w[0], "sample") && n >= 4 && (unsigned)atoi(w[1]) < SAMPLES){
    int i = atoi(w[1]);
    sample[i][0] = number(w[2]);
    sample[i][1] = number(w[3]);
    sample[i][2] = land_ground(sample[i][0],sample[i][1]);
    sample[i][3] = 1;
  }
  else if (!strcmp(w[0], "probe") && n >= 5){
    int many = n > 5 ? atoi(w[5]) : 16;
    for (int i = 0; i <= many; ++i){
      int x = atoi(w[1]) + (atoi(w[3]) - atoi(w[1])) * i / many, y = atoi(w[2]) + (atoi(w[4]) - atoi(w[2])) * i / many;
      int at = land_at(x / 4, y / 4);
      printf("  %d %d: ground %d.%d water %d.%d from %d cover %d\n", x, y, g_ground[at] / 32, g_ground[at] % 32 * 10 / 32, g_water[at] / 32, g_water[at] % 32 * 10 / 32, g_from[at], g_cover[at]);
    }
  } else if (!strcmp(w[0], "plane") && n >= 2){
    st.planes = 255;
    st.plane = atoi(w[1]) & 7;
  } else if (!strcmp(w[0], "loadout") && n >= 3){
    int a = atoi(w[1]), b = atoi(w[2]);
    if ((unsigned)a >= ARMS || (unsigned)b >= ARMS){
      printf("line %d: loadout expects two arm numbers in 0..%d, got %d %d\n",line_number,ARMS-1,a,b);
      ++failures;
    } else {
      st.arm[0] = a;
      st.arm[1] = b;
      armed = 1;
    }
  } else if (!strcmp(w[0], "mission") && n >= 2){
    begin_mission(atoi(w[1]), n > 2 ? atoi(w[2]) : 0);
    if (whole){
      /* From the title straight into it, for a player by turns who begins in the middle. */
      menu_open(PAGE_NONE);
      g_mode = MODE_WAR;
    }
  } else if (!strcmp(w[0], "wins") && n >= 4) wins(atoi(w[1]), skill_of(w[2]), atoi(w[3]));
  else if ((!strcmp(w[0], "restart") || !strcmp(w[0], "crash")) && whole){
    if (*w[0] == 'r') course_shut();
    /* A new process knows of nothing that ran in the old one. */
    if (mission.number) mission_shut();
    if (race_active()) race_shut();
    g_mode = MODE_TITLE;
    fill_words((unsigned*)&st, 0, sizeof(struct State) / 4);
    course_open();
  } else if (!strcmp(w[0], "disk") && n >= 2) host_room = atoi(w[1]);
  else if (!strcmp(w[0], "spoil") && n >= 4) spoil(w[1], w[2], atoi(w[3]), n > 4 ? atoi(w[4]) : 0);
  else if (!strcmp(w[0], "monkey") && n >= 3 && whole) failures += monkey((unsigned)atoi(w[1]), atoi(w[2]));
  else if (!strcmp(w[0], "ending") && whole){
    menu_open(PAGE_NONE);
    ending_open();
  } else if (!strcmp(w[0], "title")){
    course_open();
    whole = 1;
  } else if (!strcmp(w[0], "ending")){
    course_open();
    menu_open(PAGE_NONE);
    whole = 1;
    ending_open();
  } else if (!strcmp(w[0], "tell")){
    struct Bird* b = &me.bird;
    printf("%5d: at %d %d, %d over the datum, %d over the ground, %d m/s, yaw %d, climb %d, lift %d dm/s, hull %d; %d wet cells, %d sliding\n",
           g_ticks, b->x >> 16, b->y >> 16, b->z >> 16, b->above >> 16, b->speed * 60 >> 16, b->yaw * 360 >> 16, b->climb * 360 / 65536, b->lift * 600 >> 16, me.hull, g_wet_cells, g_sliding_cells);
  } else if (!strcmp(w[0], "expect") && n >= 3) expect(n, w);
  else {
    printf("line %d: unknown: %s", line_number, line);
    ++failures;
  }
}

/* Runs a script. 1 if it cannot start or if one of the expectations failed. */
int main(int argc, char** argv){
  int a = 1;
  for (; a + 1 < argc && argv[a][0] == '-'; a += 2){
    if (!strcmp(argv[a], "-root")) host_root = argv[a + 1];
    else if (!strcmp(argv[a], "-pics")) sprintf(pics, "%s", argv[a + 1]);
    else if (!strcmp(argv[a], "-save")) host_saves = argv[a + 1];
  }
  if (a >= argc){ printf("play [-root DIR] [-pics DIR] [-save DIR] SCRIPT\n"); return 1; }
  fx_init();
  if (icons_load("/skyforge2/data/icons.dat")) return 1;
  if (land_init() || land_open() || figures_load() || game_open()){ printf("cannot start: is data/land.dat there?\n"); return 1; }
  save_new();
  course_land();
  game_begin();
  void* f = fopen(argv[a], "rb");
  if (!f){ printf("cannot read %s\n", argv[a]); return 1; }
  static char text[65536];
  int size = fread(text, 1, sizeof text - 1, f);
  fclose(f);
  text[size] = 0;
  for (char* p = text; *p;){
    char* end = p;
    while (*end && *end != '\n') ++end;
    char keep = *end;
    *end = 0;
    ++line_number;
    command(p);
    p = keep ? end + 1 : end;
  }
  if (whole) course_shut();
  return failures ? 1 : 0;
}
