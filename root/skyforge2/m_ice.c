/* Mission 18, ICE BLOCK: Cryo Spires glacial fuel store and ice-dam flood assault.
 * Showcases the Sun Lance (ARM_LANCE): burns Thorn wings straight ahead and melts
 * glacial ice into real flowing water, but only in direct sunlight (clouds and the
 * dark night silence it).
 *
 *   Phase 0: Thaw three clutches that are frozen in with the Lance, destroy them and their Thornling patrol.
 *   Phase 1: Melt the W4 East Ice Dam (2040, 6800) with ARM_LANCE so the glacial lake
 *            pours down the eastern valley and sweeps the Thorn fuel camp away (HOW_FLOOD).
 *   Phase 2: Destroy two bunkers and a clutch at the Ice Block, and the Thorn in the air over it.
 *   Bonus:   Sweep the valley camp with the glacial flood (>= 4 HOW_FLOOD kills). */
#include "mission.h"
#include "glass.h"
#include "land_load.h"
#include "spark.h"

#define DAM_X 2040
#define DAM_Y 6800
#define DAM_Z 432
#define LAKE_X 1900
#define LAKE_Y 6900
#define BLOCK_X 1460
#define BLOCK_Y 7360
#define BONUS_FLOOD_KILLS 4

static int goal_ground[8];           /* unit indices for current phase's ground goals */
static int n_ground;
static int ground_need;
static int air_need;
static int ground_down;
static int air_down;
static int dam_melted;               /* 1 once meltwater pours past the East Ice Dam */
static int wave2_sent;               /* 1 once the reinforcements of this phase are there */
static int flood_kills;              /* camp units swept away by HOW_FLOOD */
static int shade_warned;             /* 1 once radio warned about firing Lance in shade */
static int ending;                   /* 1 during victory scene */

/* Nothing gets at the three clutches of the first act before the beam has rested on their ice for a while. */
#define CLUTCHES 3
#define THAWS 36                     /* beats of the beam for one */
static int ice[CLUTCHES];            /* beats of the beam that each still takes, 0: it is out */

static void thaw(void){
  for (int i = 0; i < CLUTCHES; ++i){
    int t = ice[i] ? unit_target(goal_ground[i]) : NONE;
    if (t == NONE) continue;
    struct Target* q = &g_target[t];
    if (!glass_touches(q)) continue;
    if (ice[i] % 3 == 0) spark_new(q->x + spark_about(M(9)), q->y + spark_about(M(9)), q->z + M(4), spark_about(4000), spark_about(4000), PER_BEAT(700), 60, 1100, 0xFFE, SPARK_PUFF);
    if (--ice[i]) continue;
    q->bits &= ~TARGET_CLOSED;
    spark_burst(q->x, q->y, q->z + M(5), PER_BEAT(2600), 26, 60, 300, 0xFEB, SPARK_GRAIN);
    audio_effect(SFX_GIANT_GLASS_NOTE, 230);
    mission_points(150, "THAWED");
  }
}

/* Slabs of ice stand round a clutch that is frozen in and sink as they melt. */
#define SLABS 11
static void slabs(struct Frame* f, struct Target* q, int left){
  if (!in_sight(f, q->x, q->y, q->z, M(50), NULL)) return;
  int floor = land_surface(q->x, q->y);
  for (int k = 0; k < SLABS; ++k){
    int a = k * ANGLE_TURN / SLABS + DEGREES(11), foot[3], tip[3];
    int wide = 25 + k * 5 % 6, high = (24 + k * 7 % 13) * left / THAWS;
    foot[0] = q->x + BYDIR(M(wide), fx_cos(a));
    foot[1] = q->y + BYDIR(M(wide), fx_sin(a));
    foot[2] = floor - M(1);
    tip[0] = q->x + BYDIR(M(wide - 11), fx_cos(a));
    tip[1] = q->y + BYDIR(M(wide - 11), fx_sin(a));
    tip[2] = floor + M(high);
    stroke_add(f, foot, tip, 2100, 900, k % 3 ? 0xFE9 : 0xFC6, STROKE_LIT);
  }
}

