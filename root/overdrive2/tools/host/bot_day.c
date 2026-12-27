/* A flying start, then just key presses through course_beat. The ordinary
 * bots borrow the navigator for traffic, forks, gliding and the old bridge. The
 * record driver also tries a chosen cornering speed and uses the charge. */
#include "host.h"
#include "bot.h"
#include "../../course.h"
#include "../../stretch.h"
#include "../../night.h"
#include "../../things.h"
#include "../../traffic.h"

/* Open the passages and give the driver every part for a daylight test. */
void day_setup(void){
  st.stage = 9;
  st.rivals = 254;
  st.parts = 31;
  st.valves = 6;
  st.lamps = LAMPS_MOST;
  st.met = MET_KIT | MET_HUT | MET_BUS | MET_LIGHTHOUSE;
  memset(st.thing,1,sizeof st.thing);
  memset(st.driven,255,sizeof st.driven);
  night_force(-1,1);
  game_enter(st.region,1);
  me_mend();
}

/* Sum the actual sample intervals, including partial first and last edges. */
static int length_of(struct Thing* a, struct Thing* b){
  int sum = 0;
  for (int i = 0; i < a->p[2]; ++i){
    int first = a->p[3+i], last = b->p[3+i];
    int start = fx_abs(first)-1, end = fx_abs(last)-1;
    for (int j = first; j <= last; ++j) sum += edge_length(fx_abs(j)-1);
    if (!i) sum -= first < 0 ? edge_length(start)-FROM_UNITS(a->along) : FROM_UNITS(a->along);
    if (i+1 == a->p[2]) sum -= last < 0 ? FROM_UNITS(b->along) : edge_length(end)-FROM_UNITS(b->along);
  }
  return sum;
}

/* Steer into the widening on the approach, before crossing the cut. */
static int fork_lane(struct Car* c, struct Thing* a, struct Thing* b, int leg){
  int last = b->p[3+leg];
  int edge = c->at.edge;
  int back = last < 0;
  int left = back ? c->at.along : edge_length(edge)-c->at.along;
  if (leg+1 >= a->p[2]) return 0;
  while (edge != fx_abs(last)-1 && left <= M(115)){
    edge += back ? -1 : 1;
    if (edge < 0 || edge >= g_region.head->nedge) return 0;
    left += edge_length(edge);
  }
  if (left > M(115)) return 0;
  int next = fx_abs(a->p[4+leg])-1;
  struct EdgeLink* link = g_region.edges[edge].link[!back];
  for (int i = 0; i < LINKS; ++i)
    if (link[i].edge == next) return fx_clamp(-FROM_UNITS(link[i].shift),
        CM(125)-c->lie.left_side,c->lie.right_side-CM(125));
  return 0;
}

/* Look for a gap on either side of slower traffic. Hold the chosen
 * lane until the rear bumper has cleared the other driver. */
static int passing(struct Car* c){
  int back = fx_cos(c->course) < 0;
  int closest = M(98), lane = 0;
  for (int i = 0; i < OTHERS; ++i){
    if (!others[i].there) continue;
    int side;
    int gap = road_gap(&c->at,&others[i].car.at,&side);
    if (gap < -M(8) || gap >= closest || gap == ROAD_FAR) continue;
    int at = c->at.across + (back ? -side : side);
    if (fx_abs(at) > CM(315)) continue;
    closest = gap;
    lane = fx_clamp(at + (at > 0 ? -CM(365) : CM(365)),
                    CM(110)-c->lie.left_side,c->lie.right_side-CM(110));
  }
  return lane;
}

/* Start at speed on a run-in, long enough to settle the camera. The
 * keyboard, never the simulated car, is changed after this point. */
int day_run(int number, char* skill, int pull, int drift, void (*picture)(void)){
  struct Thing* line[2] = {0,0};
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind == THING_STRETCH && t->p[0] == number && (t->p[1] == 0 || t->p[1] == 1)) line[t->p[1]] = t;
  }
  if (number < 1 || number > STRETCHES || pull < 1 || pull > 100 || drift < 0) return -1;
  if (!line[0] || !line[1] || st.stage < 9) return -1;
  int expert = !strcmp(skill,"record");
  if (!expert && bot_skill(skill,0)) return -1;
  int region = st.region;
  struct Car* c = &me.car;
  struct Thing* start = line[0];
  int begin = fx_max(M(1),FROM_UNITS(start->along)-M(100));
  /* A timing comparison needs the same traffic on each run-in. */
  g_seed = 1;
  traffic_clear(-1);
  car_place(c,start->edge,begin,0,0);
  c->v = SPEED(52);
  c->bar = FIX_ONE;
  me.safe = c->at;
  me_mend();
  int running = 0;
  int last = 0;
  int steps = 0;
  int glides = 0;
  int boosts = 0;
  int slides = 0;
  int length = length_of(start,line[1]) >> 16;
  for (int j = 0; j < 60*245; ++j){
    int leg = running ? stretch_leg() : 0;
    struct Input in = {0};
    int target = fork_lane(c,start,line[1],leg);
    int lane = target ? target : passing(c);
    if (!expert) bot_beat(&in);
    /* A merge can put us on the far shoulder just before a second turn. */
    if (expert || lane || (leg && fx_abs(c->at.across) > M(5))){
      struct Drive d;
      int most = drive_most(c,PULL(expert ? pull : 44));
      if (!expert) most = most*g_bot.pace/100;
      if (target) most = fx_min(most,SPEED(43));
      drive_follow(c,&d,lane,most);
      in.held = d.gas ? IN_GAS : d.brake ? IN_BRAKE : 0;
      /* Pulse the key nearest to the desired wheel position. */
      if (d.steer > fx_max(10,c->wheel-6)) in.held |= IN_RIGHT;
      if (d.steer < fx_min(-10,c->wheel+6)) in.held |= IN_LEFT;
      /* Keep 45 percent for holding the lamps over the 212 m bridge. */
      int reserve = number == 12 && leg < 4 ? FIX_ONE*45/100 : -1;
      if (expert && most > SPEED(58) && c->v > SPEED(32) && c->bar > reserve) in.held |= IN_RUSH;
      if (expert && drift && fx_abs(c->lie.bend) > drift && fx_abs(d.steer) > 105) in.held |= IN_DRIFT;
      in.turn = 0;
    }
    if (c->air > 3) in.held |= IN_DRIFT;
    if (g_region.edges[c->at.edge].flags & EDGE_OLD) in.held |= IN_FLASH;
    in.pressed = in.held & ~last;
    last = in.held;
    course_beat(&in);
    picture();
    boosts += !!c->rushing;
    glides += !!c->glides;
    slides += !!c->slide;
    if (stretch_active() == number) running = 1;
    else if (running || j > 300) break;
    if (st.region != region || c->fall || me.dark) break;
    ++steps;
  }
  int best = st.stretch[number-1];
  int time = running && stretch_elapsed() && best ? stretch_elapsed() : 0;
  printf("trial %d %s %d %d length %d beats %d keys %d boost %d drift %d glide %d at %s %d\n",
         number,skill,pull,drift,length,time,steps,boosts,slides,glides,
         region_name(g_region.edges[c->at.edge].name),c->at.along>>16);
  return time ? 0 : -1;
}
