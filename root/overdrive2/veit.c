/* Veit (rival.h): the alpine rally postman on THE PASS.
 *
 * Not a boxing match — a hunt in snow. Veit runs ahead and never hits first:
 *   - Keeps ahead briskly whenever nobody pressures him.
 *   - Shows each of the three old mule shortcuts by his blinker.
 *   - Flashes brake lights twice, then kicks up a blinding snow cloud (r_pass.c
 *     slams dark night haze down to 18 m while we sit in his wake).
 *   - Flashes hazard lights, then drops a postal crate (FIG_CRATE) onto the road.
 *   - Slows on the outer side of hairpins and bends to change gear, with a flame from the
 *     exhaust at every pop of the engine: any blow there puts him into the snowbank and costs
 *     him a lamp. (No blinker: with everybody else that means that he will come over.)
 *   - Taking a mule shortcut ahead of him and meeting him at its exit also
 *     startles him into the snowbank and costs a lamp.
 *   - In Stage 3 he switches his lamp off (2-second glowing snow tracks while Lou
 *     reads the road), and his last lamps can ONLY be won by a shunt in a bend
 *     or an ambush at the exit of a mule shortcut. */
#include "rival.h"
#include "radio.h"
#include "figures.h"
#include "figure_format.h"

#define RUNS 0
#define WARNS_SNOW 1
#define THROWS_SNOW 2
#define WARNS_PARCEL 3
#define GEAR_SHIFT 4
#define SHAKEN 5

#define TRACK_LEN 30                 /* 30 samples * 4 beats = 120 beats (2.0 s) */
#define PARCEL_MAX 4
#define POP_EVERY 17                 /* beats between two pops of the engine */

/* A postal crate dropped by Veit onto the road. */
struct Parcel {
  int active;
  int edge;
  int along;
  int across;
  int life;
  int tipped;
};

/* One recorded rear-wheel sample for Veit's 2-second snow track ribbon. */
struct TrackPt {
  int valid;
  int beat;
  int lx;
  int ly;
  int lz;
  int rx;
  int ry;
  int rz;
};

static struct Parcel parcels[PARCEL_MAX];
static struct TrackPt track[TRACK_LEN];
static int track_head;
static int track_region_beat;

/* Cached edge indices for the three mule shortcuts and their feed edges. */
static int edges_ready;
static int e_hp1;
static int e_hp3;
static int e_hp5;
static int e_mule[3];
static int me_mule_cd;               /* beats since our car was inside a mule shortcut */
static int last_stage;
static int horn_beats;               /* countdown for Veit's 3-note postman horn */
static int trick_cycle;
static int waits_bend;               /* beats left in which he does nothing but look for a bend to change gear in */
static int shunted_cd;               /* beats since player shunted Veit */

static short rests[3] = {112, 94, 76};
static short flees[3] = {120, 105, 90};
static short shifts[3] = {144, 104, 80};     /* beats that a change of gear takes: he gets better at it, */
static short crawls[3] = {17, 20, 23};       /* and does not lose as much speed, m/s */

/* Switch Veit's duel state and reset its beat counter. */
static void to(struct Rival* r, int act){
  r->act = act;
  r->act_beats = 0;
}

/* Resolve Pass edge indices by name on first beat of a region/duel. */
static void resolve_edges(void){
  if (edges_ready) return;
  e_hp1 = region_edge("Pass.1");
  e_hp3 = region_edge("Pass.3");
  e_hp5 = region_edge("Pass.5");
  e_mule[0] = region_edge("Mule_1");
  e_mule[1] = region_edge("Mule_2");
  e_mule[2] = region_edge("Mule_3");
  edges_ready = 1;
}

/* Clear dropped parcels and track history when a duel begins or resets. */
static void clear_props(void){
  for (int i = 0; i < PARCEL_MAX; ++i) parcels[i].active = 0;
  for (int i = 0; i < TRACK_LEN; ++i) track[i].valid = 0;
  track_head = 0;
  me_mule_cd = 0;
  last_stage = 0;
  horn_beats = 33;
  trick_cycle = 0;
  waits_bend = 0;
  shunted_cd = 0;
}

/* Play Veit's cheerful three-note rally postman horn when queued. */
static void horn_beat(void){
  if (horn_beats <= 0) return;
  if (horn_beats == 33 || horn_beats == 22 || horn_beats == 11){
    audio_effect(SFX_HORN_RALLY, 225);
  }
  horn_beats -= 1;
}

