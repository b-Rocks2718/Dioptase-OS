/* Deterministic headless simulation check for OVERDRIVE 2 (check.h).
 *
 * Sets up a fixed progression state for a single region, drives it for `beats`
 * ticks using drive_follow() plus a self-contained synthetic driver (drifting
 * in bends, overdrive, shunts to both sides, flashes, lane crosses, brief
 * braking and looking back), and folds every gameplay-significant scalar field
 * into one 32-bit FNV-1a checksum every 30 beats. No padding bytes, pointers,
 * picture buffers, sound state, or wall clock are ever read. A race of the Grand Prix
 * is checked in the same way (check_prix), with all twelve cars and what lies about. */
#include "check.h"
#include "game.h"
#include "rival.h"
#include "traffic.h"
#include "thing.h"
#include "radio.h"
#include "night.h"
#include "save.h"
#include "plat.h"
#include "gp.h"

/* Fold one 32-bit word into the running FNV-1a checksum. */
static void mix_u(unsigned* h, unsigned v){
  *h = (*h ^ v) * 16777619u;
}

/* Fold a road Spot without touching any struct padding. */
static void fold_spot(unsigned* h, struct Spot* s){
  mix_u(h, (unsigned)s->edge);
  mix_u(h, (unsigned)s->along);
  mix_u(h, (unsigned)s->across);
  mix_u(h, (unsigned)s->over);
  mix_u(h, (unsigned)s->yaw);
}

/* Fold a Car and the scalar fields of its current Lie (sample pointer is hashed
 * as its index into g_region.samples, never as a raw address). */
static void fold_car(unsigned* h, struct Car* c){
  struct Lie* l = &c->lie;
  fold_spot(h, &c->at);
  mix_u(h, (unsigned)c->course);
  mix_u(h, (unsigned)c->v);
  mix_u(h, (unsigned)c->climb);
  mix_u(h, (unsigned)c->wheel);
  mix_u(h, (unsigned)c->slide);
  mix_u(h, (unsigned)c->slip);
  mix_u(h, (unsigned)c->charge);
  mix_u(h, (unsigned)c->kick);
  mix_u(h, (unsigned)c->bar);
  mix_u(h, (unsigned)c->rushing);
  mix_u(h, (unsigned)c->shunt);
  mix_u(h, (unsigned)c->shunt_step);
  mix_u(h, (unsigned)c->shunt_wait);
  mix_u(h, (unsigned)c->stun);
  mix_u(h, (unsigned)c->push);
  mix_u(h, (unsigned)c->air);
  mix_u(h, (unsigned)c->fall);
  mix_u(h, (unsigned)c->grip);
  mix_u(h, (unsigned)c->magnets);
  mix_u(h, (unsigned)c->skirt);
  mix_u(h, (unsigned)c->wing);
  mix_u(h, (unsigned)c->glides);
  mix_u(h, (unsigned)c->planks);
  mix_u(h, (unsigned)c->old);
  mix_u(h, (unsigned)c->top);
  mix_u(h, (unsigned)c->valves);
  mix_u(h, (unsigned)c->did);
  mix_u(h, (unsigned)c->lean);
  mix_u(h, (unsigned)c->dive);
  mix_u(h, (unsigned)c->sink);
  mix_u(h, (unsigned)c->turned);
  mix_u(h, (unsigned)l->x);
  mix_u(h, (unsigned)l->y);
  mix_u(h, (unsigned)l->z);
  for (int k = 0; k < 3; ++k) mix_u(h, (unsigned)l->ahead[k]);
  for (int k = 0; k < 3; ++k) mix_u(h, (unsigned)l->right[k]);
  for (int k = 0; k < 3; ++k) mix_u(h, (unsigned)l->up[k]);
  mix_u(h, (unsigned)l->left_side);
  mix_u(h, (unsigned)l->right_side);
  mix_u(h, (unsigned)l->bend);
  mix_u(h, (unsigned)l->lift);
  int si = (l->sample && g_region.samples)
           ? (int)(((unsigned)l->sample - (unsigned)g_region.samples) / sizeof(struct Sample))
           : -1;
  mix_u(h, (unsigned)si);
}

