/* The test pilot uses the same predicted impact ring as a human pilot.
 * If a pass misses, fly clear for a few seconds before turning back. */
#include "bot_air.h"
#include "../../lump.h"

/* Approach level from either end of the valley. Moving targets supply
 * a velocity so the pilot can lead the impact by the falling time. */
static int bomb_run(int x, int y, int z, int vx, int vy, int arm, int* pressed){
  static int retreat;
  static int away_x, away_y;
  static int last;
  struct Bird* b = &me.bird;
  int far = fx_near_hypot(x-b->x,y-b->y);
  if (mission.since < 3 || g_ticks != last+1) retreat = 0;
  last = g_ticks;
  if (retreat > 0){
    --retreat;
    return bot_air_to(away_x,away_y,z,0);
  }
  if (arms.special[arms.which] != arm && arms.special[1-arms.which] == arm) *pressed |= IN_SWAP;
  int ticks = (far >> 16)*60/64;
  int tx = x+vx*ticks, ty = y+vy*ticks;
  int at[3];
  if (far < M(340) && !(*pressed & IN_SWAP) && arms.left[arms.which] && lump_aim(at)){
    int fall = fx_near_hypot(at[0]-b->x,at[1]-b->y) >> 16;
    int dx = x+vx*fall-at[0], dy = y+vy*fall-at[1];
    int radius = vx || vy ? 19 : 8;
    if (fx_near_hypot(dx,dy) < M(radius+bot_air_skill*3)) *pressed |= IN_DROP;
  }
  if (far < M(68) || (*pressed & IN_DROP)){
    retreat = 203;
    away_x = b->x+BYDIR(M(780),fx_cos(b->yaw));
    away_y = b->y+BYDIR(M(780),fx_sin(b->yaw));
  }
  return bot_air_to(tx,ty,z,IN_BRAKE);
}

/* Follow a marked armoured target. Guns suffice on the skimmers. */
static int manta(int* pressed){
  int d = M(8000), t = NONE;
  if (flyers_left(SIDE_FOE)){
    /* Cut away the screen before lining up the next pass. */
    for (int i = 1; i < TARGETS; ++i){
      struct Target* q = &g_target[i];
      if (q->hull && q->side == SIDE_FOE && (q->kind == KIND_DART || q->kind == KIND_SPARROW))
        return bot_air_attack(i,pressed);
    }
  }
  for (int i = 1; i < TARGETS; ++i){
    struct Target* q = &g_target[i];
    if (!q->hull || q->kind != KIND_SHIP || !(q->bits & TARGET_GOAL)) continue;
    int r = fx_near_hypot(q->x-me.bird.x,q->y-me.bird.y);
    if (r < d){ d = r; t = i; }
  }
  if (t == NONE) return 0;
  struct Target* q = &g_target[t];
  if (mission.phase == 1) return bot_air_attack(t,pressed);
  int arm = arms.special[0] == ARM_TORPEDO || arms.special[1] == ARM_TORPEDO ? ARM_TORPEDO : ARM_BOMBS;
  return bomb_run(q->x,q->y,HEIGHT_TO_FIX(g_sea)+M(49),q->vx,q->vy,arm,pressed);
}

/* Approach from the west so each trench continues down the grade. */
static int ditch(int* pressed){
  static int run;
  struct Bird* b = &me.bird;
  if (mission.since < 3 || b->x > M(3720)) run = 0;
  if (b->x < M(2660) && fx_abs(b->y-M(4000)) < M(130)) run = 1;
  if (!run) return bot_air_to(M(2520),M(4000),M(410),IN_BRAKE);
  if (arms.special[arms.which] != ARM_TORPEDO) *pressed |= IN_SWAP;
  int at[3];
  if (lump_aim(at) && fx_abs(at[1]-M(4000)) < M(18)){
    int x = at[0] >> 16;
    if ((x>=3090 && x<3096) || (x>=3290 && x<3296) || (x>=3490 && x<3496)) *pressed |= IN_DROP;
  }
  return bot_air_to(fx_max(M(3060),b->x+M(170)),M(4000),M(330),IN_BRAKE);
}

/* The marked segment from above: whoever trails the Centipede at its own
 * height hits only the last one of the line. After a pass climb away over
 * its back, then come down again from sixty metres. */
