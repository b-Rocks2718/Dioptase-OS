/* The others on the road. They keep to their lanes, brake behind whoever is before them, blink before
 * they change over, and make room when somebody flashes at them. There are a dozen of them, always the
 * same: whoever falls far behind is set down again somewhere ahead, out of sight. */
#include "traffic.h"
#include "figures.h"

struct Other others[OTHERS];
static int wanted;                   /* how many there should be here, */
static int quiet = OTHERS;           /* and how many at most for now */

/* What each looks like: its figure, paint, cruising speed (m/s), half its length (cm). */
struct Make {
  short fig;
  short paint;
  short speed;
  short half;
};
static struct Make makes[OTHERS] = {
  {FIG_ESTATE, 0x46A, 31, 230}, {FIG_VAN, 0xBBA, 28, 240}, {FIG_HATCH, 0x37D, 34, 185}, {FIG_SALOON, 0xA64, 33, 220},
  {FIG_BUS, 0xCDD, 25, 520}, {FIG_PICKUP, 0x586, 30, 235}, {FIG_TAXI, -1, 36, 220}, {FIG_MILK, 0xDDC, 24, 280},
  {FIG_HATCH, 0xCB7, 35, 185}, {FIG_SALOON, 0x33A, 32, 220}, {FIG_ESTATE, 0x8A9, 30, 230}, {FIG_VAN, 0x564, 27, 240}
};
#define AHEAD_LEAST 240              /* m: where one is set down */
#define AHEAD_MOST 460
#define BEHIND_MOST 90               /* m: and where it is taken away again */
#define BLINKS 46
#define HOLE_MOST 10                 /* samples of nothing, four metres each: more than that no planks span */
static char whole[EDGES_MAX];        /* what is known of each road: 0 not looked at yet, 1 whole, 2 broken */

void traffic_clear(int many){
  if (many >= 0) wanted = fx_min(many, OTHERS);
  quiet = OTHERS;
  for (int i = 0; i < EDGES_MAX; ++i) whole[i] = 0;
  for (int i = 0; i < OTHERS; ++i){
    others[i].there = 0;
    others[i].wait = i * 25;
  }
}

void traffic_quiet(int many){ quiet = many; }

int lane_middle(struct Lie* lie, int lane){
  int lanes = fx_max(lie->sample->lanes, 1);
  int half = fx_min(lie->left_side, lie->right_side);
  return -half + half * 2 / lanes * lane + half / lanes;
}

/* Of the lanes of a road the first one and how many there are for those who go a way: the right half,
 * as they look, where the number is even; all of them where it is odd. */
static int lanes_for(int lanes, int back, int* first){
  if (lanes < 2 || lanes % 2){
    *first = 0;
    return lanes;
  }
  *first = back ? 0 : lanes / 2;
  return lanes / 2;
}

/* Whether a road has a hole or water in it that an ordinary car does not get over. */
static int broken(int edge){
  if (!whole[edge]){
    struct Edge* e = &g_region.edges[edge];
    int run = 0;
    int most = 0;
    for (int i = 0; i < e->count; ++i){
      int ground = g_region.samples[e->first + i].ground;
      run = ground == GROUND_NOTHING || ground == GROUND_WATER ? run + 1 : 0;
      most = fx_max(most, run);
    }
    whole[edge] = (char)(most > HOLE_MOST ? 2 : 1);
  }
  return whole[edge] == 2;
}

/* Whether the way of somebody who drives on from a place is whole for the next four hundred metres. */
static int way_whole(struct Spot* from, int back){
  struct Spot s = *from;
  int last = -1;
  for (int k = 0; k < 9; ++k){
    if (s.edge != last && broken(s.edge)) return 0;
    last = s.edge;
    s.along += back ? -M(50) : M(50);
    s.across = 0;
    if (road_cross(&s) < 0) return 1;
    back = fx_cos(s.yaw) < 0;
  }
  return 1;
}

/* Set one down `ahead` before us: if there is a road with lanes, and nobody stands there. */
static int set_down(int i, int ahead){
  struct Other* o = &others[i];
  struct Spot s = me.car.at;
  int first;
  int back = fx_cos(me.car.course) < 0;
  s.across = 0;
  s.over = 0;
  s.yaw = back ? ANGLE_HALF : 0;
  s.along += back ? -ahead : ahead;
  for (int hop = 0; hop < 3; ++hop){
    int crossed = road_cross(&s);
    if (crossed < 0) return 0;
    if (!crossed) break;
  }
  struct Edge* e = &g_region.edges[s.edge];
  struct Sample* a = &g_region.samples[e->first + fx_clamp(s.along / M(SAMPLE_M), 0, e->count - 1)];
  if (a->lanes < 2 || e->flags & (EDGE_SECRET | EDGE_OLD) || a->ground == GROUND_NOTHING) return 0;
  back = fx_cos(s.yaw) < 0;
  /* Every third one comes towards us, where there is a half for that. */
  if (a->lanes % 2 == 0 && fx_random(&g_seed, 3) == 0) back = !back;
  s.yaw = back ? ANGLE_HALF : 0;
  if (!way_whole(&s, back)) return 0;
  int many = lanes_for(a->lanes, back, &first);
  int lane = first + fx_random(&g_seed, many);
  o->car.grip = 256;
  o->car.planks = 1;
  o->car.top = SPEED(makes[i].speed);
  car_place(&o->car, s.edge, s.along, 0, back);
  o->car.at.across = lane_middle(&o->car.lie, lane);
  road_lie(&o->car.lie, &o->car.at);
  for (int k = 0; k < OTHERS; ++k){
    int side;
    if (k == i || !others[k].there) continue;
    if (fx_abs(road_gap(&o->car.at, &others[k].car.at, &side)) < M(26)) return 0;
  }
  o->there = 1;
  o->lane = o->goal = lane;
  o->blink = o->slow = o->thanks = o->angry = o->passed = o->lost = 0;
  o->car.v = SPEED(makes[i].speed);
  return 1;
}

