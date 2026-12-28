/* A keyboard pilot for the climb. The only navigation input is the
 * next gate shown on screen. The usual combat pilot takes over after
 * the climb, extending past an eye to get another clean approach. */
#include "bot_air.h"

/* Aim a little off centre on the less accurate settings. Keep firing
 * chances during the climb separate from the pilot's turn decisions. */
int bot_mission_a3(int* pressed){
  static int extend;
  struct Bird* b = &me.bird;
  if (!mission.since) extend = 0;
  /* Once the guns are gone only a careful one goes back for the rings that he has left out. */
  if (mission.phase < 2 && hud.mark[0].x && (bot_air_skill == BOT_CAREFUL || !mission.phase || !goal_full(0))){
    int x = M(hud.mark[0].x);
    int y = M(hud.mark[0].y)+fx_sin(g_ticks*97)*86*bot_air_skill;
    int z = M(hud.mark[0].z)+fx_cos(g_ticks*68)*60*bot_air_skill;
    if (arms.warned && arms.flares && bot_air_skill < BOT_CARELESS) *pressed |= IN_FLARE;
    if (fx_hypot3(x-b->x,y-b->y,z-b->z) < M(45)) return 0;
    return bot_air_to(x,y,z,mission.phase ? IN_FIRE : 0);
  }
  if (mission.phase >= 2){
    if (extend > 0){
      --extend;
      return IN_PUSH | (b->climb < DEGREES(mission.phase == 3 ? -9 : 4) ? IN_UP : IN_DOWN);
    }
    for (int i = 1; i < TARGETS; ++i){
      struct Target* t = g_target+i;
      if (t->kind != KIND_AIRSHIP || !t->hull) continue;
      if (fx_hypot3(t->x-b->x,t->y-b->y,t->z-b->z) < M(75)) extend = 112;
    }
  }
  return bot_air_attack(NONE,pressed);
}
