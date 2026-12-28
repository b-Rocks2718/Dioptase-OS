/* How a car drives (car.h). Numbers first, so that they can be tuned in one place. */
#include "car.h"

#define GRIP PULL(31)                /* how hard it can be pushed sideways: 60 m/s round 116 m */
#define GRIP_DRIFT PULL(50)          /* while drifting: 72 m */
#define TURN_MOST 420                /* angle a tick at walking pace */
#define BRAKES PULL(30)
#define DRIFT_LEAST SPEED(20)
#define SLIP_LEAST DEGREES(9)
#define SLIP_MOST DEGREES(36)
#define SHUNT_TICKS 13
#define SHUNT_WIDE CM(370)
#define SHUNT_REST 42
#define ASSIST 90                    /* of 256: how much of a bend the car takes by itself */
#define FALLS 70                     /* ticks until somebody who went over the edge is fetched */

short g_stage[STAGES] = {32, 80, 150};
static int kicks[4] = {0, SPEED(8), SPEED(14), SPEED(21)};
static int fills[4] = {0, 7000, 15000, 26000};

/* By ground: how much grip is left (of 256), and what it takes from the speed (1/65536 a tick). */
static short grips[14] = {0, 256, 224, 250, 220, 170, 130, 215, 150, 95, 256, 150, 215, 160};
static short drags[14] = {0, 0, 0, 0, 60, 260, 620, 0, 120, 0, 0, 120, 0, 420};

int car_stage(struct Car* c){
  int n = 0;
  while (n < STAGES && c->charge >= g_stage[n]) ++n;
  return n;
}

void car_place(struct Car* c, int edge, int along, int across, int back){
  c->at.edge = edge;
  c->at.along = along;
  c->at.across = across;
  c->at.over = 0;
  c->at.yaw = back ? ANGLE_HALF : 0;
  c->course = c->at.yaw;
  c->v = c->climb = c->wheel = c->slide = c->slip = c->charge = c->kick = c->rushing = 0;
  c->shunt = c->shunt_step = c->shunt_wait = c->stun = c->push = c->glides = c->air = c->fall = c->did = 0;
  c->lean = c->dive = c->sink = c->turned = 0;
  if (!c->grip) c->grip = 256;
  if (!c->top) c->top = CRUISE;
  road_lie(&c->lie, &c->at);
}

/* The new speed: engine, brakes, wind, ground, slope. */
static int speed_after(struct Car* c, struct Drive* d, int ground, int uphill){
  int v = c->v;
  int top = c->top + c->kick;
  if (c->rushing) top = fx_max(top, c->fastest ? c->fastest : RUSH);
  if (!c->air){
    if (d->gas && v < top) v += FXMUL(top - v, c->rushing ? 640 : 380) + PULL(2) * d->gas / 256;
    else if (d->gas) v -= FXMUL(v - top, 900);
    else v -= FXMUL(v, 130) + PULL(1);
    if (d->brake) v -= BRAKES / 256 * d->brake * grips[ground] / 256;
    v -= FXMUL(v, c->hold ? drags[ground] / 2 : drags[ground]);
    v -= BYDIR(GRAVITY, uphill);
  } else v -= BYDIR(GRAVITY, uphill);
  if (v < 0) v = d->brake && !d->gas ? fx_max(v, -SPEED(9)) : 0;
  return v;
}