/* What one of them does in a beat. */
static void drive(int i){
  struct Other* o = &others[i];
  struct Car* c = &o->car;
  struct Drive d;
  int speed = SPEED(makes[i].speed);
  int side;
  int first;
  int back = fx_cos(c->course) < 0;
  int lanes = fx_max(c->lie.sample->lanes, 1);
  int same = lanes_for(lanes, back, &first);
  int gap = road_gap(&c->at, &me.car.at, &side);
  /* Behind somebody: slower. Everybody looks only now and then. */
  if ((g_ticks + i) % 4 == 0){
    if (gap > 0 && gap < M(24) && fx_abs(side) < M(2) && me.car.v < c->v + SPEED(3)) o->slow = 12;
    for (int k = 0; k < OTHERS; ++k){
      if (k == i || !others[k].there) continue;
      int far = road_gap(&c->at, &others[k].car.at, &side);
      if (far > 0 && far < M(26) && fx_abs(side) < M(2) && others[k].car.v < c->v + SPEED(2)) o->slow = 12;
    }
  }
  if (o->slow){
    o->slow -= 1;
    speed = speed * 5 / 8;
  }
  /* Flashed at from behind: it says thank you with its hazard lights and makes room. */
  if (me.flash == 24 && gap != ROAD_FAR && gap < 0 && gap > -M(90)){
    road_gap(&c->at, &me.car.at, &side);
    o->thanks = 44;
    if (same > 1 && !o->blink && fx_abs(side) < M(3)){
      o->goal = o->lane + (o->lane + 1 < first + same ? 1 : -1);
      o->blink = BLINKS;
    }
    audio_effect(SFX_FLASH_ANSWER, 120);
  }
  if (o->blink && --o->blink == BLINKS / 2) o->lane = o->goal;
  if (o->thanks) o->thanks -= 1;
  if (o->angry) o->angry -= 1;
  drive_follow(c, &d, lane_middle(&c->lie, fx_clamp(o->lane, first, first + same - 1)), fx_max(fx_min(speed, drive_most(c, PULL(16))), SPEED(6)));
  c->did = 0;
  car_tick(c, &d);
  if (c->did & DID_CROSS && (fx_cos(c->course) < 0) != back){
    /* The next road runs the other way: its lanes are counted from the other side. */
    o->lane = lanes - 1 - o->lane;
    o->goal = lanes - 1 - o->goal;
  }
}

int cars_meet(struct Car* a, struct Car* b, int half){
  int side;
  int gap = road_gap(&a->at, &b->at, &side);
  if (gap == ROAD_FAR || fx_abs(a->at.over - b->at.over) > CM(140)) return 0;
  int long_by = CAR_LONG + half - fx_abs(gap);
  int wide_by = CAR_HALF * 2 - fx_abs(side);
  if (long_by <= 0 || wide_by <= 0) return 0;
  int way = side >= 0 ? 1 : -1;      /* b is to the right of a, as a looks */
  int road = fx_cos(a->course) < 0 ? -way : way;
  if (a->shunt || b->shunt || wide_by < long_by){
    /* Flank to flank: a shunt throws the other one far, anything else is a little push for both. */
    if (a->shunt && (a->shunt > 0) == (way > 0)){
      b->push = road * CM(55);
      b->stun = 45;
      b->v = b->v * 4 / 5;
      a->shunt = 0;
      return HIT_SHUNT;
    }
    if (b->shunt && (b->shunt < 0) == (way > 0) == (fx_cos(fx_turn(a->course, b->course)) >= 0)){
      a->push = -road * CM(62);
      a->stun = 26;
      a->shunt = 0;
      b->shunt = 0;
      return HIT_SHUNTED;
    }
    a->at.across -= road * (wide_by / 2 + CM(2));
    b->at.across += road * (wide_by / 2 + CM(2));
    return 1;
  }
  int against = fx_cos(fx_turn(a->course, b->course)) < 0;
  int hard = against ? a->v + b->v : gap > 0 ? a->v - b->v : b->v - a->v;
  if (against){
    a->v = a->v / 4;
    b->v = 0;
    b->stun = 60;
    b->at.across += road * wide_by;
  } else if (gap > 0){
    int v = b->v;
    b->v = fx_max(a->v, v);
    a->v = fx_max(fx_min(a->v, v) - SPEED(4), 0);
  } else {
    int v = a->v;
    a->v = fx_max(b->v, v);
    b->v = fx_max(fx_min(b->v, v) - SPEED(4), 0);
  }
  return fx_max(hard, 1);
}