/* Drop a postal crate on the road directly behind Veit's boot. */
static void drop_parcel(struct Rival* r){
  int slot = 0;
  for (int i = 0; i < PARCEL_MAX; ++i){
    if (!parcels[i].active){ slot = i; break; }
    if (parcels[i].life < parcels[slot].life) slot = i;
  }
  struct Car* c = &r->car;
  int back = fx_cos(c->course) < 0;
  parcels[slot].active = 1;
  parcels[slot].edge = c->at.edge;
  parcels[slot].along = c->at.along + (back ? M(3) : -M(3));
  parcels[slot].across = c->at.across;
  parcels[slot].life = 60 * 14;
  parcels[slot].tipped = 0;
  audio_effect(SFX_HIT_LIGHT, 200);
}

/* Tick active postal parcels and test collision against our car. */
static void parcels_beat(void){
  struct Car* c = &me.car;
  for (int i = 0; i < PARCEL_MAX; ++i){
    if (!parcels[i].active) continue;
    if (--parcels[i].life <= 0){
      parcels[i].active = 0;
      continue;
    }
    if (parcels[i].tipped || parcels[i].edge != c->at.edge) continue;
    if (fx_abs(c->at.along - parcels[i].along) < M(2) + CAR_LONG &&
        fx_abs(c->at.across - parcels[i].across) < CM(135) &&
        c->at.over < CM(130)){
      parcels[i].tipped = 1;
      parcels[i].life = fx_min(parcels[i].life, 90);
      audio_effect(SFX_WOOD_BREAK, 235);
      me.shake = 10;
      c->v = c->v * 3 / 4;
      if (c->v > SPEED(18)) me_hurt();
    }
  }
}

/* Record Veit's rear-wheel world coordinates every 4 beats for 2-second snow tracks. */
static void track_record(struct Rival* r){
  if (g_beats - track_region_beat < 4) return;
  track_region_beat = g_beats;
  struct Car* c = &r->car;
  if (c->air){
    track[track_head].valid = 0;
    track_head = (track_head + 1) % TRACK_LEN;
    return;
  }
  int a[3];
  int rt[3];
  int u[3];
  car_axes(c, a, rt, u);
  int bx = c->lie.x - BYDIR(CM(120), a[0]);
  int by = c->lie.y - BYDIR(CM(120), a[1]);
  int bz = c->lie.z - BYDIR(CM(120), a[2]) + CM(12);
  int half_w = CM(68);
  struct TrackPt* pt = &track[track_head];
  pt->valid = 1;
  pt->beat = g_beats;
  pt->lx = bx - BYDIR(half_w, rt[0]);
  pt->ly = by - BYDIR(half_w, rt[1]);
  pt->lz = bz - BYDIR(half_w, rt[2]);
  pt->rx = bx + BYDIR(half_w, rt[0]);
  pt->ry = by + BYDIR(half_w, rt[1]);
  pt->rz = bz + BYDIR(half_w, rt[2]);
  track_head = (track_head + 1) % TRACK_LEN;
}

/* Return WARN_LEFT or WARN_RIGHT when Veit is approaching a mule shortcut turn-off. */
static int shortcut_blinker(struct Rival* r){
  struct Car* c = &r->car;
  int back = fx_cos(c->course) < 0;
  if (back) return WARN_NONE;
  int left = edge_length(c->at.edge) - c->at.along;
  if (left > M(175)) return WARN_NONE;
  if (c->at.edge == e_hp1 || c->at.edge == e_hp5) return WARN_LEFT;
  if (c->at.edge == e_hp3) return WARN_RIGHT;
  return WARN_NONE;
}

/* Check whether `edge` is one of the three old mule shortcuts. */
static int is_mule(int edge){
  return edge >= 0 && (edge == e_mule[0] || edge == e_mule[1] || edge == e_mule[2]);
}

/* Check if Veit was shunted into a soft alpine snowbank (which car.c softens
 * without setting DID_SLAM) and award a lamp loss when he banks out. */
static int check_snowbank(struct Rival* r){
  struct Car* c = &r->car;
  int lim = (c->at.across > 0 ? c->lie.right_side : c->lie.left_side) - CAR_HALF;
  int over = fx_abs(c->at.across) - lim;
  int pushed = shunted_cd > 0 || fx_abs(c->push) > CM(7) || c->shunt;
  if (over > CM(18) && pushed){
    /* Stage 3 requires a hairpin/bend shunt (never a straight-road rub). */
    if (rival_stage() >= 2 && fx_abs(c->lie.bend) < 120 && r->act != GEAR_SHIFT) return 0;
    c->stun = 44;
    c->v = c->v * 2 / 3;
    shunted_cd = 0;
    audio_effect(SFX_HIT, 225);
    return rival_lose();
  }
  return 0;
}

