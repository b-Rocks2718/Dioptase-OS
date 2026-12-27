/* Sergeant Bram (rival.h): patrol veteran who hunts us across the whole city.
 *
 * Unlike Odette's fixed loop, Bram follows wherever we go by recording the last forty edges we
 * have driven and steering into the matching junction links. He is fast on straights and heavy in
 * corners, with six lamps and flashing blue roof beacons:
 *
 *   Stage 0 (lamps 6..5): closes up behind in the mirror with blinding high beam and rams
 *     (dodge aside and he overshoots into walls, rails or pillars); pulls alongside, blinks, and
 *     leans hard into us (brake or shunt him into a wall so he takes the rail).
 *   Stage 1 (lamps 4..3): also radios ahead for roadblocks — blue light flashes on the walls
 *     before the bend, leaving a one-car gap (or wooden boards smashable in overdrive); if we
 *     thread the gap cleanly while he is right behind us, he slams his own roadblock.
 *   Stage 2 (lamps 2..1): he vanishes into eerie silence, then charges straight towards us with
 *     high beam and blue beacons for two head-on passes; hold nerve and swerve cleanly to take
 *     his final two lamps.
 *
 * Shared memory[] slots read by r_city.c and bot.c:
 *   memory[0]: side of a lean (-1 left, 1 right)
 *   memory[1]: road-across coordinate locked for a rear high-beam ram
 *   memory[4]: 1 once a head-on pass has locked its lane
 *   memory[6]: active roadblock open gap side (-1 left, 1 right, 0 none) */
#include "rival.h"
#include "traffic.h"
#include "radio.h"
#include "figures.h"

#define TRAIL_MAX 40

#define ACT_HUNT 0
#define ACT_WARN_RAM 1
#define ACT_RAM 2
#define ACT_OVERSHOOT 3
#define ACT_WARN_LEAN 4
#define ACT_LEAN 5
#define ACT_ROADBLOCK 6
#define ACT_QUIET 7                  /* last stage: silence before head-on pass */
#define ACT_HEADON 8                 /* charging straight towards us */
#define ACT_SHAKEN 9

static short trail[TRAIL_MAX];       /* breadcrumb of edges the player has driven */
static int trail_n;
static int last_edge = NONE;

/* Active radio roadblock spawned ahead of the player during Stage 1+. */
static int rb_active;
static struct Spot rb_spot;
static int rb_gap_side;              /* -1: open lane on the left, 1: open lane on the right */
static int rb_broken;                /* 1 once smashed through in overdrive */
static int rb_hit_me;                /* 1 if we already collided with this roadblock */
static int rb_age;

static short warn_ram[3] = {56, 50, 44};
static short warn_lean[3] = {56, 50, 44};
static short rests[3] = {195, 160, 125};

static void to(struct Rival* r, int act){
  r->act = act;
  r->act_beats = 0;
}

/* Record the player's current edge in the breadcrumb trail so Bram follows wherever we turn. */
static void trail_update(void){
  int cur = me.car.at.edge;
  if (cur == last_edge) return;
  last_edge = cur;
  if (trail_n < TRAIL_MAX) trail[trail_n++] = (short)cur;
  else {
    for (int i = 1; i < TRAIL_MAX; ++i) trail[i - 1] = trail[i];
    trail[TRAIL_MAX - 1] = (short)cur;
  }
}

/* Steer Bram toward the link that leads to the next edge in our trail when near an edge end. */
static int bram_follow_across(struct Car* c, int across){
  int back = fx_cos(c->course) < 0;
  int left = back ? c->at.along : edge_length(c->at.edge) - c->at.along;
  if (left > M(140) || trail_n < 2) return across;
  int pos = -1;
  for (int i = trail_n - 2; i >= 0; --i){
    if (trail[i] == c->at.edge){
      pos = i;
      break;
    }
  }
  if (pos < 0) return across;
  int next = trail[pos + 1];
  struct EdgeLink* l = g_region.edges[c->at.edge].link[back ? 0 : 1];
  for (int k = 0; k < LINKS; ++k){
    if (l[k].edge != next) continue;
    int margin = UNITS_PER_M * 3 / 2;
    return fx_clamp(across,
                    FROM_UNITS(fx_min(l[k].from + margin, (l[k].from + l[k].to) / 2)),
                    FROM_UNITS(fx_max(l[k].to - margin, (l[k].from + l[k].to) / 2)));
  }
  return across;
}

