/* Road reader (pace.h): scans ~2.5 seconds ahead along the road's Sample list
 * (following edge links across up to two junctions), classifies bends into
 * rally grades 1..6 plus tightens / opens / long / don't-cut / crest / jump /
 * ice / tunnel / bridge modifiers, calls audio_pace() in Lou's voice, and
 * renders the matching ICON_PACE_* icons on the glass.
 *
 * Bend geometry: each Sample stores `bend` in 1/16384 rad/m (positive turning
 * right along the edge, negated when driving backwards). Radius R = 16384 / |bend|:
 *   grade 1 (hairpin):   R <=  34 m  (|bend| >= 480)
 *   grade 2 (tight):     R <=  55 m  (|bend| >= 300)
 *   grade 3 (medium):    R <=  85 m  (|bend| >= 192)
 *   grade 4 (fast):      R <= 135 m  (|bend| >= 120)
 *   grade 5 (sweeping):  R <= 210 m  (|bend| >=  78)
 *   grade 6 (kink):      R <= 340 m  (|bend| >=  48) */
#include "pace.h"
#include "hud.h"
#include "icons.h"
#include "road.h"

#define SCAN_STEPS 36                /* 36 * 4 m = 144 m lookahead (~2.4 s at 60 m/s) */
#define CALL_HOLD 135                /* 2.25 s display time per sign */
#define CALL_COOLDOWN 68             /* minimum 1.13 s between consecutive spoken calls */

static int cur_dir;                  /* -1 left, 0 crest/jump/hazard, 1 right */
static int cur_grade;                /* 1..6 for bends, 0 for pure hazard */
static int cur_flags;                /* PACE_* bitmask from audio.h */
static int cur_extra;                /* extra ICON_PACE_* badge (LONG, ICE, TUNNEL, BRIDGE, CAUTION) */
static int cur_show;                 /* beats remaining on the glass */
static int cur_cool;                 /* cooldown beats before next spoken call */
static int last_edge;                /* suppress repeating the same bend twice */
static int last_at;                  /* sample index along last_edge of previous bend */
static int last_dir;
static int last_ice;                 /* cooldown for ice/tunnel alerts */

void pace_open(void){
  cur_dir = 0;
  cur_grade = 0;
  cur_flags = 0;
  cur_extra = 0;
  cur_show = 0;
  cur_cool = 0;
  last_edge = NONE;
  last_at = -100;
  last_dir = 0;
  last_ice = 0;
}


/* Convert peak |bend| (1/16384 rad/m) to rally grade 1 (hairpin) .. 6 (kink), or 0 straight. */
static int bend_grade(int peak){
  if (peak >= 480) return 1;
  if (peak >= 300) return 2;
  if (peak >= 192) return 3;
  if (peak >= 120) return 4;
  if (peak >= 78) return 5;
  if (peak >= 48) return 6;
  return 0;
}

/* Advance a forward-scanning Spot by one 4 m sample step across junctions.
 * Returns 1 if valid, 0 if the road ends. Updates cached *len on junction cross. */
static int step_spot(struct Spot* s, int* back, int* len){
  int step = *back ? -M(SAMPLE_M) : M(SAMPLE_M);
  s->along += step;
  if (s->along >= 0 && s->along <= *len) return 1;
  int crossed = road_cross(s);
  if (crossed < 0) return 0;
  if (crossed > 0){
    *back = fx_cos(s->yaw) < 0;
    *len = edge_length(s->edge);
  }
  return 1;
}

/* Read Sample at Spot s without integer division (SAMPLE_M == 4 -> shift 18). */
static struct Sample* sample_at(struct Spot* s){
  struct Edge* e = &g_region.edges[s->edge];
  int idx = s->along >> 18;
  if (idx < 0) idx = 0;
  else if (idx >= e->count) idx = e->count - 1;
  return &g_region.samples[e->first + idx];
}