/* Advance Veit one 60 Hz beat during the Pass snow hunt. */
void veit_beat(struct Rival* r){
  resolve_edges();
  if (r->beats <= 2){
    edges_ready = 0;
    resolve_edges();
    clear_props();
    r->memory[7] = 0;
  }

  int stage = rival_stage();
  if (stage > last_stage){
    last_stage = stage;
    horn_beats = 33;
    if (stage == 2) radio_tell("veit_dark");
  }
  horn_beat();
  parcels_beat();
  track_record(r);

  /* We have run into him while he changed gear, perhaps in the last beat of it. */
  if (r->struck){
    r->struck = 0;
    rival_swing(r->memory[1]);
    if (rival_lose()) return;
  }

  /* Detect player shunts aimed at Veit while beside him. */
  if (shunted_cd > 0) shunted_cd -= 1;
  if (me.car.shunt && rival_beside() && fx_abs(r->aside) < M(4)){
    shunted_cd = 45;
  }

  /* Track whether our car took a mule shortcut so ambushing Veit at its exit counts. */
  if (is_mule(me.car.at.edge)){
    me_mule_cd = 260;
  } else if (me_mule_cd > 0){
    me_mule_cd -= 1;
    if (r->gap != ROAD_FAR && r->gap > M(2) && r->gap < M(60) && !r->hurt && r->act != SHAKEN){
      me_mule_cd = 0;
      horn_beats = 22;
      rival_swing(r->aside > 0 ? -1 : 1);
      if (rival_lose()) return;
    }
  }

  /* Hold Veit's blinding snow haze for ~1.2 s after a snow plume, then fade smoothly. */
  if (r->act != THROWS_SNOW && r->memory[7] > 0){
    if (g_beats % 5 == 0) r->memory[7] -= 1;
  }

  if (check_snowbank(r)) return;

  r->act_beats += 1;
  int lead_m = stage == 0 ? 24 : stage == 1 ? 28 : 32;
  int back = fx_cos(r->car.course) < 0;
  /* Keeps ahead more willingly when nobody presses close behind him. */
  int pace_v = rival_keep(lead_m);
  if (r->gap != ROAD_FAR && r->gap < -M(26)) pace_v = fx_max(pace_v, SPEED(50));

  switch (r->act){
  case RUNS: {
    int blink = shortcut_blinker(r);
    if (blink != WARN_NONE){
      rival_warn(blink, 999);
    } else {
      r->warn = WARN_NONE;
    }
    r->speed = pace_v;
    int target = r->car.lie.bend > 120 ? -M(2) : r->car.lie.bend < -120 ? M(2) : 0;
    r->across = fx_toward(r->across, target, SPEED(3));

    if (r->rest || blink != WARN_NONE) break;

    /* Hairpin or mountain bend: slow on the outer edge to change gear! */
    if (fx_abs(r->car.lie.bend) > 120 && rival_before_us(64)){
      int outer_road = r->car.lie.bend > 0 ? -1 : 1;
      int outer_veit = back ? -outer_road : outer_road;
      r->memory[0] = outer_road;
      r->memory[1] = outer_veit;
      waits_bend = 0;
      to(r, GEAR_SHIFT);
      break;
    }
    /* After every trick he has to change gear, and there is always a bend soon. */
    if (waits_bend){
      waits_bend -= 1;
      break;
    }
    /* Alternate between dropping postal crates and kicking up blinding snow. */
    if (rival_before_us(52)){
      if ((trick_cycle & 1) == 1 && fx_abs(r->aside) < M(4)){
        trick_cycle += 1;
        waits_bend = 200;
        to(r, WARNS_SNOW);
      } else {
        trick_cycle += 1;
        waits_bend = 200;
        int ours = r->car.at.across + (back ? -r->aside : r->aside);
        r->memory[2] = fx_clamp(ours, -CM(210), CM(210));
        if (fx_abs(r->memory[2]) < CM(60)) r->memory[2] = r->memory[2] >= 0 ? CM(90) : -CM(90);
        to(r, WARNS_PARCEL);
      }
    }
    break;
  }

  case WARNS_SNOW:
    /* Brake lights flash twice cleanly (beats 1..18 on, 19..28 off, 29..48 on). */
    r->speed = rival_keep(lead_m - 3);
    if (r->act_beats <= 18 || r->act_beats >= 29){
      r->warn = WARN_BRAKE;
      r->warned = r->act_beats;
    } else {
      r->warn = WARN_NONE;
    }
    if (r->act_beats >= 48){
      r->warn = WARN_NONE;
      audio_effect(SFX_DRIFT_BOOST, 210);
      to(r, THROWS_SNOW);
    }
    break;

  case THROWS_SNOW:
    /* Kicks up a dense roostertail of snow that slams night haze down to 18 m. */
    r->warn = WARN_NONE;
    r->speed = rival_keep(lead_m + 3);
    if (g_beats % 2 == 0){
      struct Lie* l = &r->car.lie;
      for (int s = -1; s <= 1; s += 2){
        unsigned k = fx_rand(&g_seed);
        int jitter = (int)(k & 0x7FFF) - 0x4000;
        int rx = l->x - BYDIR(CM(180) + jitter / 2, l->ahead[0]) + BYDIR(s * CM(75) + jitter / 3, l->right[0]);
        int ry = l->y - BYDIR(CM(180) + jitter / 2, l->ahead[1]) + BYDIR(s * CM(75) + jitter / 3, l->right[1]);
        int rz = l->z + CM(25);
        spark_new(rx, ry, rz,
                  BYDIR(r->car.v, l->ahead[0]) / 4 + (int)(k & 0x1FFF) - 0x1000,
                  BYDIR(r->car.v, l->ahead[1]) / 4 + (int)(k >> 10 & 0x1FFF) - 0x1000,
                  900 + (int)(k >> 20 & 0x7FF), 26 + (int)(k >> 8 & 15),
                  75 + (int)(k >> 14 & 31), 0xB9A, SPARK_SMOKE);
      }
    }
    if (rival_before_us(42) && fx_abs(r->aside) < CM(310)){
      r->memory[7] = 16;             /* r_pass.c drops haze_far to 18 m for ~1.2 s! */
    }
    if (r->act_beats >= 75){
      r->rest = rests[stage];
      to(r, RUNS);
    }
    break;

  case WARNS_PARCEL:
    /* Pull smoothly ahead of our lane (beats 1..14), then blink hazards steadily
     * for 62 beats before dropping a postal crate and holding 26 beats. */
    r->speed = rival_keep(lead_m - 2);
    r->across = fx_toward(r->across, r->memory[2], SPEED(12));
    if (r->act_beats >= 14) rival_warn(WARN_DROP, 999);
    if (r->act_beats == 74) drop_parcel(r);
    /* Later there is a second one, for whoever has just moved over: he swerves before he lets it go. */
    if (stage && r->act_beats > 74) r->across = -r->memory[2];
    if (stage && r->act_beats == 112) drop_parcel(r);
    if (r->act_beats >= (stage ? 130 : 100)){
      r->warn = WARN_NONE;
      r->rest = rests[stage];
      to(r, RUNS);
    }
    break;

  case GEAR_SHIFT: {
    /* Slows on the outer side of a hairpin/bend to change gear: pops, and a flame with each. */
    int outer_road = r->memory[0];
    int outer_veit = r->memory[1];
    int edge_w = outer_road > 0 ? r->car.lie.right_side : r->car.lie.left_side;
    r->across = outer_road * fx_max(edge_w - M(2), M(2));
    r->speed = SPEED(crawls[stage]);
    rival_warn(WARN_GEAR, 999);
    if (r->act_beats % POP_EVERY == 1) audio_effect(SFX_EXHAUST_POP, 240);
    r->open = !stage;                /* later only a shunt will do */
    rival_key(r->gap, M(6));

    /* Any blow throws him into the snowbank here: a shunt, or, for the first two lamps, just running into him. */
    int shunted = (shunted_cd > 0 || me.car.shunt || fx_abs(r->car.push) > CM(5)) &&
                  rival_beside() && fx_abs(r->aside) < CM(360);
    if (shunted){
      shunted_cd = 0;
      rival_swing(outer_veit);
      if (rival_lose()) return;
    }
    if (r->act_beats >= shifts[stage]){
      r->warn = WARN_NONE;
      r->rest = rests[stage] / 2;
      to(r, RUNS);
    }
    break;
  }

  default:
    /* SHAKEN: recovers out of the snowbank and darts ahead for the next stretch. */
    r->warn = WARN_NONE;
    r->speed = r->act_beats < 40 ? me.car.v : fx_max(rival_keep(58), SPEED(54));
    r->across = r->across * 15 / 16;
    if (r->act_beats > flees[stage]){
      r->rest = rests[stage] / 2;
      to(r, RUNS);
    }
    break;
  }
}

