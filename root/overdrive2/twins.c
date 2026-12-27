/* Pim and Po (rival.h): twin motorcycles on THE FLATS, three lamps each (six total), linked
 * by a taut glittering cable that they sweep across the salt flat.
 *
 *   Both active (lamps 4..6):
 *     - Flank left and right of our car with the steel cable between them.
 *     - Cable sweep (WARN_DROP): both blink warning lamps, then drop back with the taut cable
 *       across our path. Dodge by steering outside their span, jumping over the cable, or
 *       leading one twin past a salt pillar / mast / wreck / barrel so the cable snags!
 *     - Scissors cross (WARN_LEFT / WARN_RIGHT): one twin blinks toward our side, then slashes
 *       across our nose to swap places with the other. Brake cleanly and they tangle each other.
 *     - Rear surge (WARN_RAM): high beams when we get ahead; swerve out of their lane to break
 *       their line.
 *   One left (lamps 1..3):
 *     - The fallen twin drops back with dark lamps; the survivor drops the cable and rides
 *       closer and wilder with side-slashes and rear surges until conceding at zero lamps. */
#include "rival.h"
#include "radio.h"
#include "figure.h"

#define T_FLANK 0
#define T_WARN_CABLE 1
#define T_CABLE_SWEEP 2
#define T_WARN_CROSS 3
#define T_CROSS_OVER 4
#define T_WARN_RAM 5
#define T_RAM 6
#define T_SHAKEN 7

static short tells[3] = {55, 50, 46};        /* warning beats (0.77..0.92 s) by stage */
static short rests[3] = {225, 200, 175};     /* recovery beats between tricks */
static short flees[3] = {480, 430, 380};     /* beats running ahead after a lost lamp */

static struct Car po;                        /* the second motorcycle (Po, FIG_PO) */
static int po_ready;
static int po_aside;                         /* Po's target lateral offset relative to Pim */
static int po_hurt_cd;                       /* cooldown preventing duplicate cable hits */
static int last_phase = -1;

static void to(struct Rival* r, int act){
  r->act = act;
  r->act_beats = 0;
}

/* Place Po cleanly beside Pim at the start of waiting or a new duel. */
static void po_sync(struct Rival* r){
  int back = fx_cos(r->car.course) < 0;
  int off = back ? -M(12) : M(12);
  int ax = fx_clamp(r->car.at.across + off, -r->car.lie.left_side + M(4), r->car.lie.right_side - M(4));
  car_place(&po, r->car.at.edge, r->car.at.along, ax, back);
  po.v = r->car.v;
  po.top = SPEED(92);
  po_aside = M(14);
  po_hurt_cd = 0;
  po_ready = 1;
}

/* Step Po's motorcycle toward its flanking target along the same salt circuit as Pim. */
static void po_drive(struct Rival* r, int target_across, int target_speed){
  if (!po_ready) po_sync(r);
  int po_lat = 0;
  int gap_p = road_gap(&po.at, &r->car.at, &po_lat);
  if (gap_p == ROAD_FAR || fx_abs(gap_p) > M(140)){
    po_sync(r);
    return;
  }
  int back = fx_cos(po.course) < 0;
  int lim_l = po.lie.left_side - M(3);
  int lim_r = po.lie.right_side - M(3);
  int want = fx_clamp(target_across, -lim_l, lim_r);
  want = rival_way(&po, want);
  /* Match longitudinal alignment with Pim (or drop back once solo phase begins). */
  int spd = target_speed;
  if (r->lamps <= 3){
    /* Fallen twin rolls out gently behind with dark lamp. */
    spd = fx_max(SPEED(12), me.car.v - SPEED(22));
    want = fx_clamp(r->car.at.across + (back ? -M(26) : M(26)), -lim_l, lim_r);
  } else {
    spd = fx_clamp(target_speed + (gap_p >> 5), SPEED(18), SPEED(96));
  }
  struct Drive d;
  drive_follow(&po, &d, want, spd);
  po.top = SPEED(96);
  car_tick(&po, &d);
  /* Fine pale salt dust behind both motorcycles against the dark starlit horizon. */
  if (!po.air && po.v > SPEED(16) && g_beats % 2 == 0)
    spark_new(po.lie.x - BYDIR(CM(110), po.lie.ahead[0]), po.lie.y - BYDIR(CM(110), po.lie.ahead[1]),
              po.lie.z + CM(14), 0, 0, 320, 18, 40, 0xCCB, SPARK_SMOKE);
  if (!r->car.air && r->car.v > SPEED(16) && g_beats % 2 == 1)
    spark_new(r->car.lie.x - BYDIR(CM(110), r->car.lie.ahead[0]), r->car.lie.y - BYDIR(CM(110), r->car.lie.ahead[1]),
              r->car.lie.z + CM(14), 0, 0, 320, 18, 40, 0xCCB, SPARK_SMOKE);
}

