/* The others in a race of the Grand Prix: who they are, and what they do with their hands (gp.h).
 *
 * Nobody cheats here. A driver only turns the wheel, steps on it, drifts, leaps and plays what a cassette has given; his
 * car does what ours would do. What he knows of the track is the line and the bends of the next hundred and fifty metres.
 * What makes races close is a matter of nerves (nerves): whoever is far before us takes it easier, by less than a fifth of
 * the speed; while we lead, the next three do not let us get out of sight, by less than an eighth; and whoever has us in
 * the mirror makes mistakes sooner. */
#include "gp.h"
#include "figures.h"

/* The first is the car of the night. Whoever we choose to be, the others race; then somebody of theirs drives the first.
 * The last four of the numbers are for whoever plays: how much faster, how well it holds, how soon it is to be itself again
 * after a blow, and the cup that has to be won before one gets it (0: none). */
struct Driver g_drivers[DRIVERS] = {
  {"KIT", FIG_SEVEN, -1, 0x26F, VEH_CAR, SFX_HORN_CAR, 220, 256, 256, 90, 80, 85, 20, 70, 0xF, 0, 0, 0, 0, 0},
  {"ODETTE", FIG_ODETTE, -1, 0xEEE, VEH_CABRIO, SFX_HORN_CABRIO, 230, 250, 254, 92, 60, 95, 10, 60, 0x33, 0xC0, -1, 2, -1, 0},
  {"BRAM", FIG_BRAM, -1, 0xF86, VEH_PATROL, SFX_HORN_PATROL, 240, 330, 249, 80, 40, 80, 80, 40, 0xC3, 0x300, 1, -1, 1, 0},
  {"INES", FIG_HAUL, -1, 0x4AF, VEH_HAUL, SFX_HORN_HAUL, 300, 620, 246, 86, 20, 70, 70, 50, 0xC3, 0x300, 3, -3, 3, 0},
  {"PIM+PO", FIG_PIM, -1, 0x8F6, VEH_MOTO, SFX_HORN_MOTO, 130, 120, 256, 62, 90, 60, 30, 90, 0x3, 0x2, -1, 3, -2, 0},
  {"VEIT", FIG_VEIT, -1, 0x5DF, VEH_RALLY, SFX_HORN_RALLY, 180, 200, 251, 74, 100, 72, 40, 70, 0x7, 0x18, -1, 2, -1, 0},
  {"SAL", FIG_SAL, -1, 0xDB5, VEH_BOAT, SFX_HORN_BOAT, 250, 290, 248, 88, 40, 90, 30, 50, 0x33, 0xC0, 1, -1, 0, 0},
  {"SEVEN", FIG_TWIN, 0x433, 0xBBF, VEH_CAR, SFX_HORN_CAR, 220, 256, 257, 97, 90, 100, 10, 60, 0x30F, 0xC00, 2, 1, -1, 4},
  {"OLE", FIG_OLE, -1, 0xFA6, VEH_CAR, SFX_SHIP_HORN, 235, 300, 243, 78, 30, 66, 50, 60, 0x33, 0xC0, 0, -1, 2, 0},
  {"BELL", FIG_BELL, -1, 0x9EF, VEH_HAUL, SFX_STATION_BELL, 280, 380, 240, 84, 20, 74, 20, 40, 0x33, 0xC0, 1, -2, 3, 1},
  {"REX", FIG_REX, -1, 0x3CF, VEH_CAR, SFX_BARK, 185, 180, 250, 46, 80, 45, 60, 100, 0x33, 0xC0, -2, 3, 1, 3},
  {"LOU", FIG_LOU, -1, 0xC8F, VEH_CAR, SFX_HORN_CAR, 230, 270, 244, 90, 30, 85, 10, 50, 0x33, 0xC0, 2, -2, 1, 2}
};

#define HOLD_ROAD 44                 /* m/s per second to the side that ordinary tyres and the road's help are good for, */
#define HOLD_DRIFT 58                /* and while drifting */

int g_form;

void driver_open(struct Racer* r){
  r->nerve = 200 + fx_random(&r->dice, 500);
  r->quick = g_drivers[r->who].quick;
  r->lane = 0;
  r->form = (r->no * 5 + g_form) % (RACERS - 1);
}

/* How much faster or slower than usual he goes, by how he lies to us. All of it holds for the straights and, by twice and a
 * half as much, for the bends (driver_drive). What the numbers do is in the table of all tracks: a good hand is to win
 * three races of four in the night, a middling one to come in third or fourth, and neither to drive alone. */