/* Add a spring at the W4 breach throat so melting the ice dam unleashes a roaring torrent. */
static void wake_glacial_spring(void){
  if (g_springs >= SPRINGS_MAX) return;
  for (int i = 0; i < g_springs; ++i){
    if (fx_abs(g_spring[i].x - 2050 / CELL_M) < 8 && fx_abs(g_spring[i].y - 6800 / CELL_M) < 8){
      g_spring[i].rate = 115;
      g_spring[i].stage = 0;
      g_spring[i].level = HEIGHT(424);
      return;
    }
  }
  struct Spring* s = &g_spring[g_springs++];
  s->x = (short)(2050 / CELL_M);
  s->y = (short)(6800 / CELL_M);
  s->rate = 115;
  s->from = 4;
  s->stage = 0;
  s->level = HEIGHT(424);
}

/* Burst the weakened ice dam open along the W4a saddle once the Lance melts a notch. */
static void burst_ice_dam(void){
  int x0 = 1956 / CELL_M, x1 = 2120 / CELL_M;
  int y0 = 6764 / CELL_M, y1 = 6864 / CELL_M;
  for (int cy = y0; cy <= y1; ++cy){
    int wy = cy * CELL_M + 2;
    for (int cx = x0; cx <= x1; ++cx){
      int wx = cx * CELL_M + 2;
      /* Line from W4 lake (1960, 6852) through dam crest (2040, 6800) to valley (2120, 6790). */
      int t = fx_clamp((wx - 1960) * 256 / 160, 0, 256);
      int ly = 6852 - (62 * t >> 8);
      int dy = fx_abs(wy - ly);
      if (dy > 26) continue;
      int at = LAND_AT(cx, cy);
      int want = HEIGHT(406 + dy / 4);
      if (g_ground[at] > want){
        g_ground[at] = (unsigned short)want;
        g_water[at] = (unsigned short)fx_max(g_water[at], HEIGHT(420) - want);
        g_from[at] = FROM_WATER(4);
        g_cover[at] = COVER_DAMP;
        g_damp[at] = 255;
      }
    }
  }
  wake_glacial_spring();
  land_changed(x0, y0, x1, y1);
  land_dirty(x0, y0, x1, y1);
  water_wake(x0, y0, x1, y1);
  audio_effect(SFX_WALL_BREAK, 255);
  fx_burst(BLAST_LARGE, M(DAM_X), M(DAM_Y), M(DAM_Z), 0, 0, 0);
  spark_burst(M(DAM_X), M(DAM_Y), M(DAM_Z), PER_BEAT(2400), 34, 65, 240, 0xFFE, SPARK_SPRAY);
}

/* Spawn one ground objective unit, mark it TARGET_GOAL, and track it for HUD marks. */
static int add_ground_goal(int kind, int variant, int x, int y, int yaw, int fire){
  int u = unit_new(kind, SIDE_FOE, variant, M(x), M(y), DEGREES(yaw));
  if (u != NONE){
    unit_fire(u, fire);
    int t = unit_target(u);
    if (t != NONE) g_target[t].bits |= TARGET_GOAL;
    if (n_ground < 8) goal_ground[n_ground++] = u;
  }
  return u;
}

/* Spawn a squad of Thorn aircraft marked as phase objectives; returns count created. */
static int add_air_squad(int kind, int n, int x, int y, int above, int yaw, int order){
  int out[8];
  int made = flyer_squad(kind, SIDE_FOE, n, x, y, mission_over(x, y, above), DEGREES(yaw), order, NONE, out);
  for (int i = 0; i < made; ++i){
    int t = flyer_target(out[i]);
    if (t != NONE) g_target[t].bits |= TARGET_GOAL;
  }
  return made;
}

/* Marks on the ground objectives that still stand, from this slot to the last; slots that are left over are cleared. */
static void update_ground_marks(int first_slot, char* label){
  int slot = first_slot;
  for (int i = 0; i < n_ground && slot < HUD_MARKS; ++i){
    int t = unit_target(goal_ground[i]);
    if (t != NONE){
      mission_mark(slot++, g_target[t].x >> 16, g_target[t].y >> 16, (g_target[t].z >> 16) + 12, label);
    }
  }
  while (slot < HUD_MARKS) mission_mark(slot++, 0, 0, 0, NULL);
}

