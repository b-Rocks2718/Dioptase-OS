/*
 * SKYFORGE 2: the same keys on the emulated machine give the same war.
 *
 * Four missions and a race are flown for 1,500 beats each by keys that are
 * worked out here from what a player sees: the target that is chosen, the marks
 * and gates on the screen. Everything the game computes is folded into one
 * checksum a flight: with every beat our own path and the state of the dice,
 * now and then all targets and the water, at the end every height, depth and
 * cover of the land. In two of the flights a picture is drawn as the crew
 * draws it, but by one process; here the assembly does it, on the development
 * machine the C that it stands for. The lines must be those that the same file
 * prints there (`make -C tests/skyforge2_guest.dir/sbin host`), built with
 * another compiler for another processor.
 *
 * One process in user mode does it all. There are no workers and no sound, so
 * nothing depends on time. The disk is only read.
 */
#ifdef HOST_BUILD
#include "../../../root/skyforge2/tools/host/host.h"
#else
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#endif
#include "../../../root/skyforge2/game.h"
#include "../../../root/skyforge2/land_load.h"
#include "../../../root/skyforge2/mission.h"
#include "../../../root/skyforge2/course.h"
#include "../../../root/skyforge2/race.h"
#include "../../../root/skyforge2/save.h"
#include "../../../root/skyforge2/spark.h"
#include "../../../root/skyforge2/view.h"
#include "../../../root/skyforge2/plat.h"

#define BEATS 1500
#define PIXELS (VIEW_W * VIEW_H)

static struct Frame frame;
static unsigned sum;
static unsigned short* pic;
static unsigned short* deep;

/* All blocks by one hand; in the game the workers do it together (loop.c). */
void course_land(void){ land_unpack(0, LAND_BLOCKS); }

#ifndef HOST_BUILD
/* No workers here who could still have something to do; the host's one is in tools/host/stand_in.c. */
int crew_settled(void){ return 1; }
#endif

static void fold(int n){ sum = (sum << 5 | sum >> 27) ^ (unsigned)n; }

/* One line of the result, the same on both machines. */
static void tell(char* what, char* name, int beats, unsigned value){
#ifdef HOST_BUILD
  printf("*** skyforge2: %s %s %d %08x\n", what, name, beats, value);
#else
  int args[4];
  args[0] = (int)what;
  args[1] = (int)name;
  args[2] = beats;
  args[3] = (int)value;
  printf("*** skyforge2: %s %s %d %08x\n", args);
#endif
}

/* ---- Hands ---- */

/* Keys that turn the nose towards a place and keep it off the ground. */
static int towards(int x, int y, int z){
  struct Bird* b = &me.bird;
  int off = fx_turn(b->yaw, fx_atan2(y - b->y, x - b->x));
  int far = fx_max(fx_hypot(x - b->x, y - b->y), M(1));
  int floor = land_surface(b->x + BYDIR(M(130), b->nose_x), b->y + BYDIR(M(130), b->nose_y)) + M(22);
  int rise = fx_atan2((fx_max(z, floor) - b->z) >> 8, far >> 8);
  if (rise > 32767) rise -= 65536;
  if (floor > b->z) rise = DEGREES(40);
  int k = off > DEGREES(3) - b->bank / 6 ? IN_LEFT : off < -DEGREES(3) - b->bank / 6 ? IN_RIGHT : 0;
  if (rise - b->climb > DEGREES(3)) k |= IN_UP;
  else if (rise - b->climb < -DEGREES(3)) k |= IN_DOWN;
  return k;
}

/* What somebody does who shoots at whatever is chosen, flies to what is marked, and uses every key now and then. */
static int hands(int* pressed){
  *pressed = 0;
  if (race_active()){
    int gate[5];
    if (!race_next_gate(gate)) return 0;
    int k = towards(gate[0], gate[1], gate[2] + M(6)), off = fx_abs(fx_turn(me.bird.yaw, fx_atan2(gate[1] - me.bird.y, gate[0] - me.bird.x)));
    if (g_ticks % 240 == 0) *pressed = IN_DROP;
    return k | (off > DEGREES(35) ? IN_BRAKE : IN_PUSH);
  }
  if (me.leads || me.falling || scene_runs()) return 0;
  if (arms.warned && g_ticks % 40 == 0) *pressed = g_ticks % 80 ? IN_ROLL : IN_FLARE;
  if (g_ticks % 420 == 0) *pressed |= IN_SWAP;
  if (g_ticks % 900 == 450) *pressed |= IN_LOOP;
  struct Bird* b = &me.bird;
  if (arms.target != NONE && g_ticks % 600 < 420){
    struct Target* t = &g_target[arms.target];
    int far = fx_hypot3(t->x - b->x, t->y - b->y, t->z - b->z), lead = far / fx_max(b->speed + M(7), 1);
    int k = towards(t->x + t->vx * lead, t->y + t->vy * lead, t->z + t->vz * lead);
    if (far < M(620)) k |= IN_FIRE;
    if (t->lock == 256 || (arms.special[arms.which] != ARM_MISSILES && far < M(260))) *pressed |= IN_DROP;
    return k | (far > M(900) ? IN_PUSH : far < M(130) ? IN_BRAKE : 0);
  }
  for (int i = 0; i < HUD_MARKS; ++i){
    struct HudMark* m = &hud.mark[i];
    if (!m->x) continue;
    if (fx_hypot(M(m->x) - b->x, M(m->y) - b->y) < M(170)) *pressed |= IN_DROP;
    return towards(M(m->x), M(m->y), M(m->z) + M(60));
  }
  return towards(M(mission.middle[0]), M(mission.middle[1]), b->z);
}