/* Place a radio roadblock 140 m ahead of the player with a one-car gap on one side. */
static void roadblock_place(struct Rival* r){
  struct Spot s = me.car.at;
  int back = fx_cos(me.car.course) < 0;
  s.across = 0;
  s.over = 0;
  s.yaw = back ? ANGLE_HALF : 0;
  s.along += back ? -M(140) : M(140);
  for (int hop = 0; hop < 3; ++hop){
    int crossed = road_cross(&s);
    if (crossed < 0) return;
    if (!crossed) break;
  }
  struct Lie l;
  road_lie(&l, &s);
  if (l.sample->ground == GROUND_NOTHING || l.left_side + l.right_side < M(7)) return;
  rb_active = 1;
  rb_spot = s;
  rb_gap_side = (fx_rand(&g_seed) & 1) ? 1 : -1;
  rb_broken = 0;
  rb_hit_me = 0;
  rb_age = 0;
  r->memory[6] = rb_gap_side;
  audio_effect(SFX_HORN_PATROL, 210);
  radio_tell("*bram_block");
}

/* Check player and Bram against the active roadblock; threading the gap lets Bram hit it. */
static void roadblock_beat(struct Rival* r){
  if (!rb_active){
    r->memory[6] = 0;
    return;
  }
  rb_age += 1;
  if (rb_age > 360){
    rb_active = 0;
    r->memory[6] = 0;
    return;
  }
  int side;
  int gap = road_gap(&me.car.at, &rb_spot, &side);
  if (gap != ROAD_FAR && !rb_broken && !rb_hit_me && fx_abs(gap) < CM(320)){
    int road_right = fx_cos(me.car.course) < 0 ? -me.car.at.across : me.car.at.across;
    int half = fx_min(me.car.lie.left_side, me.car.lie.right_side);
    int in_gap = rb_gap_side > 0 ? road_right > half - CM(360) : road_right < -half + CM(360);
    if (!in_gap){
      if (me.car.rushing || me.car.kick){
        rb_broken = 1;
        me.shake = 9;
        audio_effect(SFX_WOOD_BREAK, 240);
      } else {
        rb_hit_me = 1;
        me.car.v = me.car.v / 3;
        audio_effect(SFX_HIT, 235);
        me_hurt();
      }
    }
  }
  /* Bram has no gap: if we cleared it cleanly and he rams through right behind us, he loses a lamp. */
  if (!rb_broken && !rb_hit_me && gap != ROAD_FAR && gap < -M(4)){
    int bside;
    int bgap = road_gap(&r->car.at, &rb_spot, &bside);
    if (bgap != ROAD_FAR && fx_abs(bgap) < CM(380)){
      rb_broken = 1;
      r->car.stun = 50;
      r->car.v = r->car.v / 2;
      audio_effect(SFX_WOOD_BREAK, 240);
      audio_effect(SFX_HIT, 230);
      rival_lose();
      rb_active = 0;
      r->memory[6] = 0;
    }
  }
  if (gap == ROAD_FAR || gap < -M(95)){
    rb_active = 0;
    r->memory[6] = 0;
  }
}

/* Spawn Bram 235 m ahead facing straight towards us for a Stage 2 head-on pass. */
static int spawn_headon(struct Rival* r){
  struct Spot s = me.car.at;
  int back = fx_cos(me.car.course) < 0;
  s.across = 0;
  s.over = 0;
  s.yaw = back ? ANGLE_HALF : 0;
  s.along += back ? -M(235) : M(235);
  for (int hop = 0; hop < 3; ++hop){
    int crossed = road_cross(&s);
    if (crossed < 0) return 0;
    if (!crossed) break;
  }
  int face_back = fx_cos(s.yaw) >= 0;
  car_place(&r->car, s.edge, s.along, me.car.at.across, face_back);
  r->car.v = SPEED(48);
  r->across = me.car.at.across;
  r->memory[4] = 0;                  /* 1 once lane is locked */
  r->memory[5] = 0;                  /* 1 if we collided on this pass */
  audio_effect(SFX_HORN_PATROL, 240);
  return 1;
}

/* Rejoin behind us via a side street if Bram ever gets separated across a distant shortcut. */
static void rejoin_behind(struct Rival* r){
  struct Spot s = me.car.at;
  int back = fx_cos(me.car.course) < 0;
  s.across = 0;
  s.over = 0;
  s.yaw = back ? ANGLE_HALF : 0;
  s.along += back ? M(75) : -M(75);
  for (int hop = 0; hop < 2; ++hop){
    int crossed = road_cross(&s);
    if (crossed < 0) return;
    if (!crossed) break;
  }
  car_place(&r->car, s.edge, s.along, 0, fx_cos(s.yaw) < 0);
  r->car.v = fx_max(me.car.v + SPEED(10), SPEED(48));
  r->away = 0;
}