/* Tally kills for current phase and count glacial flood kills for the bonus goal. */
static void tally_events(void){
  for (int i = 0; i < g_events; ++i){
    struct Event* e = &g_event[i];
    if (e->what != EVENT_DOWN || e->a <= TARGET_ME) continue;
    if (g_target[e->a].side != SIDE_FOE) continue;
    if (e->kind == KIND_DEPOT || e->kind == KIND_BUNKER || e->kind == KIND_TANK || e->kind == KIND_TRUCK){
      ++ground_down;
      if (e->how == HOW_FLOOD){
        dare_count(++flood_kills, BONUS_FLOOD_KILLS);
        if (flood_kills == 1) mission_deed(e->x >> 16, e->y >> 16, e->z >> 16);
        if (flood_kills == BONUS_FLOOD_KILLS && mission.bonus == 0){
          mission.bonus = 1;
          mission_points(900, "GLACIAL FLOOD");
          say_now(HUD_HERON, "THE RIVER SWEPT THEIR CAMP AWAY.\nCLEAN WORK, MARTIN.");
        }
      }
    } else if (e->kind == KIND_SPARROW || e->kind == KIND_DART || e->kind == KIND_KETTLE){
      ++air_down;
    }
  }
}

/* The first run is to have the sun: of four ways to the clutches the one with the least shade on it, by the clouds of the day. */
static void comes_from(void){
  static short from[4][3] = {{1830, 7860, 268}, {1200, 7000, 5}, {1800, 6450, 88}, {2400, 6830, 155}};
  int best = 0, least = 99;
  for (int i = 0; i < 4; ++i){
    int dark = 0;
    for (int k = 1; k <= 8; ++k){
      int x = M(from[i][0]) + M(1815 - from[i][0]) / 8 * k, y = M(from[i][1]) + M(7085 - from[i][1]) / 8 * k;
      if (!glass_in_sun(x, y, land_surface(x, y) + M(170 - k * 16))) ++dark;
    }
    if (dark < least){
      least = dark;
      best = i;
    }
  }
  mission_start(from[best][0], from[best][1], 150, from[best][2]);
}

/* The land is as it was at the last checkpoint. Only the first phase looks for the way that lies in the sun. */
void ice_m_open(void){
  mission.middle[0] = 1980;
  mission.middle[1] = 7020;
  mission.far = 2500;
  n_ground = 0;
  ground_need = air_need = 0;
  ground_down = air_down = 0;
  dam_melted = 0;
  wave2_sent = 0;
  ending = 0;
  if (mission.phase == 0){
    flood_kills = 0;
    shade_warned = 0;
    comes_from();
  }
  int wing = flyer_new(KIND_WING, SIDE_US, 2180, 6960, mission_over(2180, 6960, 165), DEGREES(150));
  if (wing != NONE){
    flyer_name(wing, NAME_MAGPIE);
    flyer_order(wing, ORDER_KEEP, NONE, 1);
  }
}