static void nerves(struct Racer* r){
  struct Driver* w = &g_drivers[r->who];
  int to_us = (r->gone - g_racers[0].gone) / 256;       /* metres he is before us */
  static short base[CLASSES] = {-9, 7, 15};
  /* On his own he is as fast as his form of the day: the best and the worst are an eighth apart, so that a field comes in
   * over ten seconds and more. */
  int quick = w->quick + base[g_prix.class] - r->form * 16 / 5 - g_tracks[g_lap.track].ease;
  if (!g_prix.alone && !g_racers[0].done){
    int leads = g_racers[0].place == 1;
    int behind = r->place - g_racers[0].place;
    /* The last thousand metres are ours if we have come to them as the first: they keep a little more away. */
    int left = (g_prix.laps * (g_lap.length >> 8) - g_racers[0].gone) / 256;
    int late = left < 1100 && !g_prix.tour;
    int room = late ? 60 : 14;
    /* Whoever has got away lets us come near again; but the farther he is, the less he cares for us. */
    if (to_us > 15){
      int ease = fx_min(to_us - 15, 46);
      if (to_us > 100) ease = fx_max(ease - (to_us - 100) / 4, 12);
      quick -= ease;
    }
    /* Nobody leads alone: the next one after us does not let us get out of sight, four more follow in a row, and those
     * who are just before the last lose no more than that either. */
    int lags = -room - 14 * (behind - 1) - to_us;       /* metres that he is farther behind than his place in that row */
    if (leads && behind > 0 && behind < 6 && lags > 0) quick += fx_min(lags * 2 / 3, g_prix.class ? 40 : 24);
    if (leads && late && to_us > -room) quick -= 24;
    if (g_racers[0].place > 9 && behind >= -2 && to_us > 50) quick -= fx_min((to_us - 50) / 4, 22);
  }
  r->quick = quick;
  if (r->slips) r->slips -= 16;
  if (r->slips < 0) r->slips = 0;
  /* With us in the mirror the next mistake comes sooner. */
  int pressed = to_us > 0 && to_us < 26;
  r->nerve -= pressed ? 48 : 16;
  if (r->nerve > 0) return;
  r->nerve = 200 + w->clean * 9 + fx_random(&r->dice, 500);
  if (fx_random(&r->dice, 100) >= w->clean / 2) r->slips = 40 + fx_random(&r->dice, 50);
  r->lane = CM(fx_random(&r->dice, 520) - 260) / 100 * (110 - w->lines);
}

/* The bends ahead, from `from` to `to` metres before him: the sum of their angles, to the right positive. */
static int turns(struct Racer* r, int from, int to){
  int sum = 0;
  int at = r->at + M(from);
  for (int k = from; k < to; k += STEP_M){
    sum += lap_step(at)->bend;
    at += M(STEP_M);
  }
  return sum * 652 / 256;            /* 1/16384 of a radian a metre, four metres, in angles */
}

/* Whether to take the short cut that comes: he decides once, a while before it. */
static void choose_cut(struct Racer* r){
  for (int i = 0; i < g_lap.cuts; ++i){
    struct Cut* c = &g_lap.cut[i];
    int until = lap_wrap(c->from - r->at);
    if (until > M(150) || r->asked == i + 1) continue;
    r->asked = i + 1;
    int able = !c->push || r->item == ITEM_NITRO || r->item == ITEM_LIGHT || r->car->bar > FIX_ONE * 2 / 3;
    r->cut = able && fx_random(&r->dice, 100) < c->often ? i + 1 : 0;
    return;
  }
  /* Far behind it the question may come again, in the next lap. */
  if (r->asked){
    int since = lap_wrap(r->at - g_lap.cut[r->asked - 1].to);
    if (!r->branch && since > M(30) && since < M(300)) r->asked = r->cut = 0;
  }
}