/* Begin, hold and end a drift. Returns how fast the course turns, angle a tick. */
static int drift_turn(struct Car* c, struct Drive* d, int hold){
  int side = c->wheel > 90 ? 1 : c->wheel < -90 ? -1 : 0;
  if (c->hold){
    /* In the Grand Prix the key that is held counts, not where the wheel still is on its way from the last bend; and as long
     * as the tail has hardly come round, a drift to the wrong side turns over with it. */
    int key = d->steer > 90 ? 1 : d->steer < -90 ? -1 : 0;
    if (key) side = key;
    if (c->slide && key && key != c->slide && !c->charge){
      c->slide = key;
      c->slip = 0;
    }
  }
  if (!c->slide){
    if (d->drift && side && c->v > DRIFT_LEAST && !c->air && !c->stun){
      c->slide = side;
      c->charge = 0;
      c->did |= DID_DRIFT;
    } else return 0;
  }
  if (!d->drift || c->v < SPEED(16) || c->stun){
    /* Let go: straight ahead where the nose points, with a push. */
    int stage = d->drift || c->stun ? 0 : car_stage(c);
    if (stage){
      c->kick = fx_max(c->kick, kicks[stage]);
      c->v += kicks[stage] * 2 / 3;
      c->bar = fx_min(c->bar + fills[stage], FIX_ONE);
      c->did |= DID_KICK;
    }
    c->course = (c->course + c->slip / 2) & ANGLE_MASK;
    c->slide = 0;
    c->charge = 0;
    return 0;
  }
  int into = c->wheel * c->slide;    /* -256 against it .. 256 into it */
  int want = c->slide * (SLIP_LEAST + (SLIP_MOST - SLIP_LEAST) * (into + 256) / 512);
  c->slip = fx_toward(c->slip, want, DEGREES(2));
  int before = car_stage(c);
  if (!c->air && fx_abs(c->slip) > DEGREES(13)) c->charge += 1 + (fx_abs(c->slip) > DEGREES(26));
  if (car_stage(c) > before) c->did |= DID_STAGE;
  /* In the Grand Prix a drift really goes round the bend. The night's cars have always been driven with a quotient that
   * is 0 at speed: there a drift only turns when one lets go, and all its bends and times were made with that. */
  if (c->hold) return c->slide * (hold * (150 + into * 130 / 256) / 256);
  return c->slide * (hold / 256 * (150 + into * 130 / 256));
}

/* Across a slant the tyres hold up to a point, on ice hardly at all; beyond it the course turns downhill.
 * Returns how much in this tick, as an angle. Magnets on steel hold at any slant. */
static int slides_down(struct Car* c, int ground){
  int slant = c->lie.right[2];
  int beyond = fx_abs(slant) - (5600 * grips[ground] >> 8);
  if (beyond <= 0 || (ground == GROUND_STEEL && c->magnets)) return 0;
  int turn = fx_muldiv(BYDIR(GRAVITY, beyond), 10430, fx_max(fx_abs(c->v), SPEED(9)));
  return (slant < 0) != (fx_cos(c->course) < 0) ? turn : -turn;
}

/* What the walls, rails and edges of the road do. */
static void sides(struct Car* c){
  if (g_region.edges[c->at.edge].flags & EDGE_PIPE) return;    /* round and round */
  int right = c->at.across > 0;
  int limit = (right ? c->lie.right_side : c->lie.left_side) - CAR_HALF;
  int beyond = fx_abs(c->at.across) - limit;
  if (beyond <= 0) return;
  int kind = right ? c->lie.sample->side_right : c->lie.sample->side_left;
  if (kind == SIDE_DROP || kind == SIDE_WATER){
    if (beyond > CAR_HALF && fx_abs(c->v) < SPEED(21) && !c->shunt && fx_abs(c->push) < CM(5) && !c->fall && !c->air){
      /* Somebody turns round: the wheels stop at the edge, as at a kerb. */
      c->at.across = right ? limit + CAR_HALF : -(limit + CAR_HALF);
      c->v -= FXMUL(c->v, 2600);
      return;
    }
    if (beyond < CAR_HALF * 2) return;
    if (!c->fall) c->did |= DID_FALL;
    c->fall = fx_max(c->fall, 1);
    return;
  }
  if (kind == SIDE_SOFT && beyond < M(4)){
    /* A verge slows one down. Beside a road on the water nobody sees one, and whoever is slow there sinks:
     * the current only carries one back. */
    if (c->lie.sample->ground == GROUND_WATER) c->at.across -= (right ? beyond : -beyond) / 10;
    else c->v -= FXMUL(c->v, 700);
    return;
  }
  if (c->at.over > CM(150)) return;  /* over the rail */
  c->at.across = right ? limit : -limit;
  if (fx_abs(c->v) < SPEED(17) && fx_abs(c->wheel) > 80 && !c->shunt && !c->push){
    /* Slowly, with the wheel over: somebody turns round. The flank rubs along the rail, the nose goes on. */
    c->v -= FXMUL(c->v, 2600);
    return;
  }
  if (c->shunt || fx_abs(c->push) > CM(9)){
    c->did |= DID_SLAM;
    c->shunt = 0;
    c->push = -c->push / 3;
  }
  /* How steeply it goes into the wall: 0 along it, a quarter straight on. */
  int along = fx_cos(c->course) >= 0;
  int into = fx_turn(along ? 0 : ANGLE_HALF, c->course);
  if (!along) into = -into;
  if (!right) into = -into;
  if (into <= 0) return;
  int back = into / 5 + DEGREES(1);
  int turn = right == along ? -(into + back) : into + back;
  c->course = (c->course + turn) & ANGLE_MASK;
  c->at.yaw = (c->at.yaw + turn) & ANGLE_MASK;
  c->v -= BYDIR(c->v, fx_sin(into)) * 3 / 4 + FXMUL(c->v, 500);
  c->shunt = 0;
  if (into > DEGREES(24) && c->v > SPEED(16)){
    c->did |= DID_HIT;
    c->slide = c->charge = 0;
  } else c->did |= DID_SCRAPE;
}

