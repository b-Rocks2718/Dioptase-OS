/* Mission 25, THE LONG DAY: endless escalating waves over the Citadel from
 * morning through noon, evening, night, and back into a new morning every ten waves.
 *
 * Each wave mixes Thornlings, Needles, Blooms, Drones, Crawlers on the northern
 * road, Supply drones, dual Spires/Pods from wave 10, and large bosses every
 * fifth wave (Hive Ship, Razor, Shards, Nocturne, the Warden), separated by a
 * ten-second breather with a glowing green repair ring, wave-speed bonus, and
 * unscratched-hull bonus. Three aircraft; when all are lost, the score enters
 * st.day[5]. */
#include "mission.h"
#include "spark.h"

#define HARBOUR_CX 4300
#define HARBOUR_CY 4000
#define FIELD_R 2300
#define BREATHER_BEATS 600           /* 10 seconds between waves */
#define RING_RADIUS 34               /* glowing green repair ring radius, metres */
#define WHALE_HULL 260               /* the hive ship of the fifth wave: more than one pass takes */

static int wave_num = 1;             /* 1-based current wave */
static int wave_beats;               /* beats elapsed in active combat */
static int wave_scratched;           /* 1 if player took hull damage this wave */
static int wave_prev_hull;           /* hull snapshot for scratch detection */
static int breather;                 /* beats remaining in 10 s intermission */
static int ring_on;                  /* 1 while green repair ring is active */
static int ring_x;                   /* metres */
static int ring_y;                   /* metres */
static int ring_z;                   /* metres over datum */
static int towers[5];                /* friendly Harbour tower target slots */
static int tower_alive;              /* count of standing Harbour towers */
static int last_day_rank = -1;       /* 0..4 newly placed high-score rank, else -1 */
static char shout_buf[32];           /* formatted "WAVE N" banners */
static int squad_buf[12];            /* scratch output for flyer_squad */

/* Current wave reached (1..), for the post-battle score page. */
int day_wave_num(void){ return wave_num; }

/* Rank 0..4 earned by the most recent finished run, or -1 if unranked. */
int day_last_rank(void){ return last_day_rank; }

/* Insert a finished score into st.day[5] (descending) and return its rank 0..4,
 * or -1 if it did not beat the fifth entry. */
int day_score_record(int points){
  last_day_rank = -1;
  if (points <= 0) return -1;
  for (int i = 0; i < 5; ++i){
    if (points > st.day[i]){
      for (int k = 4; k > i; --k) st.day[k] = st.day[k - 1];
      st.day[i] = points;
      last_day_rank = i;
      g_keep = 1;
      return i;
    }
  }
  return -1;
}

/* "WAVE N": two places, for the corner may still show one wave while the band speaks of the next. */
static char* format_wave(int w){
  char* at = shout_buf + (w & 1) * 16, *p = at;
  *p++ = 'W';
  *p++ = 'A';
  *p++ = 'V';
  *p++ = 'E';
  *p++ = ' ';
  p = number_text(p, w);
  *p = 0;
  return at;
}

/* An hour of the day for every wave: noon in the fourth, evening in the sixth, night from the eighth to the tenth. */
#define DAY_WAVES 10
static int stage_for_wave(int w){ return fx_min((w - 1) % DAY_WAVES, 7); }

/* The sun goes on while the sky is empty: an hour between two waves. Nothing leads from the night into the morning but a cut. */
static void daylight(void){
  int want = st.stage * 256;
  if (g_time == want || g_ticks & 1) return;
  if (g_time > want){
    g_time = want;
    me.cut = 1;
  } else ++g_time;
  if (!(g_time & 15)) day_wind(g_time);
}

/* Place five friendly tower targets over the Harbour for bombers to threaten. */
static void place_towers(void){
  static short tx[5] = {4300, 4190, 4410, 4240, 4370};
  static short ty[5] = {4000, 3950, 3960, 4090, 4080};
  tower_alive = 0;
  for (int i = 0; i < 5; ++i){
    int t = target_new(KIND_FRIEND, SIDE_US, i, 120, M(18), 0);
    towers[i] = t;
    if (t != NONE){
      g_target[t].x = M(tx[i]);
      g_target[t].y = M(ty[i]);
      g_target[t].z = M(mission_over(tx[i], ty[i], 28));
      g_target[t].bits = TARGET_GROUND | TARGET_HIDDEN;
      ++tower_alive;
    }
  }
}