/* Fold the player state (me) including our car and safe spot. */
static void fold_me(unsigned* h){
  fold_car(h, &me.car);
  mix_u(h, (unsigned)me.burning);
  mix_u(h, (unsigned)me.hurt);
  mix_u(h, (unsigned)me.dark);
  mix_u(h, (unsigned)me.still);
  mix_u(h, (unsigned)me.flash);
  mix_u(h, (unsigned)me.draught);
  mix_u(h, (unsigned)me.gear);
  mix_u(h, (unsigned)me.shifted);
  mix_u(h, (unsigned)me.shake);
  mix_u(h, (unsigned)me.back);
  mix_u(h, (unsigned)me.view);
  fold_spot(h, &me.safe);
  mix_u(h, (unsigned)me.thrown);
  mix_u(h, (unsigned)me.title);
  mix_u(h, (unsigned)me.found);
  mix_u(h, (unsigned)me.found_what);
  mix_u(h, (unsigned)me.scene);
  mix_u(h, (unsigned)me.old);
  mix_u(h, (unsigned)me.leave);
  mix_u(h, (unsigned)me.arrive);
  mix_u(h, (unsigned)me.gloom);
}

/* Fold the active rival state, including its car when present. */
static void fold_rival(unsigned* h){
  struct Rival* r = &g_rival;
  mix_u(h, (unsigned)r->who);
  if (!r->who) return;
  mix_u(h, (unsigned)r->phase);
  mix_u(h, (unsigned)r->beats);
  mix_u(h, (unsigned)r->seen);
  mix_u(h, (unsigned)r->most);
  mix_u(h, (unsigned)r->lamps);
  mix_u(h, (unsigned)r->hurt);
  fold_car(h, &r->car);
  mix_u(h, (unsigned)r->half);
  mix_u(h, (unsigned)r->across);
  mix_u(h, (unsigned)r->speed);
  mix_u(h, (unsigned)r->warn);
  mix_u(h, (unsigned)r->warned);
  mix_u(h, (unsigned)r->act);
  mix_u(h, (unsigned)r->act_beats);
  mix_u(h, (unsigned)r->rest);
  for (int i = 0; i < 8; ++i) mix_u(h, (unsigned)r->memory[i]);
  mix_u(h, (unsigned)r->gap);
  mix_u(h, (unsigned)r->aside);
  mix_u(h, (unsigned)r->away);
}

/* Fold all ordinary traffic slots. */
static void fold_others(unsigned* h){
  for (int i = 0; i < OTHERS; ++i){
    struct Other* o = &others[i];
    mix_u(h, (unsigned)o->there);
    mix_u(h, (unsigned)o->wait);
    if (!o->there) continue;
    fold_car(h, &o->car);
    mix_u(h, (unsigned)o->lane);
    mix_u(h, (unsigned)o->goal);
    mix_u(h, (unsigned)o->blink);
    mix_u(h, (unsigned)o->slow);
    mix_u(h, (unsigned)o->thanks);
    mix_u(h, (unsigned)o->angry);
    mix_u(h, (unsigned)o->passed);
    mix_u(h, (unsigned)o->lost);
  }
}