void car_tick(struct Car* c, struct Drive* d){
  struct Lie* lie = &c->lie;
  int ground = c->lie.sample->ground;
  if (c->floats && ground != GROUND_NOTHING) ground = GROUND_ASPHALT;
  int hold = GRIP * grips[ground] / 256 * c->grip / 256;
  if (c->fall){
    /* Off the road: on in the same direction and down. */
    c->fall += 1;
    c->climb -= GRAVITY;
    c->at.over += c->climb;
    c->at.along += BYDIR(c->v, fx_cos(c->course));
    c->at.across += BYDIR(c->v, fx_sin(c->course));
    road_cross(&c->at);
    road_lie(lie, &c->at);
    return;
  }
  /* The wheel goes where the hands want it, back to the middle a little faster. */
  int want = c->stun ? 0 : d->steer;
  c->wheel = fx_toward(c->wheel, want, (want ^ c->wheel) < 0 || !want ? 40 : 26);
  /* Overdrive. */
  if (d->rush && c->bar > (c->rushing ? 0 : RUSH_LEAST) && d->gas){
    c->rushing += 1;
    c->bar = fx_max(c->bar - 300 * (14 - c->valves) / 14, 0);
  } else c->rushing = 0;
  if (c->kick) c->kick = fx_max(c->kick - SPEED(21) / 80, 0);

  int uphill = (lie->ahead[2] * fx_cos(c->course) + lie->right[2] * fx_sin(c->course)) >> 14;
  c->v = speed_after(c, d, ground, uphill);
  /* Whoever goes on steering away from the road, slowly, wants to turn round: not faster than that is done. */
  int off = fx_turn(fx_cos(c->course) >= 0 ? 0 : ANGLE_HALF, c->course);
  if (c->v > SPEED(10) && c->v < SPEED(24) && fx_abs(off) > DEGREES(18) && (off > 0) == (c->wheel > 0) && fx_abs(c->wheel) > 150 && !c->slide && !c->air && !c->stun)
    c->v = fx_max(c->v - PULL(26), SPEED(10));
  int fast = fx_max(fx_abs(c->v), SPEED(4));

  /* Which way it goes. */
  int turn = 0;
  if (!c->air){
    int most = fx_min(fx_muldiv(c->slide ? GRIP_DRIFT * grips[ground] / 256 * (c->hold ? c->hold : 256) / 256 : hold, 10430, fast), TURN_MOST);
    turn = drift_turn(c, d, most);
    if (!c->slide){
      turn = most * c->wheel / 256;
      if (c->v < 0) turn = -turn;
      c->slip = fx_toward(c->slip, c->wheel * 3, 200);
    }
    if (c->stun){
      c->stun -= 1;
      turn = 0;
    }
  } else {
    c->slip = fx_toward(c->slip, 0, 60);
    turn = c->wheel / 4;
  }
  if (!c->air) turn += slides_down(c, ground);
  int cosine = fx_cos(c->course);
  int sine = fx_sin(c->course);
  /* The road turns under it. While it rolls it takes a part of the bend by itself, and what is
   * left of an angle to the road goes away slowly when nobody steers. */
  int metres = FXMUL(BYDIR(c->v, cosine), FIX_ONE + (fx_mul(c->at.across, lie->bend << 2)));
  int bent = FXMUL(metres, lie->bend * 41722 / 256) >> 8;
  if (!c->air) bent = bent * (256 - (c->slide ? 40 : ASSIST)) / 256;
  c->course = (c->course + turn - bent) & ANGLE_MASK;
  if (!c->air && !c->slide && !c->wheel && !c->stun){
    off = fx_turn(cosine >= 0 ? 0 : ANGLE_HALF, c->course);
    if (fx_abs(off) < DEGREES(25)) c->course = (c->course - off / 24) & ANGLE_MASK;
  }
  c->at.yaw = (c->course + c->slip) & ANGLE_MASK;

  /* Forward and aside. */
  c->at.along += metres;
  c->at.across += BYDIR(c->v, sine);
  if (c->shunt_wait) c->shunt_wait -= 1;
  if (d->shunt && !c->shunt_wait && !c->air && !c->stun){
    c->shunt = d->shunt > 0 ? SHUNT_TICKS : -SHUNT_TICKS;
    c->shunt_wait = SHUNT_REST;
    c->did |= DID_SHUNT;
  }
  if (c->shunt){
    int way = c->shunt > 0 ? 1 : -1;
    if (cosine < 0) way = -way;
    c->at.across += way * (c->shunt_step ? c->shunt_step : SHUNT_WIDE / SHUNT_TICKS);
    c->shunt += c->shunt > 0 ? -1 : 1;
    if (!c->shunt) c->shunt_step = 0;
  }
  if (c->push){
    c->at.across += c->push;
    c->push = c->push * 27 / 32;
    if (fx_abs(c->push) < CM(1)) c->push = 0;
  }
  g_old_ways = c->old;
  int crossed = road_cross(&c->at);
  g_old_ways = 1;
  if (crossed > 0){
    if ((c->at.yaw - c->slip - c->course + ANGLE_QUARTER) & ANGLE_HALF) c->push = -c->push;
    int now = (c->at.yaw - c->slip) & ANGLE_MASK;
    c->course = now;
    c->did |= DID_CROSS;
  } else if (crossed < 0){
    c->did |= DID_END;
    c->v = 0;
  }
  road_lie(lie, &c->at);
  sides(c);
  road_lie(lie, &c->at);

  /* Up and down: pressed on by gravity, by a hollow, by magnets; a crest throws it off. */
  ground = lie->sample->ground;
  int press = BYDIR(GRAVITY, lie->up[2]) + fx_mul(fx_mul(c->v, c->v), lie->lift << 2);
  if (ground == GROUND_STEEL && c->magnets && c->at.over < M(1)) press += GRAVITY * 4;
  /* In a pipe one slides down its wall, one does not drop from its roof. */
  if (lie->sample->curl > 0 && !c->air) press = fx_max(press, GRAVITY / 4);
  int there = !(g_region.edges[c->at.edge].flags & EDGE_OLD) || c->old;
  int carries = there && (ground != GROUND_NOTHING || c->planks) && (ground != GROUND_WATER || (c->skirt && c->v > SPEED(38)));
  if (c->planks) press = fx_max(press, 0);
  if (c->air || press < -PULL(1) || !carries){
    if (!c->air) c->did |= DID_JUMP;
    c->air += 1;
    if (c->wing && d->drift && c->air > 6){
      /* Unfolded it hardly sinks: a metre a second. */
      c->glides += 1;
      if (c->climb < 0) press = press / 5 + c->climb / 15;
    } else c->glides = 0;
    c->climb -= press;
    c->at.over += c->climb;
    if (c->at.over <= 0 && carries && c->at.over > -CM(150)){
      c->sink = fx_max(-c->climb * 2, -CM(16));
      c->at.over = 0;
      if (c->air > 8) c->did |= DID_LAND;
      c->air = c->glides = 0;
      c->climb = 0;
    } else if (c->at.over < -M(2)){
      if (!c->fall) c->did |= DID_FALL;
      c->fall = 1;
    }
  }

  /* What one sees of it. */
  c->lean = fx_toward(c->lean, c->slide ? c->slide * DEGREES(-5) : c->wheel * fx_min(c->v, FIX_ONE) / 65536 * -3, 60);
  c->dive = fx_toward(c->dive, d->brake ? DEGREES(3) : d->gas && c->v < SPEED(40) ? DEGREES(-2) : 0, 50);
  c->sink = c->sink * 7 / 8;
  c->turned = c->slide ? -c->slip * 2 / 3 : c->wheel * 16;
}