/* It and we: closeness is rewarded, touching is not. */
static void beside_us(int i, int gap, int side){
  struct Other* o = &others[i];
  struct Car* a = &me.car;
  struct Car* b = &o->car;
  int large = makes[i].fig == FIG_BUS || makes[i].fig == FIG_MILK;
  if (!o->passed && gap < 0 && gap > -M(8)){
    int against = fx_cos(fx_turn(a->course, b->course)) < 0;
    int past = against ? a->v + b->v : a->v - b->v;
    o->passed = 1;
    if (past > SPEED(8)) audio_pass(large ? PASS_TRUCK : PASS_CAR, past / 656 * 60, side > 0 ? 70 : -70);
    if (fx_abs(side) < CAR_HALF * 2 + CM(110) && past > SPEED(18)) me_close();
  }
  if (gap > M(12)) o->passed = 0;
  if (gap > M(5) && gap < M(30) && fx_abs(side) < CM(140) && a->v > SPEED(40) && b->v > SPEED(20)) me_draught();
  int hard = cars_meet(a, b, CM(makes[i].half));
  if (!hard) return;
  if (hard == HIT_SHUNT){
    audio_effect(SFX_SHUNT_HIT, 230);
    o->angry = 90;
    audio_effect(SFX_HORN_CAR, 150);
  } else if (hard > SPEED(20)){
    /* Whoever is run into from behind has only been pushed. */
    audio_effect(SFX_HIT, 220);
    if (gap > 0) me_hurt();
  } else if (g_ticks % 8 == 0) audio_effect(SFX_HIT_LIGHT, 120);
}

void traffic_beat(void){
  for (int i = 0; i < wanted; ++i){
    struct Other* o = &others[i];
    int side;
    if (!o->there){
      if (i >= quiet) continue;
      if (o->wait) o->wait -= 1;
      else if (!set_down(i, M(AHEAD_LEAST + fx_random(&g_seed, AHEAD_MOST - AHEAD_LEAST)))) o->wait = 20 + fx_random(&g_seed, 60);
      continue;
    }
    drive(i);
    int gap = road_gap(&me.car.at, &o->car.at, &side);
    o->lost = gap == ROAD_FAR ? o->lost + 1 : 0;
    if (o->lost > 90 || o->car.fall || o->car.did & DID_END || (gap != ROAD_FAR && (gap < -M(BEHIND_MOST) || gap > M(AHEAD_MOST + 160)))){
      o->there = 0;
      o->wait = 20 + fx_random(&g_seed, 90);
      continue;
    }
    if (gap != ROAD_FAR) beside_us(i, gap, side);
  }
}

void traffic_draw(struct Frame* f){
  int slot = 0;                      /* the nearest are heard */
  for (int i = 0; i < wanted; ++i){
    struct Other* o = &others[i];
    struct Car* c = &o->car;
    int side;
    if (!o->there) continue;
    int gap = road_gap(&me.car.at, &c->at, &side);
    if (gap == ROAD_FAR) continue;
    unsigned lamps = OTHER_HEAD | OTHER_TAIL | OTHER_CABIN;
    if (o->slow || c->stun) lamps |= OTHER_BRAKE;
    if (o->thanks && (o->thanks >> 3 & 1)) lamps |= OTHER_BLINK_L | OTHER_BLINK_R;
    if (o->blink && (o->blink >> 3 & 1)) lamps |= (o->goal > o->lane) != (fx_cos(c->course) < 0) ? OTHER_BLINK_R : OTHER_BLINK_L;
    struct FigureDraw* d = car_draw(f, c, makes[i].fig, lamps, makes[i].paint);
    if (d) d->shine = 110;
    if (gap < M(150)) beam_add(f, c, 2, 0, 34, 0xFFDCA0);
    if (slot < OTHER_COUNT && fx_abs(gap) < M(70)){
      int against = fx_cos(fx_turn(me.car.course, c->course)) < 0;
      int closing = against ? me.car.v + c->v : me.car.v - c->v;
      int large = makes[i].fig == FIG_BUS || makes[i].fig == FIG_MILK;
      audio_other(slot++, large ? VEH_HAUL : VEH_CAR, c->v / 656 * 60, fx_abs(gap) >> 16, (gap > 0 ? closing : -closing) / 656 * 60, fx_clamp(side >> 12, -64, 64));
    }
  }
  while (slot < OTHER_COUNT) audio_other(slot++, VEH_NONE, 0, 0, 0, 0);
}