/* Past those before him, and not into those beside him. */
static int round_others(struct Racer* r, int side, int* speed){
  struct Driver* w = &g_drivers[r->who];
  struct Step* s = lap_step(r->at);
  int left = -CM(s->left) + CM(140), right = CM(s->right) - CM(140);
  if (r->branch){
    left = -r->car->lie.left_side + CM(120);
    right = r->car->lie.right_side - CM(120);
  }
  for (int i = r->place - 2; i >= 0; --i){
    struct Racer* o = g_order[i];
    int gap = (o->gone - r->gone) * 256;
    if (gap > M(30)) break;
    if (o->branch != r->branch) continue;
    int need = CAR_HALF * 2 + CM(o->bus ? 160 : 60);
    int off = side - o->side;
    if (fx_abs(off) >= need) continue;
    if (gap > M(9) && o->car->v > r->car->v + SPEED(1)) continue;
    /* In his wake as long as that is worth something, then out of it to the side with more room. */
    if (gap > M(8) && r->draught < 80 && w->clean > 60 && o->car->v > SPEED(40)) continue;
    int to_right = right - o->side, to_left = o->side - left;
    int way = to_right > need + CM(50) && (off >= 0 || to_left < need) ? 1 : to_left > need ? -1 : 1;
    side = o->side + way * need;
    if (gap < M(9) && fx_abs(r->side - o->side) < CAR_HALF * 2 + CM(10)) *speed = fx_min(*speed, o->car->v + SPEED(1));
  }
  if (w->rough > 60) return fx_clamp(side, left, right);
  for (int i = r->place - 3; i <= r->place + 1; ++i){
    if (i < 0 || i >= g_prix.many || g_order[i] == r) continue;
    struct Racer* o = g_order[i];
    if (fx_abs(o->gone - r->gone) > 5 * 256 || o->branch != r->branch) continue;
    int room = CAR_HALF * 2 + CM(25);
    if (o->side > r->side) side = fx_min(side, o->side - room);
    else side = fx_max(side, o->side + room);
  }
  return fx_clamp(side, left, right);
}

/* Round whatever large thing a track moves across the road, or slowly up to it where there is no room beside it. */
static int round_dangers(struct Racer* r, int side, int* speed){
  for (int i = 0; i < g_danger; ++i){
    struct Danger* d = &g_dangers[i];
    if (d->branch != r->branch) continue;
    int gap = lap_wrap(d->at - r->at + M(10));
    if (gap > M(100)) continue;
    gap -= M(10) + d->half;
    int need = d->wide + CAR_HALF + CM(50);
    /* Where it will be when he comes to it. */
    int there = d->side + d->goes * fx_clamp(gap / fx_max(r->car->v - d->runs, SPEED(12)), 0, 120);
    if (fx_abs(side - there) >= need || gap < -M(6)) continue;
    struct Step* s = lap_step(d->at);
    int right = (d->branch ? r->car->lie.right_side : CM(s->right)) - CM(120) - there;
    int left = there + (d->branch ? r->car->lie.left_side : CM(s->left)) - CM(120);
    if (right < need && left < need){
      /* No way past it: as slow as it takes to stand before it. */
      if (gap < M(70)) *speed = fx_min(*speed, SPEED(12) + fx_max(gap, 0) / 80);
      continue;
    }
    /* On the freer side; behind it, if it crosses. */
    int way = right < need ? -1 : left < need ? 1 : d->goes ? d->goes > 0 ? -1 : 1 : r->side >= there ? 1 : -1;
    side = there + way * need;
  }
  return side;
}

/* Turns the wheel towards a side of the road, drifting where the bend asks for it. */
static void steer(struct Racer* r, struct Drive* d, int side){
  struct Car* c = r->car;
  struct Driver* w = &g_drivers[r->who];
  int back = lap_back(&c->at);
  int v = fx_max(c->v, SPEED(6));
  int off = fx_turn(back ? ANGLE_HALF : 0, c->course);
  int want = fx_turn(0, fx_atan2(side - r->side, fx_max(v * 26, M(9))));
  int need = want - off;
  int bend = r->branch ? back ? -c->lie.bend : c->lie.bend : (lap_step(r->at + v * 7)->bend + lap_step(r->at + v * 11)->bend) / 2;
  int road = FXMUL(v, bend * 41722 / 256) >> 8;            /* angle a beat that the road turns */
  int ahead = r->branch ? 0 : turns(r, 4, 76);
  int hard = fx_abs(road) * (v >> 8) / 741;                 /* how hard it pushes to the side, metres a second in a second */
  if (!c->slide){
    int turn = need / 9 + road * 166 / 256;
    int hold = fx_min(fx_muldiv(PULL(31) * c->grip / 256, 10430, v), 420);
    d->steer = fx_clamp(turn * 256 / fx_max(hold, 1), -256, 256);
    /* A bend worth it: hard enough, and long enough for a charge. */
    int worth = 34 - w->drifts / 8;
    if (!c->air && hard > worth && fx_abs(ahead) > DEGREES(34) && (ahead > 0) == (road > 0) && c->v > SPEED(26) && fx_random(&r->dice, 100) < w->drifts){
      d->drift = 1;
      d->steer = road > 0 ? 256 : -256;
      r->turns = 0;
    }
    return;
  }
  /* In a drift the wheel only says how tight it is. Letting go turns the car by half of its slip: so that is the moment
   * when so much is left of the bend. */
  int turn = (need / 9 + road * 216 / 256) * c->slide;
  int hold = fx_min(fx_muldiv(PULL(50) * c->hold / 256, 10430, v), 420);
  int into = (turn * 256 / fx_max(hold, 1) - 150) * 256 / 130;
  d->steer = fx_clamp(into, c->charge ? -256 : 0, 256) * c->slide;     /* before that it would turn over (car.c) */
  d->drift = 1;
  int left = ahead * c->slide - off * c->slide;
  r->turns = into < -256 ? r->turns + 1 : 0;
  if (left < fx_abs(c->slip) / 2 + DEGREES(2) || r->turns > 14) d->drift = 0;
}