static int segments(int* pressed){
  static int past, last, prey;
  struct Bird* b = &me.bird;
  if (g_ticks != last+1) past = 0;
  last = g_ticks;
  int best = NONE, least = 1<<30;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* q = &g_target[i];
    if (!q->hull || q->kind != KIND_TRAIN || !(q->bits & TARGET_GOAL) || q->bits & (TARGET_CLOSED | TARGET_HIDDEN)) continue;
    int far = fx_near_hypot(q->x-b->x,q->y-b->y) - (i == prey ? M(200) : 0);
    if (far < least){ least = far; best = i; }
  }
  if (best == NONE) return bot_air_attack(NONE,pressed);
  prey = best;
  struct Target* q = &g_target[best];
  int far = fx_near_hypot(q->x-b->x,q->y-b->y);
  int off = fx_abs(fx_turn(b->yaw,fx_atan2(q->y-b->y,q->x-b->x)));
  if (far < M(70)) past = 1;
  if (far > M(330)) past = 0;
  if (past) return bot_air_to(b->x+BYDIR(M(400),fx_cos(b->yaw)),b->y+BYDIR(M(400),fx_sin(b->yaw)),q->z+M(85),0);
  if (arms.warned && arms.warned < 30 && arms.flares && !(g_ticks%(1+bot_air_skill*9))) *pressed |= IN_FLARE;
  if (off > DEGREES(30) || (far > M(260) && b->z < q->z+M(50))) return bot_air_to(q->x+q->vx*50,q->y+q->vy*50,q->z+M(75),off > DEGREES(60) ? IN_BRAKE : 0);
  return bot_air_attack(best,pressed);
}

/* Break off from normal gun pursuit while the lake is the objective. */
int bot_ground_mission(int* pressed){
  if (mission.number == 9 && mission.phase){
    int near = 0;
    for (int i = 1; i < TARGETS; ++i){
      struct Target* q = &g_target[i];
      if (q->hull && (q->kind == KIND_DART || q->kind == KIND_SPARROW) && q->side == SIDE_FOE && fx_near_hypot(q->x-me.bird.x,q->y-me.bird.y) < M(600)) near = 1;
    }
    if (!near) return segments(pressed);
  }
  if (mission.number == 6 && mission.phase == 1 && !goal_full(0)) return ditch(pressed);
  /* The green ring of the long day, whenever one hangs there and is worth the way: straight at it, and through it. */
  if (mission.number == 25 && hud.mark[0].x && (!flyers_left(SIDE_FOE) || g_target[TARGET_ME].hull < 50)){
    struct HudMark* m = &hud.mark[0];
    int far = fx_near_hypot(me.bird.x-M(m->x),me.bird.y-M(m->y)), off = fx_abs(fx_turn(me.bird.yaw,fx_atan2(M(m->y)-me.bird.y,M(m->x)-me.bird.x)));
    if (far < M(260) && off > DEGREES(40)) return bot_air_to(me.bird.x+BYDIR(M(400),fx_cos(me.bird.yaw)),me.bird.y+BYDIR(M(400),fx_sin(me.bird.yaw)),M(m->z),0);
    return bot_air_to(M(m->x),M(m->y),M(m->z),off > DEGREES(60) ? IN_BRAKE : 0);
  }
  if (mission.number == 14){
    if (mission.phase < 2 && !goal_full(0)){
      if (!mission.phase) return bomb_run(M(6920),M(3570),M(468),0,0,ARM_BOMBS,pressed);
      return bomb_run(M(6298),M(3305),M(441),0,0,ARM_BOMBS,pressed);
    }
    if (arms.special[arms.which] != ARM_MISSILES && arms.special[1-arms.which] == ARM_MISSILES) *pressed |= IN_SWAP;
    if (!flyers_left(SIDE_FOE)){
      for (int i = 1; i < TARGETS; ++i){
        struct Target* t = &g_target[i];
        if (t->kind == KIND_FRIEND && t->hull) return bot_air_to(t->x-M(220),t->y-M(230),t->z+M(155),0);
      }
    }
  }
  if (mission.number == 10) return manta(pressed);
  if (mission.number == 2 && !mission.phase && mission.since > 7*60){
    for (int i = 1; i < TARGETS; ++i){
      struct Target* q = &g_target[i];
      if (q->kind == KIND_FLAK && q->hull)
        return bomb_run(q->x,q->y,q->z+M(75),0,0,ARM_BOMBS,pressed);
    }
  }
  if (mission.number == 2 && mission.phase == 1 && !goal_full(0))
    return bomb_run(M(1802),M(4062),M(432),0,0,ARM_BOMBS,pressed);
  return bot_air_attack(NONE,pressed);
}
