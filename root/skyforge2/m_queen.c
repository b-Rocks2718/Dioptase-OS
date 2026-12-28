/* Mission 20, THE QUEEN: three-stage boss battle over the Cryo Spires coolant basin
 * against the Thorn hive queen, tuned for 90 m/s jet combat with guns, swarm, and bombs.
 *
 *   Phase 0: Stir the coolant basin (skim, bomb, or thin her diving drones) to draw the
 *            Queen down to drink, then land 3 hits while she is open.
 *   Phase 1: Knock down her hanging hive clutch (bomb it for the direct-bomb bonus,
 *            or blast it loose with guns/swarm) and land 3 hits.
 *   Phase 2: Evade her solar lance beam using shade or altitude and hit her while she
 *            hangs aiming; defeating her unlocks the Sun Lance (ARM_LANCE). */
#include "mission.h"
#include "giant.h"
#include "queen.h"

#define QUEEN_BASIN_X 1810
#define QUEEN_BASIN_Y 7660
#define QUEEN_BASIN_Z 412
#define QUEEN_CLUTCH_X 1902
#define QUEEN_CLUTCH_Y 7718
#define QUEEN_CLUTCH_Z 456

static int ending;                   /* 1 while the victory scene plays before mission_won() */
static int clutch_noted;             /* 1 once Phase 1 clutch collapse radio line has played */

/* Wakes the Queen at the stage matching the current checkpoint phase. */
void queen_m_open(void){
  mission.middle[0] = QUEEN_BASIN_X;
  mission.middle[1] = QUEEN_BASIN_Y;
  mission.far = 2300;
  ending = 0;
  clutch_noted = 0;
  giant_wake(GIANT_QUEEN);
  if (mission.phase > 0) queen_set_stage(mission.phase);
}

/* One bar for all three stages: as many parts as they take hits together. */
static void boss_bar(void){
  if (g_giant.over || ending){
    mission_bar(NULL, 0);
    return;
  }
  int whole = 0, left = g_giant.hits;
  for (int i = 0; i < 3; ++i){
    whole += g_queen_needs[i];
    if (i > g_giant.stage) left += g_queen_needs[i];
  }
  mission_bar("THE QUEEN", fx_clamp(left, 0, whole) * 256 / whole);
}

/* Launch a short victory shot circling the Queen rising over the cryo basin. */
static void start_victory_scene(void){
  struct Shot s;
  shot_round(&s, M(QUEEN_BASIN_X), M(QUEEN_BASIN_Y), M(470), DEGREES(230), DEGREES(75), 185, 65, 200);
  scene_play(&s, 1, NULL);
  ending = 1;
}

/* Her stages are the phases: each is won when she goes on to the next one. */
void queen_m_beat(void){
  struct QueenInfo qi;
  queen_info(&qi);
  boss_bar();

  if (ending){
    queen_falls();
    if (!scene_runs()) mission_won();
    return;
  }

  /* If the giant is asleep mid-mission, wake it cleanly at the active phase. */
  if (g_giant.who != GIANT_QUEEN && !g_giant.over){
    giant_wake(GIANT_QUEEN);
    queen_set_stage(mission.phase);
    return;
  }

  /* The Thorn want her dead as well, and us: she bites them as gladly as us. */
  if (EVERY(21) && !AT(0) && !g_giant.over && flyers_left(SIDE_FOE) < 2){
    int west = mission.since / (21 * 60) & 1;
    int x = west ? 1150 : 2450, y = west ? 7450 : 7900;
    flyer_squad(KIND_SPARROW, SIDE_FOE, g_skill < 110 ? 1 : 2, x, y, mission_over(x, y, 170), DEGREES(west ? 20 : 200), ORDER_FREE, NONE, NULL);
  }
  if (mission.phase == 0){
    if (AT(0)){
      mission_start(1500, 7100, 160, 60);
      goal_set(0, "HITS", g_queen_needs[0]);
      mission_mark(0, QUEEN_BASIN_X, QUEEN_BASIN_Y, QUEEN_BASIN_Z, "POOL");
      say(HUD_HERON, "HIVE QUEEN OVER THE COOLANT POOL.\nFLY LOW OVER IT. THAT DRAWS HER DOWN.");
    }
    if (AT(11)) say(HUD_MAGPIE, "OR THIN OUT HER DRONES.\nSTRIKE WHEN SHE DROPS TO FEED.");
    int landed = g_giant.stage >= 1 ? g_queen_needs[0] : g_queen_needs[0] - g_giant.hits;
    goal_count(0, landed);
    if (g_giant.stage >= 1){
      mission_points(400, "STAGE 1");
      mission_next();
    }
  } else if (mission.phase == 1){
    if (AT(0)){
      clutch_noted = 0;
      mission_start(1480, 7450, 155, 25);
      goal_set(0, "HIVE CLUTCH", 1);
      goal_set(1, "HITS", g_queen_needs[1]);
      mission_mark(0, QUEEN_CLUTCH_X, QUEEN_CLUTCH_Y, QUEEN_CLUTCH_Z, "CLUTCH");
      mission_shout("STAGE 2");
      say(HUD_HERON, "HER CLUTCH HANGS OVER THE POOL.\nDESTROY IT TO FORCE HER DOWN.");
    }
    if (AT(12) && !qi.nest_fallen) say(HUD_MAGPIE, "ONE BOMB TAKES THE WHOLE CLUTCH.\nDROP IT RIGHT FOR A BONUS.");
    if (qi.nest_fallen && !clutch_noted){
      clutch_noted = 1;
      goal_count(0, 1);
      mission_mark(0, QUEEN_BASIN_X, QUEEN_BASIN_Y, QUEEN_BASIN_Z, "POOL");
      if (queen_nest_by_bomb()){
        mission.bonus = 1;
        mission_points(600, "DIRECT BOMB");
        say_now(HUD_MAGPIE, "DIRECT HIT. SHE IS EXPOSED.");
      } else {
        mission.bonus = -1;
        say_now(HUD_MAGPIE, "CLUTCH DOWN. TAKE HER NOW.");
      }
    }
    int landed = g_giant.stage >= 2 ? g_queen_needs[1] : g_queen_needs[1] - g_giant.hits;
    goal_count(1, landed);
    if (g_giant.stage >= 2){
      mission_points(500, "STAGE 2");
      mission_next();
    }
  } else {
    if (AT(0)){
      mission_start(1460, 7640, 175, 10);
      goal_set(0, "HITS", g_queen_needs[2]);
      mission_shout("STAGE 3");
      say(HUD_MAGPIE, "SOLAR LENS UP. STAY OFF THE BEAM.\nHIT HER WHILE SHE HOLDS AIM.");
    }
    if (AT(12) && !g_giant.over) say(HUD_WREN, "SHADOW BREAKS HER FOCUS.\nUSE COVER OR CLIMB ABOVE THE BEAM.");
    int landed = g_giant.over ? g_queen_needs[2] : g_queen_needs[2] - g_giant.hits;
    if (!g_giant.over && !(mission.since & 3)) mission_mark(0, g_giant.x >> 16, g_giant.y >> 16, (g_giant.z >> 16) + 14, "QUEEN");
    goal_count(0, landed);
    if (g_giant.over){
      mission_mark(0, 0, 0, 0, NULL);
      say_now(HUD_HERON, "QUEEN DOWN. LENS RECOVERED.\nGOOD FLYING, MARTIN.");
      start_victory_scene();
    }
  }
}

/* The Queen, her nest and her workers are drawn by queen.c. */
void queen_m_draw(struct Frame* f){ (void)f; }