/* Fold persistent game state st field-by-field, avoiding any struct padding. */
static void fold_state(unsigned* h){
  mix_u(h, (unsigned)st.region);
  mix_u(h, (unsigned)st.station);
  mix_u(h, (unsigned)st.parts);
  mix_u(h, (unsigned)st.lamps);
  mix_u(h, (unsigned)st.valves);
  mix_u(h, (unsigned)st.cassettes);
  mix_u(h, (unsigned)st.postcards);
  mix_u(h, (unsigned)st.paints);
  mix_u(h, (unsigned)st.paint);
  mix_u(h, (unsigned)st.radio);
  mix_u(h, (unsigned)st.rivals);
  mix_u(h, (unsigned)st.films);
  mix_u(h, (unsigned)st.stage);
  mix_u(h, (unsigned)st.year);
  for (int i = 0; i < 12; ++i) mix_u(h, (unsigned)st.stretch[i]);
  mix_u(h, (unsigned)st.beats);
  mix_u(h, (unsigned)st.station_region);
  for (int i = 0; i < 16; ++i) mix_u(h, (unsigned)st.said[i]);
  for (int i = 0; i < 8; ++i) mix_u(h, (unsigned)(unsigned char)st.keys[i]);
  mix_u(h, (unsigned)st.year_done);
  mix_u(h, (unsigned)st.photos);
  mix_u(h, (unsigned)st.met);
  for (int i = 0; i < 8; ++i) mix_u(h, (unsigned)st.duels[i]);
  for (int i = 0; i < 5; ++i) mix_u(h, (unsigned)st.spare[i]);
  for (int i = 0; i < 2048; ++i) mix_u(h, (unsigned)st.thing[i]);
  for (int i = 0; i < 2048; ++i) mix_u(h, (unsigned)st.driven[i]);
}

/* Fold every gameplay-significant snapshot into h. */
static void fold_all(unsigned* h){
  mix_u(h, (unsigned)g_ticks);
  mix_u(h, g_seed);
  fold_me(h);
  fold_rival(h);
  fold_others(h);
  fold_state(h);
}

/* Deterministic xorshift32 local to check_run so the synthetic hands never touch g_seed. */
static unsigned hand_rand(unsigned* s){
  unsigned v = *s;
  v ^= v << 13;
  v ^= v >> 17;
  v ^= v << 5;
  *s = v;
  return v;
}