void pace_beat(int active){
  if (cur_show > 0) cur_show--;
  if (cur_cool > 0) cur_cool--;
  if (last_ice > 0) last_ice--;
  if (!active || !g_region.head) return;
  /* Scan at 15 Hz (every 4th beat) to keep CPU cost negligible on the machine. */
  if ((g_ticks & 3) != 0) return;
  struct Car* c = &me.car;
  if (c->v < SPEED(10)) return;
  if (cur_cool > 0) return;

  /* Look ~2.5 seconds ahead (clamped to 40..144 m so slow hairpins still warn in time). */
  int spd_ms = fx_abs(c->v) * 60 >> 16;
  int look_m = fx_clamp(spd_ms * 5 / 2, 40, SCAN_STEPS * SAMPLE_M);
  int steps = fx_clamp(look_m >> 2, 10, SCAN_STEPS);
  int start_step = fx_max(steps >> 2, 3); /* skip the bend we are already inside */

  struct Spot s = c->at;
  int back = fx_cos(c->course) < 0;
  int cur_len = edge_length(s.edge);
  s.yaw = back ? ANGLE_HALF : 0;

  /* Walk ahead collecting bend profile, crests, jumps, drops, ice, tunnels. */
  int best_bend = 0;
  int best_dir = 0;
  int best_step = 0;
  int best_edge = s.edge;
  int best_idx = 0;
  int bend_len = 0;
  int first_half = 0;
  int second_half = 0;
  int has_drop_in = 0;
  int has_crest = 0;
  int has_jump = 0;
  int has_ice = 0;
  int has_tunnel = 0;
  int cur_ground = c->lie.sample ? c->lie.sample->ground : GROUND_ASPHALT;
  int cur_room = c->lie.sample ? c->lie.sample->room : ROOM_OPEN;

  for (int i = 1; i <= steps; i++){
    if (!step_spot(&s, &back, &cur_len)) break;
    if (i < start_step) continue;
    struct Sample* sp = sample_at(&s);

    /* Signed bend in our direction of travel: positive = right, negative = left. */
    int b = back ? -sp->bend : sp->bend;
    int ab = fx_abs(b);
    if (ab >= 48){
      int dir = b > 0 ? 1 : -1;
      if (best_dir == 0 || dir == best_dir){
        if (ab > best_bend){
          best_bend = ab;
          best_dir = dir;
          best_step = i;
          best_edge = s.edge;
          best_idx = s.along >> 18;
        }
        bend_len++;
        if (bend_len <= 6) first_half = fx_max(first_half, ab);
        else second_half = fx_max(second_half, ab);
        /* Inner side is a drop -> don't cut! */
        int inner_side = (dir > 0) ? (back ? sp->side_left : sp->side_right)
                                   : (back ? sp->side_right : sp->side_left);
        if (inner_side == SIDE_DROP || inner_side == SIDE_WATER) has_drop_in = 1;
      }
    }

    /* Negative lift means the road pitches down over a crest (throws car airborne). */
    if (sp->lift < -110) has_crest = 1;
    if (sp->ground == GROUND_NOTHING || sp->lift < -260) has_jump = 1;
    if (sp->ground == GROUND_ICE && cur_ground != GROUND_ICE) has_ice = 1;
    if (sp->room == ROOM_TUNNEL && cur_room != ROOM_TUNNEL) has_tunnel = 1;
  }

  int grade = bend_grade(best_bend);
  if (grade > 0){
    /* Avoid re-calling the exact same bend while approaching it. */
    if (best_edge == last_edge && best_dir == last_dir && fx_abs(best_idx - last_at) < 18) return;

    int flags = 0;
    int extra = 0;
    if (bend_len >= 10 && second_half > first_half + 70) flags |= PACE_TIGHTENS;
    else if (bend_len >= 10 && first_half > second_half + 70) flags |= PACE_OPENS;
    if (has_drop_in && grade <= 4) flags |= PACE_DONT_CUT;
    if (has_crest) flags |= PACE_OVER_CREST;
    if (has_jump) flags |= PACE_JUMP;

    if (flags & PACE_TIGHTENS) extra = ICON_PACE_TIGHTENS;
    else if (flags & PACE_DONT_CUT) extra = ICON_PACE_DONT_CUT;
    else if (flags & PACE_JUMP) extra = ICON_PACE_JUMP;
    else if (flags & PACE_OVER_CREST) extra = ICON_PACE_CREST;
    else if (bend_len >= 14) extra = ICON_PACE_LONG;
    else if (flags & PACE_OPENS) extra = ICON_PACE_OPENS;
    else if (has_ice) extra = ICON_PACE_ICE;
    else if (has_tunnel) extra = ICON_PACE_TUNNEL;

    cur_dir = best_dir;
    cur_grade = grade;
    cur_flags = flags;
    cur_extra = extra;
    cur_show = CALL_HOLD;
    cur_cool = CALL_COOLDOWN;
    last_edge = best_edge;
    last_at = best_idx;
    last_dir = best_dir;
    (void)best_step;
    audio_pace(best_dir > 0 ? PACE_RIGHT : PACE_LEFT, grade, flags);
    return;
  }

  /* Straight ahead: still warn for jumps, blind crests, sudden ice, or tunnels. */
  if (has_jump && last_ice <= 0){
    cur_dir = 0;
    cur_grade = 0;
    cur_flags = PACE_JUMP;
    cur_extra = ICON_PACE_JUMP;
    cur_show = CALL_HOLD;
    cur_cool = CALL_COOLDOWN;
    last_ice = 140;
    audio_pace(PACE_CREST, 3, PACE_JUMP);
  } else if (has_crest && last_ice <= 0){
    cur_dir = 0;
    cur_grade = 0;
    cur_flags = PACE_OVER_CREST;
    cur_extra = ICON_PACE_CREST;
    cur_show = CALL_HOLD;
    cur_cool = CALL_COOLDOWN;
    last_ice = 140;
    audio_pace(PACE_CREST, 4, PACE_OVER_CREST);
  } else if (has_ice && last_ice <= 0){
    cur_dir = 0;
    cur_grade = 0;
    cur_flags = 0;
    cur_extra = ICON_PACE_ICE;
    cur_show = CALL_HOLD;
    cur_cool = CALL_COOLDOWN;
    last_ice = 180;
    audio_pace(PACE_CREST, 3, PACE_DONT_CUT);
  } else if (has_tunnel && last_ice <= 0){
    cur_dir = 0;
    cur_grade = 0;
    cur_flags = 0;
    cur_extra = ICON_PACE_TUNNEL;
    cur_show = CALL_HOLD;
    cur_cool = CALL_COOLDOWN;
    last_ice = 180;
  }
}

void pace_draw(struct Frame* f){
  if (cur_show <= 0 || me.scene) return;
  int fade = cur_show < 16 ? 16 - cur_show : 0;
  int y = 26;
  int main_icon = 0;
  if (cur_grade >= 1 && cur_grade <= 6){
    main_icon = (cur_dir < 0 ? ICON_PACE_LEFT_1 : ICON_PACE_RIGHT_1) + (cur_grade - 1);
  } else if (cur_extra){
    main_icon = cur_extra;
  }
  if (!main_icon) return;

  if (cur_grade > 0 && cur_extra){
    /* Two 24 x 18 signs centred cleanly at the top of the windscreen. */
    int x0 = VIEW_W / 2 - 26;
    hud_dim(f, x0 - 3, y - 2, 58, 22, fade + 8);
    hud_icon(f, main_icon, x0, y, fade);
    hud_icon(f, cur_extra, x0 + 28, y, fade);
  } else {
    int x0 = VIEW_W / 2 - 12;
    hud_dim(f, x0 - 3, y - 2, 30, 22, fade + 8);
    hud_icon(f, main_icon, x0, y, fade);
  }
}