/* A beat of the duel: track the player across the city, warn with lamps, then strike. */
void bram_beat(struct Rival* r){
  int stage = rival_stage();
  int side = r->aside > 0 ? 1 : -1;
  int me_across = r->car.at.across + (fx_cos(r->car.course) < 0 ? -r->aside : r->aside);

  if (r->beats == 1){
    trail_n = 0;
    last_edge = NONE;
    rb_active = 0;
    for (int k = 0; k < 8; ++k) r->memory[k] = 0;
    /* Launch off the shoulder cleanly so the player does not rear-end Bram on pull-out. */
    r->car.v = fx_max(me.car.v, SPEED(46));
  }
  trail_update();
  roadblock_beat(r);
  r->act_beats += 1;

  /* Enter Stage 2 (last two lamps): silence, then two head-on passes. */
  if (stage >= 2 && r->act != ACT_QUIET && r->act != ACT_HEADON && r->act != ACT_SHAKEN){
    rb_active = 0;
    r->memory[6] = 0;
    r->warn = WARN_NONE;
    to(r, ACT_QUIET);
  }

  /* Keep Bram relentlessly in the chase if the player dives down a distant shortcut. */
  if (r->act != ACT_QUIET && r->act != ACT_HEADON && r->away > 90) rejoin_behind(r);

  switch (r->act){
  case ACT_HUNT:
    r->warn = WARN_NONE;
    if (r->beats < 45){
      /* Hold the right shoulder while pulling up to pursuit speed. */
      r->speed = fx_max(me.car.v + SPEED(4), SPEED(52));
      r->across = r->car.lie.right_side - M(3);
      break;
    }
    /* Faster than us on the straight, sitting right behind us in the mirror ready to strike. */
    r->speed = r->gap == ROAD_FAR ? SPEED(78) : rival_keep(-16);
    if (r->gap != ROAD_FAR && r->gap > M(18)) r->speed = fx_min(me.car.v + SPEED(22), SPEED(88));
    r->across = fx_toward(r->across, fx_clamp(me_across, -r->car.lie.left_side + M(2), r->car.lie.right_side - M(2)), SPEED(4));
    if (r->rest) break;
    /* Stage 1+: alternate radio roadblocks with rear high-beam rams and side leans. */
    if (stage >= 1 && !rb_active && rival_behind_us(55) && r->act_beats > 90 && (r->memory[3]++ & 1) == 0){
      to(r, ACT_ROADBLOCK);
    } else if (rival_beside() && r->act_beats > 30){
      r->memory[0] = side;
      to(r, ACT_WARN_LEAN);
    } else if (rival_behind_us(48) && r->gap > M(5)){
      r->memory[1] = fx_clamp(me_across, -r->car.lie.left_side + M(2), r->car.lie.right_side - M(2));
      to(r, ACT_WARN_RAM);
    } else if (rival_before_us(32)){
      /* Drop back slightly so he can hunt from behind or pull beside us. */
      r->speed = fx_max(me.car.v - SPEED(10), SPEED(22));
    }
    break;

  case ACT_WARN_RAM:
    /* Blinding high beam in the mirror: tracks for 15 beats, then locks lane and surges. */
    r->speed = rival_keep(-15);
    if (r->act_beats < 14) r->memory[1] = fx_clamp(me_across, -r->car.lie.left_side + M(2), r->car.lie.right_side - M(2));
    r->across = r->memory[1];
    if (rival_warn(WARN_RAM, warn_ram[stage])){
      to(r, ACT_RAM);
      audio_effect(SFX_OVERDRIVE_ON, 220);
    }
    break;

  case ACT_RAM:
    /* Heavy patrol charge straight down the locked lane. */
    r->speed = SPEED(95);
    r->car.v = fx_max(r->car.v, fx_min(me.car.v + SPEED(24), SPEED(95)));
    r->across = r->memory[1];
    /* If the player did NOT dodge out of his locked lane, Bram slams them cleanly and keeps his lamp. */
    if (r->gap != ROAD_FAR && r->gap < M(7) && r->gap > -M(3) && fx_abs(me_across - r->memory[1]) < CM(178)){
      audio_effect(SFX_HIT, 240);
      me_hurt();
      me.car.v = fx_max(me.car.v - SPEED(12), SPEED(20));
      r->car.v = fx_max(me.car.v - SPEED(8), SPEED(20));
      r->warn = WARN_NONE;
      r->rest = rests[stage] / 2;
      to(r, ACT_HUNT);
      break;
    }
    if (r->gap != ROAD_FAR && r->gap < -M(4)){
      /* We moved aside cleanly: Bram shoots past too fast for the bend or pillar! */
      to(r, ACT_OVERSHOOT);
    } else if (r->act_beats > 95 || r->hurt){
      r->rest = rests[stage];
      to(r, ACT_HUNT);
    }
    break;

  case ACT_OVERSHOOT:
    /* Heavy patrol car loses its line after a dodged ram and slams into the outer wall/pillar. */
    r->warn = WARN_NONE;
    r->speed = SPEED(80);
    if (r->act_beats == 18) rival_swing((r->car.lie.bend > 0) != (fx_cos(r->car.course) < 0) ? -1 : 1);
    if (r->act_beats > 58){
      r->rest = rests[stage];
      to(r, ACT_HUNT);
    }
    break;

  case ACT_WARN_LEAN:
    /* Blinker first, then leans sideways to pin us against the wall. */
    r->speed = fx_clamp(me.car.v, SPEED(26), SPEED(82));
    if (r->act_beats <= 10) r->memory[2] = r->speed;
    else r->speed = r->memory[2];
    r->across = r->car.at.across - (fx_cos(r->car.course) < 0 ? -r->memory[0] : r->memory[0]) * CM(35);
    if (rival_warn(r->memory[0] > 0 ? WARN_RIGHT : WARN_LEFT, warn_lean[stage])){
      rival_swing(r->memory[0]);
      to(r, ACT_LEAN);
    }
    break;

  case ACT_LEAN:
    r->warn = WARN_NONE;
    r->across = r->car.at.across;
    if (r->act_beats > 34){
      r->rest = rests[stage];
      to(r, ACT_HUNT);
    }
    break;

  case ACT_ROADBLOCK:
    /* Radio chirp + hazard flash, staying close behind so he hits it if we thread the gap cleanly. */
    r->speed = rival_keep(-12);
    r->across = fx_toward(r->across, fx_clamp(me_across, -r->car.lie.left_side + M(2), r->car.lie.right_side - M(2)), SPEED(4));
    if (r->act_beats == 1) roadblock_place(r);
    rival_warn(WARN_DROP, 45);
    if (!rb_active || r->act_beats > 240){
      r->rest = rests[stage];
      to(r, ACT_HUNT);
    }
    break;

  case ACT_QUIET:
    /* Last stage: Bram disappears, siren cuts out, tense silence before each head-on pass. */
    r->away = 0;
    r->warn = WARN_NONE;
    r->speed = SPEED(8);
    r->car.v = 0;
    if (r->act_beats == 1){
      struct Spot hide = me.car.at;
      int back = fx_cos(me.car.course) < 0;
      hide.along += back ? M(420) : -M(420);
      road_cross(&hide);
      car_place(&r->car, hide.edge, hide.along, 0, back);
      if (r->lamps == 2) radio_tell("bram_quiet");
    }
    if (r->act_beats > (r->lamps == 2 ? 540 : 320) && me.car.v > SPEED(24)){
      if (spawn_headon(r)) to(r, ACT_HEADON);
    }
    break;

  case ACT_HEADON:
    /* Head-on charge: high beam + blue roof beacons straight towards us! */
    r->away = 0;
    r->warn = WARN_RAM;
    r->warned += 1;
    r->speed = SPEED(58);
    r->car.v = fx_max(r->car.v, SPEED(52));
    /* Track our lane while far, then lock lane at 138 m so a crisp swerve is always fair. */
    if (!r->memory[4]){
      int dist = r->gap == ROAD_FAR ? M(235) : fx_abs(r->gap);
      if (dist > M(138)){
        r->across = fx_clamp(me.car.at.across, -r->car.lie.left_side + M(2), r->car.lie.right_side - M(2));
      } else {
        r->memory[4] = 1;
        audio_effect(SFX_FLASH, 240);
      }
    }
    /* Check direct head-on impact if the player stayed in his locked lane. */
    if (r->gap != ROAD_FAR && fx_abs(r->gap) < M(9) && fx_abs(me.car.at.across - r->across) < CM(182)){
      if (!r->memory[5]){
        r->memory[5] = 1;
        me.car.v = me.car.v / 2;
        audio_effect(SFX_HIT, 245);
        me_hurt();
      }
    }
    if (me.hurt > 55) r->memory[5] = 1;
    /* Once Bram rockets past us cleanly without hitting us, he clips the rail and loses a lamp! */
    if (r->gap != ROAD_FAR && r->gap < -M(9)){
      if (!r->memory[5]){
        rival_swing(r->aside >= 0 ? -1 : 1);
        rival_lose();
      }
      if (r->lamps > 0) to(r, ACT_QUIET);
    } else if (r->act_beats > 340 || (r->gap == ROAD_FAR && r->act_beats > 90)){
      to(r, ACT_QUIET);
    }
    break;

  default:                           /* ACT_SHAKEN */
    r->warn = WARN_NONE;
    r->speed = r->act_beats < 55 ? fx_max(me.car.v - SPEED(6), SPEED(25)) : rival_keep(-22);
    r->across = r->across * 15 / 16;
    if (r->act_beats > 175){
      r->rest = rests[stage];
      to(r, stage >= 2 ? ACT_QUIET : ACT_HUNT);
    }
  }

  /* Follow our breadcrumb trail through any city junction (except head-on passes). */
  if (r->act != ACT_HEADON && r->act != ACT_QUIET) r->across = bram_follow_across(&r->car, r->across);
}