/* Clutches in the ice, the dam and the camp below it, the camp at the Ice Block, then a last look. */
void ice_m_beat(void){
  if (ending){
    if (!scene_runs()) mission_won();
    return;
  }

  tally_events();

  /* Warn once when the pilot tries to fire the Sun Lance inside shadow or clouds. */
  if (!shade_warned && glass_shaded()){
    shade_warned = 1;
    say(HUD_WREN, "NO SUN HERE. THE LANCE NEEDS IT.\nLEAVE THE SHADOW.");
  }

  if (mission.phase == 0){
    if (AT(0)){
      n_ground = 0;
      ground_down = air_down = 0;
      wave2_sent = 0;
      add_ground_goal(KIND_DEPOT, 1, 1815, 7085, 330, 0);
      add_ground_goal(KIND_DEPOT, 1, 1775, 7185, 330, 0);
      add_ground_goal(KIND_DEPOT, 1, 1855, 7235, 310, 0);
      for (int i = 0; i < CLUTCHES; ++i){
        int t = i < n_ground ? unit_target(goal_ground[i]) : NONE;
        ice[i] = t == NONE ? 0 : THAWS;
        if (t != NONE) g_target[t].bits |= TARGET_CLOSED;
      }
      ground_need = n_ground;
      air_need = add_air_squad(KIND_SPARROW, 3, 1720, 7220, 170, 325, ORDER_FREE);
      goal_set(0, "CRYO CLUTCHES", ground_need);
      goal_set(1, "THORN CRAFT", air_need + 3);
      say(HUD_HERON, "FUEL STORE SEALED IN CRYO ICE.\nUSE THE LANCE. IT NEEDS SUN.");
    }
    if (AT(6)) say(HUD_MAGPIE, "HOLD F IN DIRECT SUN TO BURN.\nCLOUDS AND SHADOW CUT THE BEAM.");
    thaw();
    if (!wave2_sent && (ground_down >= 1 || air_down >= 2)){
      wave2_sent = 1;
      air_need += add_air_squad(KIND_SPARROW, 3, 1600, 7380, 195, 330, ORDER_FREE);
      goal_set(1, "THORN CRAFT", air_need);
    }
    /* Nobody is left alone with the ice for long. */
    if (EVERY(24) && wave2_sent && goal_full(1) && flyers_left(SIDE_FOE) < 2) flyer_squad(KIND_SPARROW, SIDE_FOE, 2, 1600, 7380, mission_over(1600, 7380, 210), DEGREES(330), ORDER_FREE, NONE, NULL);
    update_ground_marks(0, "CLUTCH");
    goal_count(0, ground_down);
    goal_count(1, air_down);
    if (wave2_sent && goal_full(0) && goal_full(1)){
      mission_points(400, "OUTPOST CLEARED");
      mission_next();
    }
  } else if (mission.phase == 1){
    if (AT(0)){
      n_ground = 0;
      ground_down = air_down = 0;
      dam_melted = 0;
      wave2_sent = 0;
      mission_start(2380, 6820, 155, 190);
      mission_shout("MELT THE DAM");
      /* Valley fuel camp aligned tightly along the flood bed right below W4 East Dam. */
      add_ground_goal(KIND_TRUCK, 0, 2135, 6790, 0, 0);
      add_ground_goal(KIND_TANK, 0, 2170, 6786, 0, 0);
      add_ground_goal(KIND_TRUCK, 0, 2205, 6782, 0, 0);
      add_ground_goal(KIND_TANK, 0, 2240, 6778, 0, 0);
      add_ground_goal(KIND_TRUCK, 0, 2275, 6775, 0, 0);
      add_ground_goal(KIND_TANK, 0, 2310, 6772, 0, 0);
      ground_need = n_ground;
      air_need = add_air_squad(KIND_SPARROW, 2, 2060, 7040, 195, 260, ORDER_FREE);
      goal_set(0, "MELT ICE DAM", 1);
      goal_set(1, "VALLEY CAMP", ground_need);
      mission_mark(0, DAM_X, DAM_Y, DAM_Z, "ICE DAM");
      say(HUD_HERON, "ICE DAM HOLDS THE GLACIAL LAKE.\nMELT IT TO FLOOD THEIR CAMP.");
    }
    if (AT(11) && !dam_melted) say(HUD_MAGPIE, "SWEEP THE LANCE OVER THE ICE.\nFLOOD THE CAMP FOR A BONUS.");
    /* Once the Sun Lance melts a real notch into the ice dam, water bursts it wide open
     * and triggers a Thorn air counterattack while the glacial flood sweeps the valley. */
    if (!dam_melted && g_ticks % 10 == 0){
      int melted = 0;
      for (int ox = -24; ox <= 24; ox += 8){
        for (int oy = -16; oy <= 16; oy += 8){
          int at = land_at((DAM_X + ox) / CELL_M, (DAM_Y + oy) / CELL_M);
          if (g_ground[at] < HEIGHT(425)) melted = 1;
        }
      }
      int w1 = g_water[land_at(2110 / CELL_M, 6792 / CELL_M)];
      if (melted || w1 >= HEIGHT(1)){
        dam_melted = 1;
        burst_ice_dam();
        goal_count(0, 1);
        mission_mark(0, 0, 0, 0, NULL);
        mission_points(500, "DAM BREACHED");
        air_need += add_air_squad(KIND_SPARROW, 5, 2580, 7040, 210, 210, ORDER_FREE);
        goal_set(2, "COUNTERATTACK", air_need);
        say_now(HUD_MAGPIE, "ICE DAM CRACKED. RIVER IS ROLLING.\nTHORN COUNTERATTACK INBOUND.");
      }
    }
    if (!dam_melted){
      mission_mark(0, DAM_X, DAM_Y, DAM_Z, "ICE DAM");
      update_ground_marks(1, "CAMP");
    } else {
      update_ground_marks(0, "CAMP");
      goal_count(2, air_down);
    }
    /* Ambient icy shimmer on the dam until breached. */
    if (!dam_melted && g_ticks % 10 == 0)
      spark_new(M(DAM_X) + spark_about(M(18)), M(DAM_Y) + spark_about(M(18)), M(DAM_Z),
                0, 0, PER_BEAT(450), 36, 160, 0xFFE, SPARK_LIGHT);
    goal_count(1, ground_down);
    if (dam_melted && goal_full(1) && goal_full(2)){
      mission_points(500, "CAMP SWEPT");
      mission_next();
    }
  } else {
    if (AT(0)){
      n_ground = 0;
      ground_down = air_down = 0;
      wave2_sent = 0;
      mission_start(2020, 7180, 175, 165);
      mission_shout("FINAL PUSH");
      /* Second fortified cryo camp outside the Ice Fortress mouth. */
      add_ground_goal(KIND_BUNKER, 0, 1680, 7250, 340, 0);
      add_ground_goal(KIND_BUNKER, 0, 1745, 7180, 340, 0);
      add_ground_goal(KIND_DEPOT, 1, 1620, 7310, 340, 0);
      ground_need = n_ground;
      air_need = add_air_squad(KIND_KETTLE, 1, 1420, 7480, 240, 340, ORDER_FREE);
      air_need += add_air_squad(KIND_SPARROW, 3, 1520, 7420, 200, 340, ORDER_FREE);
      goal_set(0, "CRYO CAMP", ground_need);
      goal_set(1, "THORN CRAFT", air_need + 2);
      say(HUD_HERON, "SECOND FUEL CAMP AT THE ICE BLOCK.\nBREAK IT AND CLEAR THE AIR.");
    }
    if (!wave2_sent && (ground_down >= 2 || air_down >= 3)){
      wave2_sent = 1;
      air_need += add_air_squad(KIND_SPARROW, 2, 1540, 7640, 215, 315, ORDER_FREE);
      goal_set(1, "THORN CRAFT", air_need);
      say(HUD_MAGPIE, "MORE INBOUND FROM THE NORTH.\nFINISH THE CRYO CAMP.");
    }
    update_ground_marks(0, "CORE");
    goal_count(0, ground_down);
    goal_count(1, air_down);
    if (wave2_sent && goal_full(0) && goal_full(1)){
      struct Shot s;
      say_now(HUD_MAGPIE, "CRYO STORE DESTROYED.\nCOLD NIGHT FOR THE THORN.");
      shot_round(&s, M(2220), M(6780), M(450), DEGREES(140), DEGREES(70), 210, 80, 180);
      scene_play(&s, 1, NULL);
      ending = 1;
    }
  }
}

/* The ice round the clutches; the dam is part of the land. */
void ice_m_draw(struct Frame* f){
  for (int i = 0; i < CLUTCHES && mission.phase == 0; ++i){
    int t = ice[i] ? unit_target(goal_ground[i]) : NONE;
    if (t != NONE) slabs(f, &g_target[t], ice[i]);
  }
}