/* Check whether the taut cable between Pim and Po snags any solid obstacle (pillar, mast, wreck, barrel). */
static int cable_snags_block(struct Rival* r){
  if (r->lamps <= 3 || r->car.at.edge != po.at.edge) return 0;
  int along_a = TO_UNITS(r->car.at.along);
  int along_b = TO_UNITS(po.at.along);
  int mid_along = (along_a + along_b) / 2;
  int lo_x = TO_UNITS(fx_min(r->car.at.across, po.at.across));
  int hi_x = TO_UNITS(fx_max(r->car.at.across, po.at.across));
  int nblock = g_region.head->nblock;
  for (int i = 0; i < nblock; ++i){
    struct Block* b = &g_region.blocks[i];
    if (b->edge != r->car.at.edge || b->kind != BLOCK_HARD) continue;
    if (fx_abs(b->along - mid_along) > b->half + UNITS_PER_M * 3) continue;
    if (b->across + b->wide > lo_x && b->across - b->wide < hi_x) return 1;
  }
  return 0;
}

/* Burst of cable-snap sparks mid-way between Pim and Po. */
static void cable_sparks(struct Rival* r, int colour){
  int mx = (r->car.lie.x + po.lie.x) / 2;
  int my = (r->car.lie.y + po.lie.y) / 2;
  int mz = (r->car.lie.z + po.lie.z) / 2 + CM(70);
  for (int k = 0; k < 14; ++k){
    unsigned rn = fx_rand(&g_seed);
    spark_new(mx, my, mz, (int)(rn & 0x1FFF) - 0x1000, (int)(rn >> 13 & 0x1FFF) - 0x1000,
              600 + (int)(rn >> 22 & 0x7FF), 22, 6, colour, SPARK_LIGHT);
  }
}