/* Pick a living Harbour tower slot for Kettle bombers, or NONE. */
static int pick_tower(int idx){
  for (int k = 0; k < 5; ++k){
    int t = towers[(idx + k) % 5];
    if (t > 0 && t < TARGETS && g_target[t].hull) return t;
  }
  return NONE;
}

/* Activate the glowing green repair ring at (x, y, z_over_ground) metres. */
static void spawn_ring(int x, int y, int above){
  ring_x = x;
  ring_y = y;
  ring_z = mission_over(x, y, above);
  ring_on = 1;
  mission_mark(0, ring_x, ring_y, ring_z, "REPAIR");
  mission_mark_how(0, MARK_OPEN);
}

/* Count hostile wave combatants still alive (excluding supply balloons and mines). */
static int remaining_foes(void){
  int n = 0;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull) continue;
    if (t->side == SIDE_FOE && t->kind != KIND_BALLOON && t->kind != KIND_MINE) ++n;
    else if (t->side == SIDE_WILD && t->kind == KIND_WASP) ++n;
  }
  return n;
}

/* Compute an approach point `dist` metres from the Harbour at compass angle `deg`. */
static void bearing_point(int deg, int dist, int* ox, int* oy){
  int a = DEGREES(deg);
  *ox = HARBOUR_CX + ((dist * fx_cos(a)) >> 14);
  *oy = HARBOUR_CY + ((dist * fx_sin(a)) >> 14);
}

/* Spawn a column of tanks rolling down the northern road; it halts at the edge of the dry moat and shoots from there. */
static void spawn_tanks(int count, int seed_off){
  static int road[8] = {
    M(4220), M(4980),
    M(4260), M(4760),
    M(4272), M(4700),
    M(4284), M(4632)
  };
  for (int i = 0; i < count; ++i){
    int x = 4190 + ((i + seed_off) % 3) * 55;
    int y = 4920 + i * 68;
    int u = unit_new(KIND_TANK, SIDE_FOE, 0, M(x), M(y), DEGREES(270));
    if (u != NONE){
      unit_route(u, road, 4, 14, 0);
      unit_fire(u, 2);
      int t = unit_target(u);
      if (t != NONE) g_target[t].bits |= TARGET_GOAL;
    }
  }
}

/* Spawn two kinds of flak (anti-air guns and missile sites) from wave 10 onward. */
static void spawn_flak(int w){
  static short fx_pos[4] = {4020, 4580, 3815, 4760};
  static short fy_pos[4] = {4620, 4640, 3400, 3420};
  int guns = w >= 16 ? 3 : 2;
  int sites = w >= 14 ? 2 : 1;
  for (int i = 0; i < guns; ++i){
    int k = (w + i) & 3;
    int u = unit_new(KIND_FLAK, SIDE_FOE, 0, M(fx_pos[k]), M(fy_pos[k]), DEGREES(270));
    if (u != NONE) unit_fire(u, 2);
  }
  for (int i = 0; i < sites; ++i){
    int k = (w + i + 2) & 3;
    int u = unit_new(KIND_SITE, SIDE_FOE, 0, M(fx_pos[k] + 55), M(fy_pos[k] - 40), DEGREES(270));
    if (u != NONE) unit_fire(u, 2);
  }
}

/* Spawn a drifting supply drone over the Citadel. */
static void spawn_balloon(int w){
  int bx = HARBOUR_CX + ((w & 1) ? -320 : 320);
  int by = HARBOUR_CY + ((w & 2) ? -220 : 240);
  int bz = mission_over(bx, by, 195);
  flyer_new(KIND_BALLOON, SIDE_FOE, bx, by, bz, DEGREES(90));
}