void driver_drive(struct Racer* r, struct Drive* d){
  struct Car* c = r->car;
  struct Driver* w = &g_drivers[r->who];
  if ((g_ticks + r->no) % 16 == 0) nerves(r);
  choose_cut(r);
  int v = fx_max(c->v, SPEED(6));
  int scale = c->grip;               /* faster classes hold better, too */
  int speed = SPEED(130);
  int side, there;
  if (r->branch) side = 0;
  else {
    struct Step* s = lap_step(r->at + v * 30);
    side = CM(s->line) / 100 * (40 + w->lines * 6 / 10) + r->lane;
    if (r->slips) side = -side;
  }
  if (!r->bus && (g_ticks + r->no) % 4 == 0){
    r->wish = item_wish(r, 46, &there);
    r->wish_side = there;
  }
  if (r->wish && !r->bus) side = r->wish_side;
  if (r->cut && !r->branch && lap_wrap(g_lap.cut[r->cut - 1].from - r->at) < M(130)){
    /* Towards its mouth, but only as far as the road reaches yet: it widens just before the mouth. */
    struct Step* near = lap_step(r->at + v * 10);
    side = fx_clamp(g_lap.cut[r->cut - 1].side, -CM(near->left - 150), CM(near->right - 150));
  } else {
    side = round_others(r, side, &speed);
    if (g_danger) side = round_dangers(r, side, &speed);
    if (!r->branch) side = lap_keep(r->at, side);
  }
  int drifts = c->slide || w->drifts > 25;
  int pull = (drifts ? HOLD_DRIFT : HOLD_ROAD) * scale / 300 * (r->slips ? 76 : 88 + w->clean / 8) / 100;
  /* Whoever takes it easier on the straights does so in the bends, too, or a track of nothing but bends would be another
   * race than one of straights. */
  if (r != g_racers) pull = pull * (256 + (r->quick - w->quick) * 5 / 2) / 256;
  speed = fx_min(speed, drive_most(c, PULL(pull)));
  steer(r, d, side);
  d->gas = c->v < speed ? 256 : 0;
  d->brake = c->v > speed + SPEED(4) ? 220 : 0;
  d->rush = d->shunt = 0;
  /* Overdrive where it is straight; on loose ground whatever there is. */
  int straight = r->branch || fx_abs(turns(r, 0, 132)) < DEGREES(24);
  if (c->bar > (c->rushing ? 0 : FIX_ONE / 2) && straight && c->v > SPEED(30) && !c->air) d->rush = 1;
  /* While something pushes us nobody comes past us with his overdrive: whoever is close behind lifts his foot, and
   * whoever is just before us does not begin with it. */
  struct Racer* us = g_racers;
  int to_us = (r->gone - us->gone) / 256;
  if (r != us && (us->car->rushing || us->push_beats > 0) && us->car->v > SPEED(45) && to_us < 20 && to_us > -45){
    d->rush = 0;
    if (to_us < 3 && c->v > us->car->v) d->gas = 0;
  }
  /* A trick at every edge that is worth one, by those who like that; over a gap everybody glides. */
  if (c->did & DID_JUMP && c->v > SPEED(40) && fx_random(&r->dice, 100) < w->drifts + 10) r->wants = 4;
  if (c->air > 9 && lap_step(r->at + v * 6)->ground == GROUND_NOTHING) d->drift = 1;
  /* Somebody rough throws whoever is beside him aside. */
  if (w->rough > 50 && (g_ticks + r->who * 7) % 32 == 0) for (int i = r->place - 2; i <= r->place; i += 2){
    if (i < 0 || i >= g_prix.many) continue;
    struct Racer* o = g_order[i];
    if (fx_abs(o->gone - r->gone) > 3 * 256 || o->safe || o->branch != r->branch || fx_abs(o->side - r->side) > CM(420)) continue;
    if (fx_random(&r->dice, 400) < w->rough) d->shunt = o->side > r->side ? 1 : -1;
  }
  item_think(r);
}