void twins_beat(struct Rival* r){
  int stage = rival_stage();
  int solo = r->lamps <= 3;
  int back = fx_cos(r->car.course) < 0;
  int sign = back ? -1 : 1;
  int ours = r->car.at.across + sign * r->aside;
  int side = r->aside > 0 ? 1 : -1;
  int po_target = r->car.at.across + sign * M(14);
  int po_spd = r->speed;

  if (r->beats <= 2 || last_phase != r->phase){
    po_sync(r);
    last_phase = r->phase;
  }
  if (po_hurt_cd > 0) po_hurt_cd -= 1;
  r->act_beats += 1;

  /* Cable snagging on a salt pillar/mast/wreck during an active sweep costs the twins a lamp! */
  if (!solo && !r->hurt && (r->act == T_CABLE_SWEEP || r->act == T_CROSS_OVER)
      && r->gap != ROAD_FAR && fx_abs(r->gap) < M(30) && fx_abs(ours - r->memory[0]) > M(1)
      && cable_snags_block(r)){
    cable_sparks(r, 0x5DF);
    audio_effect(SFX_SHUNT_HIT, 220);
    rival_lose();
    return;
  }

  switch (r->act){
  case T_FLANK:
    r->warn = WARN_NONE;
    if (solo){
      /* Solo survivor rides aggressively right alongside us inside the central salt fairway. */
      r->speed = rival_keep(r->gap > M(4) ? -12 : 1);
      r->across = fx_toward(r->across, fx_clamp(ours - sign * side * CM(320), -M(22), M(22)), SPEED(5));
    } else {
      /* Pair flanks alongside and just ahead, stretching the glittering cable across the salt. */
      r->speed = rival_keep(r->gap > M(6) ? -14 : 2);
      r->across = fx_toward(r->across, fx_clamp(ours - sign * side * CM(340), -M(22), M(22)), SPEED(5));
      po_target = fx_clamp(ours + sign * side * M(8), -M(28), M(28));
    }
    if (r->rest) break;
    if (r->gap != ROAD_FAR && r->gap > M(8)){
      to(r, T_WARN_RAM);
    } else if (!solo && (r->memory[4] % 3 == 1) && r->gap != ROAD_FAR && fx_abs(r->gap) < M(10)){
      /* Cable sweep: Pim pulls slightly ahead on our outer side, Po stretches outward! */
      r->memory[4] += 1;
      r->memory[0] = fx_clamp(ours, -M(18), M(18));
      r->memory[6] = (ours * sign >= 0) ? 1 : -1;
      to(r, T_WARN_CABLE);
    } else if (r->gap != ROAD_FAR && fx_abs(r->gap) < M(8)){
      /* Scissors crossover / solo side-slash right from alongside! */
      r->memory[4] += 1;
      r->memory[0] = fx_clamp(ours, -M(18), M(18));
      r->memory[1] = side;
      to(r, T_WARN_CROSS);
    }
    break;

  case T_WARN_CABLE: {
    /* Lock our entry line immediately; Pim holds just outside it and Po stretches the cable outward.
     * On WARN_DROP a vigilant driver moves 3.4 m away from Pim and clears the cable with room to spare. */
    int outer = r->memory[6];
    r->speed = rival_keep(10);
    r->across = fx_clamp(r->memory[0] + sign * outer * CM(40), -M(22), M(22));
    po_target = fx_clamp(r->across + sign * outer * M(8), -M(30), M(30));
    if (rival_warn(WARN_DROP, tells[stage])){
      r->memory[2] = 0;
      to(r, T_CABLE_SWEEP);
    }
    break;
  }

  case T_CABLE_SWEEP: {
    /* Sweep backward across our entry line; caught if still between Pim and Po on the ground! */
    int outer = r->memory[6];
    r->warn = WARN_DROP;
    r->speed = fx_max(SPEED(18), me.car.v - SPEED(16));
    r->across = fx_clamp(r->memory[0] - sign * outer * CM(100), -M(24), M(24));
    po_target = fx_clamp(r->memory[0] + sign * outer * M(7), -M(30), M(30));
    if (r->gap != ROAD_FAR && fx_abs(r->gap) < M(4)){
      int lo_x = fx_min(r->car.at.across, po.at.across);
      int hi_x = fx_max(r->car.at.across, po.at.across);
      int px = me.car.at.across;
      int caught = !me.car.air && me.car.at.over < CM(35) && px > lo_x - CM(15) && px < hi_x + CM(15);
      if (caught && !po_hurt_cd){
        cable_sparks(r, 0x3DF);
        me_hurt();
        po_hurt_cd = 50;
        r->rest = rests[stage];
        to(r, T_FLANK);
        break;
      }
    }
    /* Active lateral escape (> 2.0 m off entry line) or airborne jump snaps their taut line! */
    if (r->gap != ROAD_FAR && r->gap > M(4) && !r->memory[2]){
      int lo_x = fx_min(r->car.at.across, po.at.across);
      int hi_x = fx_max(r->car.at.across, po.at.across);
      int px = me.car.at.across;
      r->memory[2] = 1;
      if (me.car.air || (fx_abs(px - r->memory[0]) > CM(200) && (px < lo_x - CM(70) || px > hi_x + CM(70)))){
        cable_sparks(r, 0x7EF);
        audio_effect(SFX_SHUNT_HIT, 210);
        rival_lose();
        break;
      }
    }
    if (r->act_beats > 85){
      r->rest = rests[stage];
      to(r, T_FLANK);
    }
    break;
  }

  case T_WARN_CROSS:
    /* Hold right alongside while blinking toward our side before slashing across our nose. */
    r->speed = fx_clamp(me.car.v, SPEED(26), SPEED(64));
    if (r->act_beats > 12) r->speed = r->memory[5];
    else {
      r->memory[5] = r->speed;
      r->memory[0] = fx_clamp(ours, -M(18), M(18));
    }
    r->across = fx_clamp(r->memory[0] - sign * r->memory[1] * CM(320), -M(22), M(22));
    po_target = fx_clamp(r->memory[0] + sign * r->memory[1] * CM(520), -M(28), M(28));
    if (rival_warn(r->memory[1] > 0 ? WARN_RIGHT : WARN_LEFT, tells[stage])){
      r->memory[2] = 0;
      to(r, T_CROSS_OVER);
    }
    break;

  case T_CROSS_OVER:
    /* Controlled sharp dart across our lane (no runaway wall throw on the wide salt pan!). */
    r->warn = WARN_NONE;
    r->speed = r->memory[5];
    if (r->act_beats <= 10) r->car.push = sign * r->memory[1] * CM(26);
    r->across = fx_clamp(r->memory[0] + sign * r->memory[1] * CM(320), -M(24), M(24));
    po_target = fx_clamp(r->memory[0] - sign * r->memory[1] * CM(420), -M(28), M(28));
    if (r->gap != ROAD_FAR && fx_abs(r->gap) < M(5) && fx_abs(r->aside) < CM(290) && !po_hurt_cd){
      cable_sparks(r, 0x3DF);
      me_hurt();
      po_hurt_cd = 50;
      r->rest = rests[stage];
      to(r, T_FLANK);
      break;
    }
    if (r->act_beats == 30 && !r->memory[2]){
      /* Only an active brake-drop below Pim's pace punishes the scissors cross!
       * In stages 1 and 2, the twins execute a two-pass scissors combo: the first clean brake
       * forces their follow-up cross, and dodging the follow-up breaks their lamp! */
      if (r->gap != ROAD_FAR && r->gap < -M(5) && me.car.v < r->memory[5] - SPEED(5)){
        r->memory[2] = 1;
        if (stage >= 2 && !r->memory[7]){
          r->memory[7] = 1;
          r->rest = 24;
          to(r, T_FLANK);
          break;
        }
        r->memory[7] = 0;
        cable_sparks(r, 0x5EF);
        audio_effect(SFX_SHUNT_HIT, 210);
        rival_lose();
        break;
      }
    }
    if (r->act_beats > 42){
      r->rest = rests[stage];
      to(r, T_FLANK);
    }
    break;

  case T_WARN_RAM:
    /* High beam warning from behind: locks our current line before surging past. */
    r->speed = rival_keep(-16);
    if (r->act_beats == 1) r->memory[3] = fx_clamp(ours, -M(20), M(20));
    r->across = r->memory[3];
    po_target = fx_clamp(r->memory[3] + sign * M(10), -M(28), M(28));
    if (rival_warn(WARN_RAM, tells[stage])){
      r->memory[2] = 0;
      to(r, T_RAM);
      audio_effect(SFX_OVERDRIVE_ON, 220);
    }
    break;

  case T_RAM:
    r->warn = WARN_NONE;
    r->speed = SPEED(94);
    r->car.v = fx_max(r->car.v, fx_min(me.car.v + SPEED(18), SPEED(94)));
    r->across = r->memory[3];
    po_target = fx_clamp(r->memory[3] + sign * M(10), -M(28), M(28));
    if (r->gap != ROAD_FAR && fx_abs(r->gap) < CM(320) && fx_abs(r->aside) < CM(240) && !po_hurt_cd){
      me_hurt();
      po_hurt_cd = 40;
      r->rest = rests[stage];
      to(r, T_FLANK);
      break;
    }
    if (r->gap != ROAD_FAR && r->gap < -M(6) && !r->memory[2]){
      /* Clean sidestep: the surging twin shoots past wide into the loose salt and loses a lamp! */
      r->memory[2] = 1;
      if (fx_abs(ours - r->memory[3]) > CM(280)){
        cable_sparks(r, 0x5EF);
        rival_lose();
        break;
      }
    }
    if (r->act_beats > 95){
      r->rest = rests[stage];
      to(r, T_FLANK);
    }
    break;

  default:
    /* Shaken after losing a lamp: sprint ahead down the centre fairway so we chase them down! */
    r->warn = WARN_NONE;
    r->speed = r->act_beats < 36 ? fx_max(SPEED(26), me.car.v - SPEED(2)) : rival_keep(38);
    r->across = fx_toward(r->across, fx_clamp(ours - sign * M(6), -M(20), M(20)), SPEED(4));
    po_target = fx_clamp(ours + sign * M(6), -M(26), M(26));
    if (r->act_beats > flees[stage]) to(r, T_FLANK);
  }

  po_spd = r->speed;
  po_drive(r, po_target, po_spd);
}