/* Magpie flies on our wing, from the eleventh wave on Wren as well. Whoever of them has fallen is back with the next wave. */
static int wings[2];
static void wings_come(int w){
  static char names[2] = {NAME_MAGPIE, NAME_WREN};
  for (int i = 0; i < (w >= 11 ? 2 : 1); ++i){
    if (wings[i] != NONE && flyer_target(wings[i]) != NONE) continue;
    int x = HARBOUR_CX + (i ? 65 : -65);
    wings[i] = flyer_new(KIND_WING, SIDE_US, x, 3360, mission_over(x, 3360, 145), DEGREES(90));
    if (wings[i] == NONE) continue;
    flyer_name(wings[i], names[i]);
    flyer_order(wings[i], ORDER_KEEP, NONE, i + 1);
  }
}

/* Launch wave `w` (1, 2, 3, ...) with rotating bearings, varied mixtures,
 * northern-road tanks, dual flak from wave 10, and bosses every fifth wave. */
static void spawn_wave(int w){
  static short bearings[8] = {55, 200, 325, 115, 255, 15, 155, 290};
  int deg = bearings[(w - 1) & 7];
  int deg2 = (deg + 135) % 360;
  int in_yaw = (deg + 180) % 360;
  int in_yaw2 = (deg2 + 180) % 360;
  int x1, y1, x2, y2;
  int dist = w == 1 ? 680 : 940;
  bearing_point(deg, dist, &x1, &y1);
  bearing_point(deg2, 1020, &x2, &y2);

  /* Advance hour of day and music intensity with the wave. */
  st.stage = stage_for_wave(w);
  audio_music(MUSIC_LONG_DAY);
  audio_wave(w > 20 ? 20 : w);

  wings_come(w);
  int is_boss = (w % 5) == 0;
  int tier = (w - 1) / 5;            /* 0: w1..5, 1: w6..10, 2: w11..15, 3+: w16+ */

  if (w == 1){
    /* Fast joyful opening: 5 Thornlings dead ahead over the Citadel! */
    flyer_squad(KIND_SPARROW, SIDE_FOE, 5, x1, y1, mission_over(x1, y1, 165), DEGREES(in_yaw), ORDER_FREE, NONE, squad_buf);
    say(HUD_HERON, "THORN OVER THE CITADEL.\nKEEP THEM OFF THE TOWERS, MARTIN.");
  } else if (is_boss){
    /* Every fifth wave: something large — Hive Ship, Razor, Shards, or Nocturne + Warden! */
    if (w == 5){
      int ship = flyer_new(KIND_AIRSHIP, SIDE_FOE, x1, y1, mission_over(x1, y1, 270), DEGREES(in_yaw));
      if (ship != NONE){
        struct Target* t = &g_target[flyer_target(ship)];
        flyer_order(ship, ORDER_FREE, NONE, 0);
        t->hull = t->hull_most = WHALE_HULL;
      }
      flyer_squad(KIND_SPARROW, SIDE_FOE, 4, x2, y2, mission_over(x2, y2, 220), DEGREES(in_yaw2), ORDER_FREE, NONE, squad_buf);
      flyer_squad(KIND_DART, SIDE_FOE, 2, x1 + 120, y1 - 80, mission_over(x1 + 120, y1 - 80, 290), DEGREES(in_yaw), ORDER_FREE, NONE, squad_buf);
      say_now(HUD_HERON, "HIVE SHIP OVER THE CITADEL.\nBRING IT DOWN.");
    } else if (w == 10){
      int ace = flyer_new(KIND_ACE, SIDE_FOE, x1, y1, mission_over(x1, y1, 240), DEGREES(in_yaw));
      if (ace != NONE){
        flyer_name(ace, NAME_RIVET);
        flyer_order(ace, ORDER_FREE, NONE, 0);
      }
      flyer_squad(KIND_DART, SIDE_FOE, 4, x2, y2, mission_over(x2, y2, 200), DEGREES(in_yaw2), ORDER_FREE, NONE, squad_buf);
      int k0 = flyer_new(KIND_KETTLE, SIDE_FOE, x2 - 90, y2 + 90, mission_over(x2 - 90, y2 + 90, 260), DEGREES(in_yaw2));
      if (k0 != NONE) flyer_order(k0, ORDER_BOMB, pick_tower(w), 0);
      spawn_flak(w);
      say_now(HUD_RAZOR, "YOU BURN. THE STONE IS OURS.");
    } else if (w == 15){
      /* Night boss wave: Shards A & B + Hive Ship + dual Spires/Pods! */
      int cog = flyer_new(KIND_ACE, SIDE_FOE, x1, y1, mission_over(x1, y1, 250), DEGREES(in_yaw));
      int crank = flyer_new(KIND_ACE, SIDE_FOE, x1 + 90, y1 + 60, mission_over(x1 + 90, y1 + 60, 250), DEGREES(in_yaw));
      if (cog != NONE) flyer_name(cog, NAME_COG);
      if (crank != NONE) flyer_name(crank, NAME_CRANK);
      flyer_new(KIND_AIRSHIP, SIDE_FOE, x2, y2, mission_over(x2, y2, 300), DEGREES(in_yaw2));
      flyer_squad(KIND_DART, SIDE_FOE, 4, x2, y2 - 110, mission_over(x2, y2 - 110, 210), DEGREES(in_yaw2), ORDER_FREE, NONE, squad_buf);
      spawn_flak(w);
      say_now(HUD_SHARD_A, "TWO HALVES OF ONE BLADE.");
      say(HUD_SHARD_B, "YOU CANNOT CUT THE DARK.");
    } else {
      /* Waves 20 and 25+: Nocturne + the Warden + Hive Ship + heavy escorts! */
      int a1 = flyer_new(KIND_ACE, SIDE_FOE, x1, y1, mission_over(x1, y1, 260), DEGREES(in_yaw));
      int a2 = flyer_new(KIND_ACE, SIDE_FOE, x2, y2, mission_over(x2, y2, 260), DEGREES(in_yaw2));
      if (a1 != NONE) flyer_name(a1, NAME_PEWTER);
      if (a2 != NONE) flyer_name(a2, NAME_KING);
      flyer_new(KIND_AIRSHIP, SIDE_FOE, HARBOUR_CX, HARBOUR_CY + 950, mission_over(HARBOUR_CX, HARBOUR_CY + 950, 310), DEGREES(270));
      flyer_squad(KIND_DART, SIDE_FOE, fx_min(6, 4 + tier), x1 - 120, y1 + 80, mission_over(x1 - 120, y1 + 80, 230), DEGREES(in_yaw), ORDER_FREE, NONE, squad_buf);
      spawn_tanks(3, w);
      spawn_flak(w);
      if (w == 20) say_now(HUD_WARDEN, "THE VEIN AWAKENS. FALL BEFORE THE WARDEN.");
      else say_now(HUD_NOCTURNE, "DANCE WITH THE SHADOW, LITTLE JET.");
    }
  } else {
    /* Varied non-boss wave mixtures rotating every wave and growing smoothly:
     * fun in first 30 s, breathless by minute 6, lethal in waves 10..18! */
    int pat = w % 4;
    int sparrows = pat == 1 ? fx_min(7, 4 + tier) : pat == 2 ? fx_min(6, 3 + tier) : fx_min(5, 2 + tier);
    int darts = w < 2 ? 0 : pat == 0 ? fx_min(6, 2 + tier) : pat == 3 ? fx_min(5, 1 + tier) : fx_min(4, 1 + tier);
    int kettles = (w >= 3 && (pat == 3 || pat == 0 || w >= 9)) ? fx_min(3, 1 + tier / 2) : 0;
    int wasps = (w >= 4 && (pat == 0 || pat == 2)) ? fx_min(6, 3 + tier) : 0;
    int tanks = (w >= 2 && (pat == 2 || pat == 3 || w >= 9)) ? fx_min(5, 2 + tier) : 0;

    if (sparrows > 0){
      flyer_squad(KIND_SPARROW, SIDE_FOE, sparrows, x1, y1, mission_over(x1, y1, 180), DEGREES(in_yaw), ORDER_FREE, NONE, squad_buf);
    }
    if (darts > 0){
      flyer_squad(KIND_DART, SIDE_FOE, darts, x2, y2, mission_over(x2, y2, 235), DEGREES(in_yaw2), ORDER_FREE, NONE, squad_buf);
    }
    for (int k = 0; k < kettles; ++k){
      int kx = x1 + (k - 1) * 140;
      int ky = y1 + (k & 1 ? 110 : -110);
      int kt = flyer_new(KIND_KETTLE, SIDE_FOE, kx, ky, mission_over(kx, ky, 275), DEGREES(in_yaw));
      if (kt != NONE) flyer_order(kt, ORDER_BOMB, pick_tower(w + k), 0);
    }
    if (wasps > 0){
      int wx, wy;
      bearing_point((deg + 240) % 360, 880, &wx, &wy);
      flyer_squad(KIND_WASP, SIDE_WILD, wasps, wx, wy, mission_over(wx, wy, 170), DEGREES((deg + 60) % 360), ORDER_FREE, NONE, squad_buf);
    }
    if (tanks > 0) spawn_tanks(tanks, w);
    if (w >= 10) spawn_flak(w);

    /* Short flavour radio cue at key hour transitions or wave types. */
    if (w == 2) say(HUD_MAGPIE, "CRAWLERS ON THE NORTHERN ROAD.\nTHEY LOOK HUNGRY.");
    else if (w == 3) say(HUD_HERON, "BLOOMS OVER THE CITADEL.\nBURST THEM BEFORE THEY DROP.");
    else if (w == 4) say(HUD_MAGPIE, "HIGH NOON AND STILL COMING.");
    else if (w == 8) say(HUD_HERON, "NIGHT OVER THE CITADEL.\nTHEY DO NOT SLEEP.");
    else if (w == 11) say(HUD_WREN, "ON YOUR WING, MARTIN!");
    else if (w > 1 && (w % 4) == 0) say(HUD_HERON, "NEW WAVE INBOUND. STEADY NOW.");
  }

  /* Supply balloon every third wave (3, 6, 9, ...). */
  if ((w % 3) == 0) spawn_balloon(w);

  int total = remaining_foes();
  goal_set(0, format_wave(w), total);
  wave_beats = 0;
  wave_scratched = 0;
  wave_prev_hull = g_target[TARGET_ME].hull;
}