unsigned check_run(int region, int beats){
  static short gives[RIVALS] = {0, PART_SHUNT, PART_MAGNETS, 0, PART_SKIRT, PART_WING, PART_OLD_LAMPS, 0};
  if (region < 0 || region >= REGION_HOME || beats <= 0) return 0u;

  /* Fixed starting state: rivals before this region beaten, their parts, 6 lamps, 3 valves. */
  g_ticks = 0;
  g_beats = 0;
  g_seed = 0x13579BDFu + (unsigned)region * 0x9E3779B9u;
  save_new();
  st.rivals = 0;
  st.parts = 0;
  for (int i = 1; i <= region && i < RIVALS; ++i){
    st.rivals |= 1 << i;
    st.parts |= gives[i];
  }
  st.lamps = 6;
  st.valves = 3;
  st.station_region = region;
  fill_words((unsigned*)&me, 0, sizeof(struct Me) / 4);
  me.burning = (1 << st.lamps) - 1;
  me.gear = 1;
  fill_words((unsigned*)&g_rival, 0, sizeof(struct Rival) / 4);
  fill_words((unsigned*)others, 0, sizeof(others) / 4);
  g_station_ago = 1;
  g_old_ways = 1;
  g_keep = 0;
  radio_hush();
  radio_piece(0, 0);
  night_force(-1, 1);
  if (game_enter(region, 0)) return 0u;

  unsigned h = 2166136261u;
  unsigned rng = 0x2468ACE1u ^ ((unsigned)(region + 1) * 2654435761u);
  int lane_sign = 1;
  int lane_for = 150;
  int drift_for = 0;
  int rush_for = 0;
  int flash_for = 0;
  int brake_for = 0;
  int back_for = 0;
  int shunt_cd = 0;
  int shunt_dir = 1;

  for (int b = 0; b < beats; ++b){
    unsigned r1 = hand_rand(&rng);
    unsigned r2 = hand_rand(&rng);

    /* Alternate between our lane and the oncoming side of the road. */
    if (--lane_for <= 0){
      lane_sign = (r1 & 3u) == 0u ? -1 : 1;
      lane_for = 90 + (int)(r2 % 150u);
    }

    /* Occasional one-second brake check and one-second look behind. */
    if (brake_for > 0) brake_for -= 1;
    else if ((r1 & 511u) == 17u) brake_for = 60;

    if (back_for > 0) back_for -= 1;
    else if ((r2 & 511u) == 73u) back_for = 60;

    /* Occasional headlight flash (and old-lamps hold once won). */
    if (flash_for > 0) flash_for -= 1;
    else if ((r1 & 127u) == 31u) flash_for = 16 + (int)(r2 & 31u);

    /* Engage overdrive when bar is charged. */
    if (rush_for > 0) rush_for -= 1;
    else if (me.car.bar > FIX_ONE / 3 && (r2 & 31u) == 5u) rush_for = 85;

    /* Drift in bends when moving fast enough. */
    if (drift_for > 0) drift_for -= 1;
    else if (fx_abs(me.car.lie.bend) > 80 && me.car.v > SPEED(26)) drift_for = 42;

    /* Shunts to both sides when PART_SHUNT is equipped. */
    int shunt_press = 0;
    if (shunt_cd > 0) shunt_cd -= 1;
    else if ((st.parts & PART_SHUNT) && (r1 & 127u) == 91u){
      shunt_press = shunt_dir < 0 ? IN_SHUNT_L : IN_SHUNT_R;
      shunt_dir = -shunt_dir;
      shunt_cd = 75;
    }

    int left_lim = -(me.car.lie.left_side - CM(130));
    int right_lim = me.car.lie.right_side - CM(130);
    int across = fx_clamp(lane_sign * CM(230), left_lim, right_lim);
    int speed = fx_min(CRUISE, drive_most(&me.car, PULL(34)));

    struct Drive d;
    drive_follow(&me.car, &d, across, speed);

    struct Input in;
    in.held = 0;
    in.pressed = shunt_press;
    in.turn = d.steer ? d.steer : 1;
    if (brake_for > 0){
      in.held |= IN_BRAKE;
    } else {
      if (d.gas) in.held |= IN_GAS;
      if (d.brake) in.held |= IN_BRAKE;
    }
    if (drift_for > 0) in.held |= IN_DRIFT;
    if (rush_for > 0) in.held |= IN_RUSH;
    if (flash_for > 0) in.held |= IN_FLASH;
    if (back_for > 0) in.held |= IN_BACK;

    game_beat(&in);

    if ((b + 1) % 30 == 0 || b + 1 == beats) fold_all(&h);
  }

  return h ? h : 1u;
}