void car_axes(struct Car* c, int* ahead, int* right, int* up){
  int a[3];
  int r[3];
  lie_axes(&c->lie, c->at.yaw, a, r);
  int cs = fx_cos(c->dive), sn = fx_sin(c->dive);
  int cl = fx_cos(c->lean), sl = fx_sin(c->lean);
  for (int k = 0; k < 3; ++k){
    int u = c->lie.up[k];
    ahead[k] = (a[k] * cs - u * sn) >> 14;
    int v = (u * cs + a[k] * sn) >> 14;
    right[k] = (r[k] * cl - v * sl) >> 14;
    up[k] = (v * cl + r[k] * sl) >> 14;
  }
}

void drive_follow(struct Car* c, struct Drive* d, int across, int speed){
  int back = fx_cos(c->course) < 0;
  /* Aim at a point so far ahead as one goes in half a second; the road's bend until there is
   * added to the wheel. */
  int reach = fx_max(c->v * 30, M(8));
  int off = fx_turn(back ? ANGLE_HALF : 0, c->course);
  int want = fx_atan2(back ? c->at.across - across : across - c->at.across, reach);
  want = fx_turn(0, want);
  int need = fx_turn(off, want);
  int bend = back ? -c->lie.bend : c->lie.bend;
  int hold = fx_muldiv(GRIP, 10430, fx_max(c->v, SPEED(4)));
  int road = FXMUL(c->v, bend * 41722 / 256) >> 8;       /* angle a tick that the road turns */
  int turn = need / 14 + road * (256 - ASSIST) / 256;
  d->steer = fx_clamp(turn * 256 / fx_max(fx_min(hold, TURN_MOST), 1), -256, 256);
  d->gas = c->v < speed ? 256 : 0;
  d->brake = c->v > speed + SPEED(5) ? 200 : 0;
  d->drift = d->rush = d->shunt = 0;
}

int drive_most(struct Car* c, int pull){
  static short ahead[7] = {4, 14, 28, 46, 70, 100, 145};
  struct Spot s = c->at;
  int back = fx_cos(c->course) < 0;
  int most = SPEED(110);
  int gone = 0;
  int a = pull / 18;                 /* PULL(1) is 18: metres a second in a second */
  for (int i = 0; i < 7; ++i){
    s.along += back ? -M(ahead[i] - gone) : M(ahead[i] - gone);
    gone = ahead[i];
    if (road_cross(&s) < 0) break;
    back = fx_cos(s.yaw) < 0;
    struct Edge* e = &g_region.edges[s.edge];
    struct Sample* at = &g_region.samples[e->first + fx_clamp(s.along / M(SAMPLE_M), 0, e->count - 1)];
    int bend = fx_max(fx_abs(at->bend), 40);
    /* v v = a r there, and what can be braked away until then: v v = v0 v0 + 2 b s. */
    int square = a * 16384 / bend + 2 * 24 * ahead[i];
    most = fx_min(most, SPEED((int)fx_isqrt((unsigned)square)));
  }
  return most;
}