/* Comes once a battle. Our planes that fall do not begin it again (mission_fell), so the towers and the wing are placed
 * only here. */
void day_open(void){
  mission.middle[0] = HARBOUR_CX;
  mission.middle[1] = HARBOUR_CY;
  mission.far = FIELD_R;
  mission_start(HARBOUR_CX, 3420, 145, 90);

  if (mission.phase == 0 && mission.beats == 0){
    wave_num = 1;
    last_day_rank = -1;
    st.stage = 0;
    g_time = 0;
  } else {
    wave_num = mission.phase + 1;
    st.stage = stage_for_wave(wave_num);
  }
  breather = 0;
  ring_on = 0;
  place_towers();

  wings[0] = wings[1] = NONE;
  audio_music(MUSIC_LONG_DAY);
  audio_wave(wave_num > 20 ? 20 : wave_num);
}

/* Check whether the player flew through the glowing green repair ring. */
static void check_ring(void){
  if (!ring_on) return;
  int dx = (me.bird.x >> 16) - ring_x;
  int dy = (me.bird.y >> 16) - ring_y;
  int dz = (me.bird.z >> 16) - ring_z;
  if (fx_hypot3(dx, dy, dz) <= RING_RADIUS + 14){
    ring_on = 0;
    mission_mark(0, 0, 0, 0, NULL);
    g_target[TARGET_ME].hull = 100;
    me.hull = 100;
    arms_fill();
    me.bird.boost = BOOST_MOST;
    wave_prev_hull = 100;
    spark_burst(me.bird.x, me.bird.y, me.bird.z, PER_BEAT(1200), 22, 48, 90, 0x6F6, SPARK_LIGHT);
    audio_effect(SFX_RIBBON_TIE, 235);
    mission_points(250, "REPAIR");
  }
}