/* Bram has lost a lamp: shake him and trigger stage lines that rival.c does not speak. */
void bram_hit(struct Rival* r){
  rb_active = 0;
  r->memory[6] = 0;
  to(r, ACT_SHAKEN);
  r->rest = 65;
  if (r->lamps == 4) radio_tell("bram_stage2");
  else if (r->lamps == 2) radio_tell("bram_stage3");
}

/* Draw Bram's sleeping roof cup and slow blue beacon, active patrol beacons, and roadblocks. */
void bram_draw(struct Rival* r, struct Frame* f){
  struct Lie* l = &r->car.lie;
  if (r->phase == PHASE_WAITS){
    int ang = (g_beats * 440) & ANGLE_MASK;
    int ca = fx_cos(ang);
    int sa = fx_sin(ang);
    int left_on = (g_beats >> 5 & 1) == 0;
    if (f->figures > 0 && f->figure[f->figures - 1].fig == FIG_BRAM){
      f->figure[f->figures - 1].lamps |= left_on ? BRAM_LAMP_BEACON_L : BRAM_LAMP_BEACON_R;
    }
    int bx = l->x - BYDIR(CM(24), l->ahead[0]) + BYDIR(CM(154), l->up[0]);
    int by = l->y - BYDIR(CM(24), l->ahead[1]) + BYDIR(CM(154), l->up[1]);
    int bz = l->z - BYDIR(CM(24), l->ahead[2]) + BYDIR(CM(154), l->up[2]);
    int rx = BYDIR(ca, l->ahead[0]) + BYDIR(sa, l->right[0]);
    int ry = BYDIR(ca, l->ahead[1]) + BYDIR(sa, l->right[1]);
    int rz = BYDIR(ca, l->ahead[2]) + BYDIR(sa, l->right[2]);
    int a[3];
    int b[3];
    a[0] = bx;
    a[1] = by;
    a[2] = bz;
    b[0] = bx + BYDIR(CM(320), rx);
    b[1] = by + BYDIR(CM(320), ry);
    b[2] = bz + BYDIR(CM(320), rz);
    stroke_add(f, a, b, 24, 0xF72);
    glow_add(f, bx + BYDIR(CM(35), rx), by + BYDIR(CM(35), ry), bz + BYDIR(CM(35), rz), 110, 0xF83, GLOW_ROUND, 1);

    /* Paper coffee cup resting on the roof ahead of the lightbar while he dozes. */
    if (f->figures < DRAWN_FIGURES){
      struct FigureDraw* cup = &f->figure[f->figures++];
      int cx = l->x + BYDIR(CM(18), l->ahead[0]) + BYDIR(CM(42), l->right[0]) + BYDIR(CM(140), l->up[0]);
      int cy = l->y + BYDIR(CM(18), l->ahead[1]) + BYDIR(CM(42), l->right[1]) + BYDIR(CM(140), l->up[1]);
      int cz = l->z + BYDIR(CM(18), l->ahead[2]) + BYDIR(CM(42), l->right[2]) + BYDIR(CM(140), l->up[2]);
      cup->fig = FIG_TIN;
      cup->pose = cup->pose2 = TIN_STAND;
      cup->mix = 0;
      cup->x = cx;
      cup->y = cy;
      cup->z = cz;
      for (int j = 0; j < 3; ++j){
        cup->ahead[j] = (short)l->ahead[j];
        cup->right[j] = (short)l->right[j];
        cup->up[j] = (short)l->up[j];
      }
      cup->scale = 112;
      cup->light.r = cup->light.g = cup->light.b = 260;
      cup->paint = 0xEEF;
      cup->look = LOOK_PLAIN;
      cup->much = 0;
      cup->tint = 0;
      cup->shine = 40;
      cup->lamps = 0;
      cup->parts = 0;
      a[0] = cx;
      a[1] = cy;
      a[2] = cz + CM(28);
      b[0] = cx + BYDIR(CM(10), fx_sin(g_beats * 300));
      b[1] = cy + BYDIR(CM(10), fx_cos(g_beats * 300));
      b[2] = cz + CM(64);
      stroke_add(f, a, b, 7, 0x678);
    }
    return;
  }
  if (r->phase == PHASE_DUEL && r->act != ACT_QUIET){
    int left_on = (g_beats >> 3 & 1) == 0;
    if (f->figures > 0 && f->figure[f->figures - 1].fig == FIG_BRAM){
      f->figure[f->figures - 1].lamps |= left_on ? BRAM_LAMP_BEACON_L : BRAM_LAMP_BEACON_R;
    }
    int off = left_on ? -CM(45) : CM(45);
    int bx = l->x + BYDIR(off, l->right[0]) + BYDIR(CM(148), l->up[0]);
    int by = l->y + BYDIR(off, l->right[1]) + BYDIR(CM(148), l->up[1]);
    int bz = l->z + BYDIR(off, l->right[2]) + BYDIR(CM(148), l->up[2]);
    glow_add(f, bx, by, bz, 150, 0xF83, GLOW_ROUND, 1);
    glow_add(f, bx, by, bz, 55, 0xFFF, GLOW_ROUND, 0);
  }

  /* Draw the active radio roadblock: wooden barriers + blue wall-washing patrol beacons! */
  if (!rb_active || rb_broken) return;
  struct Lie rb_lie;
  road_lie(&rb_lie, &rb_spot);
  int far = fx_near_hypot(rb_lie.x - me.car.lie.x, rb_lie.y - me.car.lie.y);
  if (far > M(240)) return;
  int half = fx_min(rb_lie.left_side, rb_lie.right_side);
  int back = fx_cos(rb_spot.yaw) < 0;
  for (int k = 0; k < 2; ++k){
    int lat = rb_gap_side > 0 ? -half + M(2) + k * CM(320) : half - M(2) - k * CM(320);
    if (back) lat = -lat;
    if (f->figures < DRAWN_FIGURES){
      struct FigureDraw* d = &f->figure[f->figures++];
      d->fig = FIG_BARRIER;
      d->pose = d->pose2 = BARRIER_STAND;
      d->mix = 0;
      d->x = rb_lie.x + BYDIR(lat, rb_lie.right[0]);
      d->y = rb_lie.y + BYDIR(lat, rb_lie.right[1]);
      d->z = rb_lie.z + BYDIR(lat, rb_lie.right[2]);
      for (int j = 0; j < 3; ++j){
        d->ahead[j] = (short)rb_lie.ahead[j];
        d->right[j] = (short)rb_lie.right[j];
        d->up[j] = (short)rb_lie.up[j];
      }
      d->scale = 340;
      light_of_hour(&d->light, 150);
      d->paint = -1;
      d->look = LOOK_PLAIN;
      d->much = 0;
      d->tint = 0;
      d->shine = 100;
      d->lamps = BARRIER_LAMP_LAMP;
      d->parts = 0;
    }
    int flash = ((g_beats >> 3) + k) & 1;
    glow_add(f, rb_lie.x + BYDIR(lat, rb_lie.right[0]), rb_lie.y + BYDIR(lat, rb_lie.right[1]), rb_lie.z + CM(160),
             flash ? 240 : 120, flash ? 0xF93 : 0x45F, GLOW_ROUND, 1);
  }
  int gap_lat = rb_gap_side > 0 ? half - CM(190) : -half + CM(190);
  if (back) gap_lat = -gap_lat;
  glow_add(f, rb_lie.x + BYDIR(gap_lat, rb_lie.right[0]), rb_lie.y + BYDIR(gap_lat, rb_lie.right[1]), rb_lie.z + CM(60),
           80, 0x7DF, GLOW_ROUND, 1);
}
