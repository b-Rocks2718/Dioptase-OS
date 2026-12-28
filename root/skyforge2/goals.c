/* The colour of a goal. Whoever wears it (TARGET_GOAL: yellow marks, on the edge of the picture as well) counts for a goal that
 * is shown, and nobody else does: this file gives it to all of a kind at once, for missions in which every one of them
 * counts. The script player checks the rule (tools/host/play.c).
 * And the look back at what has been reached. */
#include "mission.h"

void goal_mark(int kind, int on){
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side != SIDE_FOE || t->kind != kind) continue;
    if (on) t->bits |= TARGET_GOAL;
    else t->bits &= ~TARGET_GOAL;
  }
}

int mission_sees(int x, int y, int z){
  struct Bird* b = &me.bird;
  int dx = M(x) - b->x, dy = M(y) - b->y, high = b->z + M(20), dz = M(z) - high;
  int steps = fx_clamp(fx_near_hypot(dx, dy) / M(40), 2, 40);
  for (int k = 1; k < steps - 1; ++k) if (land_ground(b->x + dx / steps * k, b->y + dy / steps * k) > high + dz / steps * k) return 0;
  return 1;
}

#define DEED_BEATS 120
#define DEED_GAP 3600                /* a minute: more often it is no longer a feast but a nuisance */
#define DEED_FAR 1400                /* metres: farther off one would see little of it */
int mission_deed(int x, int y, int z){
  static int last;                   /* the beat of the mission at which we looked back, plus one; 0: not yet */
  static int whose;                  /* and which mission that was */
  struct Bird* b = &me.bird;
  if (whose != mission.number || mission.beats + 1 < last) last = 0;
  whose = mission.number;
  if (last && mission.beats < last + DEED_GAP) return 0;
  if (me.leads || me.falling || mission.over || scene_runs()) return 0;
  int dx = M(x) - b->x, dy = M(y) - b->y;
  if (fx_near_hypot(dx, dy) > M(DEED_FAR) || fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx))) < DEGREES(35) || !mission_sees(x, y, z)) return 0;
  mission_watch(x, y, z, DEED_BEATS);
  last = mission.beats + 1;
  return 1;
}