/* Fold a race: every car with what it holds and what happens to it, and everything that lies on the road. */
static void fold_prix(unsigned* h){
  mix_u(h, (unsigned)g_prix.phase);
  mix_u(h, (unsigned)g_prix.beats);
  mix_u(h, (unsigned)g_prix.time);
  mix_u(h, (unsigned)g_prix.home);
  mix_u(h, (unsigned)g_prix.many);
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    fold_car(h, r->car);
    mix_u(h, (unsigned)g_order[i]->no);
    mix_u(h, (unsigned)r->who);
    mix_u(h, (unsigned)r->at);
    mix_u(h, (unsigned)r->side);
    mix_u(h, (unsigned)r->branch);
    mix_u(h, (unsigned)r->gone);
    mix_u(h, (unsigned)r->laps);
    mix_u(h, (unsigned)r->done);
    mix_u(h, (unsigned)r->lap_best);
    mix_u(h, (unsigned)r->bulbs);
    mix_u(h, (unsigned)r->item);
    mix_u(h, (unsigned)r->many);
    mix_u(h, (unsigned)r->spare);
    mix_u(h, (unsigned)r->rattles);
    mix_u(h, (unsigned)r->push);
    mix_u(h, (unsigned)r->push_beats);
    mix_u(h, (unsigned)r->hit);
    mix_u(h, (unsigned)r->safe);
    mix_u(h, (unsigned)r->light);
    mix_u(h, (unsigned)r->bus);
    mix_u(h, (unsigned)r->dark);
    mix_u(h, (unsigned)r->towed);
    mix_u(h, (unsigned)r->fetched);
    mix_u(h, (unsigned)r->trick);
    mix_u(h, (unsigned)r->draught);
    mix_u(h, (unsigned)r->cut);
    mix_u(h, (unsigned)r->lane);
    mix_u(h, (unsigned)r->slips);
    mix_u(h, (unsigned)r->quick);
    mix_u(h, r->dice);
  }
  mix_u(h, (unsigned)g_lyings);
  for (int i = 0; i < g_lyings; ++i){
    struct Lying* l = &g_lying[i];
    mix_u(h, (unsigned)l->kind);
    if (!l->kind) continue;
    mix_u(h, (unsigned)l->at);
    mix_u(h, (unsigned)l->side);
    mix_u(h, (unsigned)l->gone);
    mix_u(h, (unsigned)l->life);
    mix_u(h, (unsigned)l->to);
  }
  mix_u(h, (unsigned)g_danger);
  for (int i = 0; i < g_danger; ++i){
    mix_u(h, (unsigned)g_dangers[i].at);
    mix_u(h, (unsigned)g_dangers[i].side);
  }
}

/* The hands are those of a driver of the race itself, put into keys: so the race sees somebody who drifts, leaps, plays
 * what he finds and now and then jumps aside. */
static void prix_hands(struct Input* in, unsigned* rng, int b){
  struct Racer* us = &g_racers[0];
  struct Drive d;
  unsigned r = hand_rand(rng);
  in->held = in->pressed = in->turn = 0;
  if (g_prix.phase == GP_COUNT && g_prix.beats > COUNT_LONG - 40) in->held = IN_GAS;
  if (g_prix.phase < GP_RACE) return;
  d.steer = d.gas = d.brake = d.drift = d.rush = d.shunt = 0;
  int item = us->item;
  us->item = 0;                      /* our own fingers play it, below */
  driver_drive(us, &d);
  us->item = item;
  in->turn = d.steer ? d.steer : 1;
  if (d.gas) in->held |= IN_GAS;
  if (d.brake) in->held |= IN_BRAKE;
  if (d.drift) in->held |= IN_DRIFT;
  if (d.rush) in->held |= IN_RUSH;
  if ((r & 255u) == 77u) in->pressed |= r & 256u ? IN_SHUNT_L : IN_SHUNT_R;
  if (b % 97 == 0) in->pressed |= IN_FLASH;
  if (b % 97 < 20) in->held |= IN_FLASH;
}

unsigned check_prix(int track, int beats){
  if (track < 0 || track >= TRACKS || beats <= 0) return 0u;
  g_ticks = 0;
  g_beats = 0;
  g_seed = 0x13579BDFu + (unsigned)(track + 101) * 0x9E3779B9u;
  save_new();
  fill_words((unsigned*)&me, 0, sizeof(struct Me) / 4);
  fill_words((unsigned*)&g_rival, 0, sizeof(struct Rival) / 4);
  fill_words((unsigned*)others, 0, sizeof(others) / 4);
  g_old_ways = 1;
  g_keep = 0;
  if (gp_start(track, 1, 10, 0, 0)) return 0u;
  unsigned h = 2166136261u;
  unsigned rng = 0x2468ACE1u ^ ((unsigned)(track + 101) * 2654435761u);
  for (int b = 0; b < beats; ++b){
    struct Input in;
    prix_hands(&in, &rng, b);
    game_beat(&in);
    if ((b + 1) % 30 == 0 || b + 1 == beats){
      mix_u(&h, (unsigned)g_ticks);
      mix_u(&h, g_seed);
      fold_me(&h);
      fold_prix(&h);
    }
  }
  gp_stop();
  return h ? h : 1u;
}