/* A phase is a wave and the ten seconds after it. */
void day_beat(void){
  daylight();
  /* Phase start: spawn the current wave immediately. */
  if (AT(0)){
    wave_num = mission.phase + 1;
    breather = 0;
    ring_on = 0;
    mission_mark(0, 0, 0, 0, NULL);
    spawn_wave(wave_num);
    if (wave_num > 1) mission_shout(format_wave(wave_num));
  }

  /* Supply balloon popped: immediate partial patch + glowing repair ring where it burst. */
  for (int i = 0; i < g_events; ++i){
    struct Event* e = &g_event[i];
    if (e->what == EVENT_DOWN && e->kind == KIND_BALLOON){
      int h = fx_min(100, g_target[TARGET_ME].hull + 35);
      g_target[TARGET_ME].hull = h;
      me.hull = h;
      arms_fill();
      spawn_ring(e->x >> 16, e->y >> 16, fx_max(90, (e->z >> 16) - (land_surface(e->x, e->y) >> 16)));
      audio_effect(SFX_FOUND_RELIC, 225);
      say(HUD_MAGPIE, "SUPPLY DRONE DOWN. FLY THROUGH THE RING!");
    }
  }

  check_ring();

  /* Ten seconds between two waves: to fly through the ring, and to climb. */
  if (breather > 0){
    --breather;
    if (breather == 0){
      ring_on = 0;
      mission_mark(0, 0, 0, 0, NULL);
      mission_clock(0, NULL);
      /* The next wave is a checkpoint, but here it mends nothing (except on EASY). */
      int hull = g_target[TARGET_ME].hull;
      mission_next();
      if (g_skill >= 110 && hull) me.hull = g_target[TARGET_ME].hull = hull;
    }
    return;
  }

  ++wave_beats;
  if (g_target[TARGET_ME].hull < wave_prev_hull) wave_scratched = 1;
  wave_prev_hull = g_target[TARGET_ME].hull;

  /* Update HUD goal counter and check for wave clear. */
  int left = remaining_foes();
  int need = hud.goal[0].need;
  goal_count(0, fx_max(0, need - left));
  if (left == 0){
    int time_pts = fx_max(0, (3600 - wave_beats) / 5);
    if (time_pts > 0) mission_points(time_pts, "TIME");
    if (!wave_scratched) mission_points(800, "UNSCRATCHED");
    if (wave_num % 5 == 0) audio_effect(SFX_JINGLE_GOLD, 240);
    else audio_effect(SFX_JINGLE_CHECKPOINT, 230);
    /* The hull stays as it is: the green ring mends it, and that is what it is for. */
    arms_fill();
    spawn_ring(HARBOUR_CX, HARBOUR_CY, 130);
    breather = BREATHER_BEATS;
    if (wave_num % DAY_WAVES) st.stage = stage_for_wave(wave_num + 1);
    mission_clock(BREATHER_BEATS, "NEXT");
    mission_shout(format_wave(wave_num + 1));
    if (!radio_busy()) say(HUD_HERON, "ALL CLEAR. TAKE A BREATH.");
  }
}