/* Veit lost a lamp: sound his rally horn; rival.c handles the veit_first..beaten lines. */
void veit_hit(struct Rival* r){
  to(r, SHAKEN);
  r->rest = 60;
  r->memory[7] = 0;
  shunted_cd = 0;
  horn_beats = 22;
}

/* Draw Veit's Stage 3 blacked-out lamp switch, 2-second glowing snow tracks, and parcels. */
void veit_draw(struct Rival* r, struct Frame* f){
  int stage = rival_stage();

  /* In Stage 3 Veit switches his lamp off whenever not blinking a warning. */
  if (r->phase == PHASE_DUEL && stage >= 2 && (r->warn == WARN_NONE || r->warn == WARN_GEAR)){
    if (f->figures > 0 && f->figure[f->figures - 1].fig == FIG_VEIT){
      f->figure[f->figures - 1].lamps = 0;
    }
  }

  /* The flame from the exhaust while he changes gear, bright enough to be seen through the snow. */
  if (r->phase == PHASE_DUEL && r->act == GEAR_SHIFT && r->act_beats % POP_EVERY < 8){
    struct Lie* l = &r->car.lie;
    int long_ = 8 - r->act_beats % POP_EVERY;
    for (int k = 0; k < 3; ++k){
      int back = CM(200) + k * CM(26) * long_ / 4;
      glow_add(f, l->x - BYDIR(back, l->ahead[0]) + BYDIR(CM(45), l->right[0]), l->y - BYDIR(back, l->ahead[1]) + BYDIR(CM(45), l->right[1]),
               l->z + CM(42), (210 - k * 50) * long_ / 6, k ? 0x17F : 0x9EF, GLOW_ROUND, k == 0);
    }
  }

  /* Draw Veit's twin 2-second glowing snow tracks behind his rear wheels. */
  int bright = (r->phase == PHASE_DUEL && stage >= 2);
  for (int i = 0; i < TRACK_LEN - 1; ++i){
    int idx0 = (track_head + i) % TRACK_LEN;
    int idx1 = (track_head + i + 1) % TRACK_LEN;
    struct TrackPt* p0 = &track[idx0];
    struct TrackPt* p1 = &track[idx1];
    if (!p0->valid || !p1->valid) continue;
    int age = g_beats - p1->beat;
    if (age < 0 || age > 125) continue;
    if (fx_abs(p1->lx - p0->lx) > M(16) || fx_abs(p1->ly - p0->ly) > M(16)) continue;
    int fade = 16 - age * 15 / 125;
    int col = bright ? dimmed(0xFD8, fade) : dimmed(0x8AC, fade / 2 + 2);
    int w = bright ? 26 : 16;
    int a0[3];
    int a1[3];
    int b0[3];
    int b1[3];
    a0[0] = p0->lx; a0[1] = p0->ly; a0[2] = p0->lz;
    a1[0] = p1->lx; a1[1] = p1->ly; a1[2] = p1->lz;
    b0[0] = p0->rx; b0[1] = p0->ry; b0[2] = p0->rz;
    b1[0] = p1->rx; b1[1] = p1->ry; b1[2] = p1->rz;
    stroke_add(f, a0, a1, w, col);
    stroke_add(f, b0, b1, w, col);
  }

  /* Draw dropped postal parcels (FIG_CRATE) resting on the snow road. */
  for (int i = 0; i < PARCEL_MAX; ++i){
    if (!parcels[i].active || f->figures >= DRAWN_FIGURES) continue;
    struct Spot s;
    struct Lie l;
    s.edge = parcels[i].edge;
    s.along = parcels[i].along;
    s.across = parcels[i].across;
    s.over = 0;
    s.yaw = 0;
    road_lie(&l, &s);
    int far = fx_near_hypot(l.x - me.car.lie.x, l.y - me.car.lie.y);
    if (far > M(180) || !in_sight(f, l.x, l.y, far)) continue;
    struct FigureDraw* d = &f->figure[f->figures++];
    d->fig = FIG_CRATE;
    d->pose = d->pose2 = (short)(parcels[i].tipped ? CRATE_TIPPED : CRATE_STAND);
    d->mix = 0;
    d->x = l.x;
    d->y = l.y;
    d->z = l.z;
    for (int k = 0; k < 3; ++k){
      d->ahead[k] = (short)l.ahead[k];
      d->right[k] = (short)l.right[k];
      d->up[k] = (short)l.up[k];
    }
    d->scale = 256;
    light_of_hour(&d->light, l.sample->light + 60);
    d->paint = -1;
    d->look = LOOK_PLAIN;
    d->much = 0;
    d->tint = 0;
    d->shine = 40;
    d->lamps = 0;
    d->parts = 0;
    if (!parcels[i].tipped){
      glow_add(f, l.x, l.y, l.z + CM(75), 42, 0x5AE, GLOW_ROUND, 0);
    }
  }
}