/* ---- What is compared ---- */

static void fold_us(void){
  struct Bird* b = &me.bird;
  fold(b->x);
  fold(b->y);
  fold(b->z);
  fold(b->yaw);
  fold(b->speed);
  fold(b->boost);
  fold((int)g_seed);
  fold(mission.points);
  fold(me.hull);
}

static void fold_targets(void){
  for (int i = 0; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull_most) continue;
    fold(i << 16 | t->kind << 8 | t->side);
    fold(t->x);
    fold(t->y);
    fold(t->z);
    fold(t->hull);
  }
  fold(g_wet_cells);
  fold(g_sliding_cells);
}

/* Two heights or depths to the word, four covers. */
static void fold_words(unsigned* w, int n){
  unsigned s = sum;
  for (int i = 0; i < n; ++i) s = (s << 5 | s >> 27) ^ w[i];
  sum = s;
}

static void fold_land(void){
  fold_words((unsigned*)g_ground, LAND_CELLS / 2);
  fold_words((unsigned*)g_water, LAND_CELLS / 2);
  fold_words((unsigned*)g_cover, LAND_CELLS / 4);
}

/* ---- Pictures ---- */

/* The passes of the crew (crew.c), one after the other. Without the sparks: their places come from dice that are thrown in
 * the arguments of calls, which each compiler works out in an order of its own. */
static void picture(char* name){
  sparks_clear();
  game_draw(&frame);
  relief_hour(&frame.hour);
  sky_paint(&frame.hour, RING_TURN, frame.time);
  relief_time(frame.time);
  relief_follow(&frame.cam, 1);
  g_pic = pic;
  g_deep = deep;
  picture_prepare(&frame);
  march_dive(&frame.cam, frame.under, 1);
  march_begin(&frame.cam, &frame.hour, frame.time);
  march_columns(0, g_columns);
  warp_rows(&frame.cam, 0, VIEW_H);
  picture_draw(&frame, 0, VIEW_H);
  sum = 1;
  fold_words((unsigned*)pic, PIXELS / 2);
  tell("picture", name, g_ticks, sum);
}

/* ---- Flights ---- */

/* 1,500 beats, and a picture after so many of them (0: none). */
static void flight(char* name, int shown){
  struct Input in;
  sum = 1;
  g_ticks = 0;
  g_beats = 0;
  for (int n = 1; n <= BEATS; ++n){
    in.held = hands(&in.pressed);
    in.held |= in.pressed;
    game_beat(&in);
    fold_us();
    if (n % 50 == 0) fold_targets();
    if (n == shown){
      unsigned kept = sum;
      picture(name);
      sum = kept;
    }
  }
  fold_land();
  tell("flight", name, BEATS, sum);
}

static void war(int number, char* name, int first, int second, int shown){
  save_new();
  st.arm[0] = first;
  st.arm[1] = second;
  g_seed = (unsigned)number;
  mission_begin(number);
  flight(name, shown);
  mission_shut();
}

int main(void){
#ifdef HOST_BUILD
  host_root = "../../../root/skyforge2";
#else
  unsigned began = get_current_jiffies();
#endif
  fx_init();
  pic = (unsigned short*)plat_shared_pages(PIXELS * 2);
  deep = (unsigned short*)plat_shared_pages(PIXELS * 2);
  if (!pic || !deep || icons_load("/skyforge2/data/icons.dat") || land_init() || land_open() || figures_load() || game_open() || relief_init() || sky_init() || march_init()){
    plat_log("***FAIL skyforge2 guest: cannot start; is all of root/skyforge2/data on the disk, and 90 MiB free?\n", NULL);
    return 1;
  }
#ifndef HOST_BUILD
  /* The pages exist now; their names may go. */
  plat_shared_touch();
  plat_shared_forget();
#endif
  save_new();
  course_land();
  game_begin();
  missions_introduce();
  war(1, "scramble", ARM_MISSILES, ARM_BOMBS, 1100);
  war(5, "five_towers", ARM_MISSILES, ARM_BOMBS, 0);
  war(16, "maw", ARM_BOMBS, ARM_TORPEDO, 500);
  war(22, "fortress", ARM_TORPEDO, ARM_BOMBS, 0);
  save_new();
  g_seed = 7;
  race_begin(0, 1, 1);
  flight("race", 0);
  race_shut();
#ifndef HOST_BUILD
  int took = (int)(get_current_jiffies() - began) / 3000;
  printf("skyforge2: %d seconds\n", &took);
  puts("***PASS skyforge2 guest\n");
#endif
  return 0;
}