/* Draw the glowing green 3D repair ring floating over the Harbour. */
void day_draw(struct Frame* f){
  if (!ring_on) return;
  int cx = M(ring_x), cy = M(ring_y), cz = M(ring_z);
  int spin = g_ticks * 320;
  int a[3], b[3];
  for (int i = 0; i < 16; ++i){
    int ang0 = (i * ANGLE_TURN) / 16 + spin;
    int ang1 = ((i + 1) * ANGLE_TURN) / 16 + spin;
    a[0] = cx + BYDIR(M(RING_RADIUS), fx_cos(ang0));
    a[1] = cy;
    a[2] = cz + BYDIR(M(RING_RADIUS), fx_sin(ang0));
    b[0] = cx + BYDIR(M(RING_RADIUS), fx_cos(ang1));
    b[1] = cy;
    b[2] = cz + BYDIR(M(RING_RADIUS), fx_sin(ang1));
    stroke_add(f, a, b, 340, 340, 0x5F5, STROKE_LIT);
  }
  glow_add(f, cx, cy, cz, 2600 + (fx_sin(g_ticks * 1200) >> 5), 0x4F4, GLOW_RING);
}

/* Also takes the wave out of the music. */
void day_shut(void){
  ring_on = 0;
  breather = 0;
  audio_wave(0);
}