void twins_hit(struct Rival* r){
  to(r, T_SHAKEN);
  r->rest = 42;
  /* rival.c speaks twins_start/_first/_two/_three/_last/_beaten; call twins_one when Po drops out. */
  if (r->lamps == 3) radio_tell("twins_one");
}

/* Draw Po's motorcycle and the taut glittering cable stretched between Pim and Po. */
void twins_draw(struct Rival* r, struct Frame* f){
  if (r->who != RIVAL_TWINS || r->phase == PHASE_GONE) return;
  if (!po_ready || r->phase == PHASE_WAITS){
    int back = fx_cos(r->car.course) < 0;
    int off = back ? -M(10) : M(10);
    int ax = fx_clamp(r->car.at.across + off, -r->car.lie.left_side + M(4), r->car.lie.right_side - M(4));
    car_place(&po, r->car.at.edge, r->car.at.along, ax, back);
    po.v = r->car.v;
    po_ready = 1;
  }

  /* Po's lamps: active while lamps > 3 (and blinking on warnings), dark once fallen. */
  unsigned po_lamps = 0;
  if (r->lamps > 3){
    po_lamps = PO_LAMP_HEAD_L | PO_LAMP_TAIL_L;
    if (r->warn && (g_beats >> 2 & 1)) po_lamps |= PO_LAMP_HEAD_L;
  }
  car_draw(f, &po, FIG_PO, po_lamps, -1);

  /* Extra visible warning halo on both bikes whenever a warning is burning. */
  if (r->phase == PHASE_DUEL && r->warn && (g_beats >> 2 & 1)){
    int wcol = r->warn == WARN_RAM ? 0xFFF : r->warn == WARN_DROP ? 0x4DF : 0x2AF;
    glow_add(f, r->car.lie.x, r->car.lie.y, r->car.lie.z + CM(115), 115, wcol, GLOW_ROUND, 1);
    if (r->lamps > 3)
      glow_add(f, po.lie.x, po.lie.y, po.lie.z + CM(115), 115, wcol, GLOW_ROUND, 1);
  }

  /* Taut glittering cable between Pim and Po while both twins are active in the duel. */
  if (r->phase == PHASE_DUEL && r->lamps > 3){
    int p0[3];
    int p1[3];
    p0[0] = r->car.lie.x; p0[1] = r->car.lie.y; p0[2] = r->car.lie.z + CM(72);
    p1[0] = po.lie.x;     p1[1] = po.lie.y;     p1[2] = po.lie.z + CM(72);
    int col = r->warn == WARN_DROP ? 0x6EF : (g_beats & 4 ? 0xEEF : 0xABD);
    /* Three segments with slight catenary sag so the steel wire reads crisply at any distance. */
    int q0[3];
    int q1[3];
    for (int s = 0; s < 3; ++s){
      for (int k = 0; k < 3; ++k){
        q0[k] = p0[k] + (p1[k] - p0[k]) * s / 3;
        q1[k] = p0[k] + (p1[k] - p0[k]) * (s + 1) / 3;
      }
      if (s == 1){ q0[2] -= CM(14); q1[2] -= CM(14); }
      else if (s == 0){ q1[2] -= CM(14); }
      else { q0[2] -= CM(14); }
      stroke_add(f, q0, q1, 14, col);
    }
    /* Travelling glint sliding along the taut wire. */
    int t = (g_beats * 7) % 16;
    int gx = p0[0] + (p1[0] - p0[0]) * t / 16;
    int gy = p0[1] + (p1[1] - p0[1]) * t / 16;
    int gz = p0[2] + (p1[2] - p0[2]) * t / 16 - CM(10);
    glow_add(f, gx, gy, gz, 46, 0xFFF, GLOW_ROUND, 1);
  }
}
