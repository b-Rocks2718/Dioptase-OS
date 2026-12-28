/* Mission 3, THE RUNNER: low-altitude pursuit of a fast Thorn Runner carrying
 * stolen colony data through the Emerald Basin terraces, past Lake W1, under
 * two canyon rock arches it collapses behind itself, between the Citadel's
 * five towers, and up to the edge of the Black Forest.
 *
 * Hits slow the Runner down; staying within 450 m keeps its trail (never
 * exceeding 420 m wins the bonus goal). Three times it raises a shield, which
 * breaks under fire side by side. Thornling and Needle escorts join as the chase
 * crosses into the Citadel and northern approach. When brought down, glowing
 * emerald data shards flutter from its wreck. */
#include "mission.h"
#include "spark.h"
#include "forge.h"

#define ROUTE_N 38
#define ROUTE_PTS 114                /* ROUTE_N * 3, plain constant for bcc */
#define SPRINT 25                    /* the point at which the last phase begins */
#define TURNS_BACK 19                /* and the one at which it turns round between the towers */
#define RUNNER_HULL 156
#define SHIELDS 3                    /* it raises one whenever it has lost another quarter, */
#define SHIELD_HULL 24               /* which takes so much */
#define SHIELD_SIDES 8               /* of the ring that one sees; they go one after the other */
#define SHIELD_POINTS 200
#define LEASH_M 420
#define LOST_LIMIT 480               /* 8 s out of reach before it escapes */
#define WARN_GAP 900                 /* beats between two warnings that it is getting away */
#define ARCH_COUNT 2
#define DATA_SHARDS 24
#define FRONTIER_X 1080
#define FRONTIER_Y 5740

/* Waypoints in whole metres (x, y, height above ground/water):
 * Phase 0 (0..8): terraces, Arch 1, Lake W1, western Downs canyon, First Light.
 * Phase 1 (9..18): Arch 2, canyon mouth, once round the Citadel.
 * Phase 2 (19..24): it turns on the spot in the west and comes back between the towers, straight at whoever follows, and
 *   leaves by the north.
 * Phase 3 (25..37): northern slopes and Black Forest sprint to the violet frontier line. */
static short route_xy[ROUTE_N][3] = {
  {2040, 4440, 40},
  {1840, 4270, 38},
  {1650, 4050, 34},
  {1360, 3860, 40},
  {1260, 3580, 42},
  {1640, 3600, 42},
  {1950, 3960, 38},
  {2330, 4010, 42},
  {2560, 3945, 40},
  {2760, 3915, 38},
  {3150, 3980, 44},
  {3680, 4000, 48},
  {4170, 3910, 62},
  {4300, 3620, 56},
  {4620, 3780, 52},
  {4760, 4060, 52},
  {4440, 4120, 62},
  {4180, 4140, 62},
  {4140, 4380, 58},
  {3780, 4320, 60},
  {4190, 4010, 62},
  {4330, 4190, 62},
  {4480, 4460, 56},
  {4780, 4660, 50},
  {4940, 4960, 48},
  {4700, 5220, 46},
  {4380, 5320, 44},
  {4060, 5400, 42},
  {3740, 5480, 42},
  {3420, 5540, 44},
  {3100, 5580, 44},
  {2780, 5610, 46},
  {2480, 5640, 46},
  {2200, 5660, 46},
  {1920, 5680, 46},
  {1640, 5700, 46},
  {1360, 5720, 46},
  {1080, 5740, 46},
};

/* Two canyon rock arches the Runner blasts behind itself as it passes underneath. */
struct CanyonArch {
  int x;                             /* whole metres */
  int y;
  int yaw;                           /* canyon direction across which the arch spans */
  int broken;                        /* 0 intact, >0 beats since collapse */
  int rubble_u;                      /* shootable debris unit handle, or NONE */
};
static struct CanyonArch arches[ARCH_COUNT];

/* Fluttering stolen data shards released when the Runner is destroyed. */
struct DataShard {
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int phase;
};
static struct DataShard shards[DATA_SHARDS];
static int shards_on;

static int runner_id;
static int runner_slot;
static int route_id;
static int route_base;
static int slow_beats;
static int lost_beats;
static int sight_kept;
static int warned_far;               /* the beat of the mission at which we were warned last, 0: never */
static int leg_left[ROUTE_N];        /* metres from each waypoint to the line, along its way */
static char way_left[16];            /* "FOREST 5.2 KM" */
static int turned;                   /* it has been told that it comes back */
static int told_line;                /* bitmask of frontier distance warnings (1=1.6km, 2=1km, 4=500m) */
static int again;                    /* it has got away once, and we have found it */
static short shield_at[SHIELDS] = {117, 78, 39}; /* the hull at which it raises each */
/* However well one shoots, the last side of a shield goes only at this point of the route: under the second arch, in the
 * Citadel, and when it comes back between the towers. So nobody misses the chase, and nobody shoots in vain either. */
static short shield_until[SHIELDS] = {9, 14, 21};
static int raised;                   /* how many it has raised so far, */
static int shield;                   /* what is left of the one that is up, 0: none, */
static int shield_way;               /* and how far it was to the line when it went up, metres */
static int left_hull;                /* what it had left when we fell: it keeps its wounds */
static int last_rx;
static int last_ry;
static int last_rz;

/* Build the full 16.16 absolute waypoint route and start the Runner at the current phase's leg. */
static void spawn_runner(int start_wp){
  int pts[ROUTE_PTS];
  int n = ROUTE_N - start_wp;
  route_base = start_wp;
  for (int i = 0; i < n; ++i){
    int k = start_wp + i;
    int wx = route_xy[k][0], wy = route_xy[k][1];
    int wz = mission_over(wx, wy, route_xy[k][2]);
    /* Keep the Citadel roof pass cleanly between the towers above the street roofs. */
    if (k >= 12 && k <= 21 && wz < 332) wz = 332;
    pts[i * 3 + 0] = M(wx);
    pts[i * 3 + 1] = M(wy);
    pts[i * 3 + 2] = M(wz);
  }
  route_id = air_route(pts, n);
  int sx, sy, sz, syaw;
  if (start_wp == 0){
    sx = 2220; sy = 4460; sz = mission_over(sx, sy, 46); syaw = DEGREES(205);
  } else {
    sx = route_xy[start_wp - 1][0];
    sy = route_xy[start_wp - 1][1];
    sz = mission_over(sx, sy, route_xy[start_wp - 1][2]);
    syaw = fx_atan2(route_xy[start_wp][1] - sy, route_xy[start_wp][0] - sx);
  }
  runner_id = flyer_new(KIND_MINER, SIDE_FOE, sx, sy, sz, syaw);
  runner_slot = flyer_target(runner_id);
  if (runner_slot != NONE){
    if (!mission.beats) left_hull = start_wp == 0 ? RUNNER_HULL : start_wp < TURNS_BACK ? 120 : start_wp < SPRINT ? 90 : 60;
    g_target[runner_slot].hull = left_hull;
    g_target[runner_slot].hull_most = RUNNER_HULL;
    g_target[runner_slot].bits |= TARGET_GOAL;
    flyer_order(runner_id, ORDER_ROUTE, route_id, n);
    flyer_speed(runner_id, 110);
    last_rx = g_target[runner_slot].x;
    last_ry = g_target[runner_slot].y;
    last_rz = g_target[runner_slot].z;
  }
}

/* The runner starts at the bend where the phase begins, and arches that belong to a phase behind us lie in ruins
 * already. */
void courier_open(void){
  int start_wp = mission.phase == 0 ? 0 : mission.phase == 1 ? 9 : mission.phase == 2 ? TURNS_BACK : SPRINT;
  runner_id = NONE;
  runner_slot = NONE;
  slow_beats = 0;
  lost_beats = 0;
  warned_far = 0;
  turned = 0;
  told_line = 0;
  shards_on = 0;
  if (!mission.beats){
    sight_kept = 1;
    again = shield = 0;
    raised = mission.phase > 0;
  }

  arches[0].x = 1840; arches[0].y = 4270; arches[0].yaw = DEGREES(218);
  arches[0].broken = mission.phase > 0 ? 100 : 0; arches[0].rubble_u = NONE;
  arches[1].x = 2760; arches[1].y = 3915; arches[1].yaw = DEGREES(352);
  arches[1].broken = mission.phase > 1 ? 100 : 0; arches[1].rubble_u = NONE;

  leg_left[ROUTE_N - 1] = 0;
  for (int k = ROUTE_N - 2; k >= 0; --k) leg_left[k] = leg_left[k + 1] + fx_hypot(route_xy[k + 1][0] - route_xy[k][0], route_xy[k + 1][1] - route_xy[k][1]);
  spawn_runner(start_wp);
  mission.middle[0] = last_rx >> 16;
  mission.middle[1] = last_ry >> 16;
  mission.far = 2600;

  /* Magpie rides wing through the canyons. */
  int mx = mission.phase == 0 ? 2540 : mission.phase == 1 ? 2420 : mission.phase == 2 ? 4400 : 4820;
  int my = mission.phase == 0 ? 4640 : mission.phase == 1 ? 3990 : mission.phase == 2 ? 4480 : 4880;
  int myaw = mission.phase == 0 ? DEGREES(205) : mission.phase == 1 ? DEGREES(350) : mission.phase == 2 ? DEGREES(195) : DEGREES(135);
  int wing = flyer_new(KIND_WING, SIDE_US, mx, my, mission_over(mx, my, 65), myaw);
  if (wing != NONE){
    flyer_name(wing, NAME_MAGPIE);
    flyer_order(wing, ORDER_KEEP, NONE, 1);
  }
}

/* Trigger a rockfall when the Runner blasts a canyon arch behind itself. */
static void collapse_arch(struct CanyonArch* a, int idx){
  a->broken = 1;
  int ax = M(a->x), ay = M(a->y);
  int gz = land_surface(ax, ay);
  fx_burst(BLAST_LARGE | BLAST_THORN, ax, ay, gz + M(34), 0, 0, 0);
  spark_burst(ax, ay, gz + M(26), PER_BEAT(2400), 34, 70, 900, 0x9BD, SPARK_PUFF);
  audio_effect(SFX_WALL_BREAK, 240);
  /* Raise two flanking talus piles leaving a central notch; place a shootable rock block in the gap. */
  int sx = fx_sin(a->yaw), sy = -fx_cos(a->yaw);
  forge_wall(ax + BYDIR(M(44), sx), ay + BYDIR(M(44), sy), a->yaw, 24, gz + M(22), 16);
  forge_wall(ax - BYDIR(M(44), sx), ay - BYDIR(M(44), sy), a->yaw, 24, gz + M(22), 16);
  a->rubble_u = unit_new(KIND_BRIDGE, SIDE_FOE, 0, ax, ay, a->yaw);
  if (a->rubble_u != NONE){
    int rt = unit_target(a->rubble_u);
    if (rt != NONE) g_target[rt].hull = g_target[rt].hull_most = 8;
  }
  if (idx == 0) say(HUD_MAGPIE, "IT BLEW THE ARCH!\nUNDER IT OR BLAST THROUGH!");
  else say(HUD_MAGPIE, "SECOND ARCH DOWN!\nTHREAD THE GAP!");
}

/* Release glittering emerald colony data shards fluttering down from the Runner's wreck. */
static void drop_data_shards(int x, int y, int z){
  shards_on = 1;
  for (int i = 0; i < DATA_SHARDS; ++i){
    int ang = i * (ANGLE_TURN / DATA_SHARDS) + fx_random(&g_seed, 1200);
    int spd = PER_BEAT(600) + fx_random(&g_seed, PER_BEAT(1200));
    shards[i].x = x + spark_about(M(8));
    shards[i].y = y + spark_about(M(8));
    shards[i].z = z + spark_about(M(6));
    shards[i].vx = BYDIR(spd, fx_cos(ang));
    shards[i].vy = BYDIR(spd, fx_sin(ang));
    shards[i].vz = PER_BEAT(300) + fx_random(&g_seed, PER_BEAT(500));
    shards[i].phase = i * 2700;
  }
}

/* Metres to the forest along the way that it takes. */
static int way_to_go(int next){
  int k = fx_clamp(next, 0, ROUTE_N - 1);
  return leg_left[k] + fx_hypot(route_xy[k][0] - (last_rx >> 16), route_xy[k][1] - (last_ry >> 16));
}

/* The same in the corner, under the goal. */
static void tell_way(int next){
  char* p = way_left;
  char* t = "FOREST ";
  int left = way_to_go(next) / 100;
  while (*t) *p++ = *t++;
  p = number_text(p, left / 10);
  *p++ = '.';
  p = number_text(p, left % 10);
  t = " KM";
  while (*t) *p++ = *t++;
  *p = 0;
  if (hud.goal[1].text != way_left) goal_set(1, way_left, 0);
}

/* It has got away. As long as there is another plane Magpie finds it once more where this part of the chase began. */
static void escaped(void){
  if (mission.lives < 2){
    mission_lost("RUNNER ESCAPED");
    return;
  }
  mission_clock(0, NULL);
  mission_fell();
  me.hull = g_target[TARGET_ME].hull = 100;
  me.stung = 0;
  again = 1;
  mission_shout("SIGNAL LOST");
}

/* How much a fresh shield takes, by how hard it is meant to be. */
static int shield_whole(void){ return g_skill < 110 ? SHIELD_HULL * 2 / 3 : g_skill > 160 ? SHIELD_HULL * 4 / 3 : SHIELD_HULL; }

/* While its shield is up every hit goes into that and none into the hull. Whoever goes on shooting breaks it. */
static void shield_beat(struct Target* t, int way){
  if (!shield){
    if (raised >= SHIELDS || t->hull > shield_at[raised]) return;
    shield = shield_whole();
    shield_way = way;
    t->hull = shield_at[raised];
    ++raised;
    fx_burst(BLAST_SMALL | BLAST_THORN, last_rx, last_ry, last_rz, 0, 0, 0);
    audio_effect(SFX_RIBBON_TIE, 220);
    if (raised == 1) say(HUD_MAGPIE, "IT HAS A SHIELD!\nKEEP FIRING, IT BREAKS!");
    else if (raised == 2) say(HUD_MAGPIE, "ANOTHER SHIELD.\nBREAK THAT ONE TOO!");
    return;
  }
  int until = leg_left[shield_until[raised - 1]], least = 0;
  if (way > until && shield_way > until) least = fx_min(shield, shield_whole() * (way - until) / (shield_way - until));
  shield = fx_max(shield - (shield_at[raised - 1] - t->hull), least);
  t->hull = shield_at[raised - 1];
  if (shield > 0) return;
  shield = 0;
  fx_burst(BLAST_MEDIUM | BLAST_THORN, last_rx, last_ry, last_rz, 0, 0, 0);
  spark_burst(last_rx, last_ry, last_rz, PER_BEAT(2600), 26, 50, 60, 0xF9F, SPARK_LIGHT);
  audio_effect(SFX_WALL_BREAK, 235);
  mission_points(SHIELD_POINTS, "SHIELD DOWN");
}

/* The chase, whatever part of it: the runner, its shield, its trail, and what it leaves behind. */
void courier_beat(void){
  if (shards_on){
    for (int i = 0; i < DATA_SHARDS; ++i){
      struct DataShard* s = &shards[i];
      int floor = land_surface(s->x, s->y) + M(1);
      if (s->z <= floor) continue;
      s->vx = s->vx * 62 >> 6;
      s->vy = s->vy * 62 >> 6;
      s->vz = fx_max(s->vz - PER_BEAT(8), -PER_BEAT(450));
      s->x += s->vx + (fx_sin(g_beats * 600 + s->phase) << 1);
      s->y += s->vy + (fx_cos(g_beats * 520 + s->phase) << 1);
      s->z += s->vz;
      if (s->z < floor) s->z = floor;
    }
  }

  /* Check whether the Runner was just destroyed (wins immediately in any phase). */
  int alive = runner_slot != NONE && g_target[runner_slot].hull > 0 && flyer_target(runner_id) == runner_slot;
  if (!alive){
    if (!mission.over){
      goal_count(0, 1);
      mission_clock(0, NULL);
      mission_bar(NULL, 0);
      mission_mark(0, 0, 0, 0, NULL);
      fx_burst(BLAST_LARGE | BLAST_THORN, last_rx, last_ry, last_rz, 0, 0, 0);
      drop_data_shards(last_rx, last_ry, last_rz);
      mission.bonus = sight_kept ? 1 : -1;
      if (sight_kept) say_now(HUD_MAGPIE, "NEVER LOST ITS TRAIL. DATA IS OURS.");
      else say_now(HUD_HERON, "RUNNER DOWN. COLONY DATA RECOVERED.");
      struct Shot s;
      shot_round(&s, last_rx, last_ry, last_rz, DEGREES(40), DEGREES(75), 140, 42, 180);
      scene_play(&s, 1, NULL);
      mission_won();
    }
    return;
  }

  /* Track live Runner position, damage slowdowns, and keep the mission field centred on the chase. */
  struct Target* rt = &g_target[runner_slot];
  last_rx = rt->x;
  last_ry = rt->y;
  last_rz = rt->z;
  mission.middle[0] = last_rx >> 16;
  mission.middle[1] = last_ry >> 16;

  int next = flyer_point(runner_id);
  shield_beat(rt, way_to_go(next == NONE ? ROUTE_N : route_base + next));
  int to_line = fx_hypot(last_rx - M(FRONTIER_X), last_ry - M(FRONTIER_Y)) >> 16;

  if (slow_beats) --slow_beats;
  for (int i = 0; i < g_events; ++i){
    if (g_event[i].what == EVENT_HURT && g_event[i].a == runner_slot){
      slow_beats = 90;
      spark_burst(last_rx, last_ry, last_rz, PER_BEAT(1500), 8, 24, 100, 0xF5E, SPARK_LIGHT);
    }
  }
  left_hull = rt->hull;
  int pct = rt->hull * 100 / fx_max(rt->hull_most, 1);
  int base_spd = shield ? 118 : pct > 75 ? 110 : pct > 50 ? 102 : pct > 25 ? 96 : 90;
  flyer_speed(runner_id, base_spd - (slow_beats && !shield ? 14 : 0));

  if (shield){
    mission_bar("SHIELD", fx_clamp(shield * 256 / shield_whole(), 1, 256));
    mission_bar_shield();
  } else mission_bar("THE RUNNER", fx_clamp(rt->hull * 256 / fx_max(rt->hull_most, 1), 0, 256));
  /* The mark is for whoever has chosen something else: two numbers at one place say less than one. */
  mission_mark(0, arms.target == runner_slot ? 0 : last_rx >> 16, last_ry >> 16, last_rz >> 16, NULL);

  /* Check distance leash after the opening 4 seconds. */
  int far = fx_hypot(last_rx - me.bird.x, last_ry - me.bird.y) >> 16;
  if (mission.beats > 240){
    if (far > LEASH_M && sight_kept){
      sight_kept = 0;
      mission.bonus = -1;
    }
    int limit = g_skill < 110 ? LOST_LIMIT * 3 / 2 : LOST_LIMIT;
    if (far > LEASH_M){
      if (++lost_beats == 1 && (!warned_far || mission.beats > warned_far + WARN_GAP)){
        warned_far = mission.beats;
        say_now(HUD_HERON, "IT IS PULLING AWAY.\nBOOST TO CLOSE THE GAP.");
      }
      mission_clock(fx_max(1, limit - lost_beats), "SIGNAL");
      if (lost_beats >= limit){
        escaped();
        return;
      }
    } else {
      if (lost_beats) mission_clock(0, NULL);
      lost_beats = 0;
    }
  }

  /* Collapse canyon rock arches as the Runner flashes under each one. */
  for (int k = 0; k < ARCH_COUNT; ++k){
    if (arches[k].broken){
      ++arches[k].broken;
      continue;
    }
    if ((fx_hypot(last_rx - M(arches[k].x), last_ry - M(arches[k].y)) >> 16) < 95) collapse_arch(&arches[k], k);
  }

  /* Convert local route index back to global waypoint index. */
  int lpt = flyer_point(runner_id);
  int gpt = lpt == NONE ? ROUTE_N : route_base + lpt;

  if (!(mission.since & 15)) tell_way(gpt);

  /* If the Runner reaches the Black Forest frontier, the mission is lost. */
  if (lpt == NONE || (gpt >= ROUTE_N - 1 && (fx_hypot(last_rx - M(route_xy[ROUTE_N - 1][0]), last_ry - M(route_xy[ROUTE_N - 1][1])) >> 16) < 120)){
    say_now(HUD_HERON, "IT REACHED THE FOREST. SIGNAL GONE.");
    escaped();
    return;
  }

  if (again && AT(0)){
    again = 0;
    say_now(HUD_MAGPIE, "GOT IT AGAIN, MARTIN.\nCLOSER THIS TIME.");
  }
  /* Phase choreography, escort arrivals, and frontier countdown. */
  if (mission.phase == 0){
    if (AT(0)){
      mission_start(2500, 4600, 60, 205);
      goal_set(0, "RUNNER", 1);
      say(HUD_HERON, "STAY CLOSE BEHIND IT. TOO FAR OFF,\nAND WE LOSE THE SIGNAL.");
    }
    if (AT(8)) say(HUD_MAGPIE, "WATCH ITS TAIL.\nMINES IN THE CANYON.");
    if (gpt >= 9){
      mission_points(400, "CANYON CLEAR");
      mission_next();
    }
  } else if (mission.phase == 1){
    if (AT(0)){
      mission_start(2500, 3960, 58, 350);
      goal_set(0, "RUNNER", 1);
      mission_shout("ESCORTS INBOUND");
      flyer_squad(KIND_SPARROW, SIDE_FOE, 4, 3080, 4120, mission_over(3080, 4120, 120), DEGREES(210), ORDER_ATTACK, TARGET_ME, NULL);
      say(HUD_HERON, "THORNLINGS CLOSING.\nSTAY ON THE RUNNER.");
    }
    if (gpt >= TURNS_BACK) mission_next();
  } else if (mission.phase == 2){
    if (AT(0)){
      mission_start(4480, 4440, 66, 195);
      goal_set(0, "RUNNER", 1);
    }
    /* It is said when it is true: its nose points at us, and there is still some way between us. */
    int us_x = (me.bird.x - last_rx) >> 16, us_y = (me.bird.y - last_ry) >> 16;
    if (gpt > TURNS_BACK && !turned && (gpt > TURNS_BACK + 1 || (fx_hypot(us_x, us_y) > 110 && fx_abs(fx_turn(fx_atan2(rt->vy, rt->vx), fx_atan2(us_y, us_x))) < DEGREES(45)))){
      turned = 1;
      if (gpt <= TURNS_BACK + 1) say_now(HUD_MAGPIE, "IT IS TURNING ROUND.\nIT IS COMING STRAIGHT AT YOU!");
      flyer_squad(KIND_SPARROW, SIDE_FOE, 3, 4700, 3500, mission_over(4700, 3500, 170), DEGREES(150), ORDER_ATTACK, TARGET_ME, NULL);
    }
    if (gpt >= SPRINT){
      mission_points(500, "PAST CITADEL");
      mission_next();
    }
  } else {
    if (AT(0)){
      mission_start(4860, 4880, 62, 135);
      goal_set(0, "RUNNER", 1);
      mission_shout("FINAL STRETCH");
      flyer_squad(KIND_DART, SIDE_FOE, g_skill > 160 ? 4 : 2, 3860, 5420, mission_over(3860, 5420, 130), DEGREES(340), ORDER_ATTACK, TARGET_ME, NULL);
      say(HUD_HERON, "FRONTIER BEACONS AHEAD.\nDO NOT LET IT CROSS.");
    }
    if (AT(6)) say(HUD_MAGPIE, "ONE LAST SURGE!\nIT IS GOING FOR THE LINE!");
    mission_mark(1, FRONTIER_X, FRONTIER_Y, mission_over(FRONTIER_X, FRONTIER_Y, 45), "FOREST");
    if (to_line <= 1050 && !(told_line & 1)){
      told_line |= 1;
      say_now(HUD_HERON, "ONE KILOMETRE.\nIT MUST NOT CROSS.");
    } else if (to_line <= 520 && !(told_line & 2)){
      told_line |= 2;
      say_now(HUD_HERON, "FIVE HUNDRED METRES!\nBRING IT DOWN NOW!");
    }
  }
}

/* What the runner needs to be seen: the shield, the line in the north, the arches and what falls out of the wreck. */
void courier_draw(struct Frame* f){
  if (shield && !mission.over && in_sight(f, last_rx, last_ry, last_rz, M(30), NULL)){
    /* A ring of light behind it, which turns, and of which every hit takes something away. */
    int a[3], b[3], yaw = runner_slot == NONE ? 0 : fx_atan2(g_target[runner_slot].vy, g_target[runner_slot].vx);
    int sides = (shield * SHIELD_SIDES + shield_whole() - 1) / shield_whole(), hit = runner_slot != NONE && g_target[runner_slot].flash > 3;
    for (int k = 0; k <= sides; ++k){
      int turn = k * (ANGLE_TURN / SHIELD_SIDES) + g_beats * 350;
      b[0] = last_rx - BYDIR(M(9), fx_cos(yaw)) - BYDIR(BYDIR(M(12), fx_cos(turn)), fx_sin(yaw));
      b[1] = last_ry - BYDIR(M(9), fx_sin(yaw)) + BYDIR(BYDIR(M(12), fx_cos(turn)), fx_cos(yaw));
      b[2] = last_rz + BYDIR(M(12), fx_sin(turn));
      if (k) stroke_add(f, a, b, hit ? 420 : 260, hit ? 420 : 260, hit ? 0xFFF : 0xF8F, STROKE_LIGHT);
      a[0] = b[0]; a[1] = b[1]; a[2] = b[2];
    }
  }
  /* Draw the visible Thorn frontier line: a row of tall violet beacon pylons and energy bars. */
  {
    int fx = M(FRONTIER_X), fy = M(FRONTIER_Y);
    int fz = land_surface(fx, fy);
    int far;
    if (in_sight(f, fx, fy, fz + M(45), M(280), &far) && far < M(2600)){
      int prev_top[3], prev_mid[3];
      for (int k = 0; k <= 10; ++k){
        int py = M(FRONTIER_Y - 250 + k * 50);
        int pz = land_surface(fx, py);
        int base[3], mid[3], top[3];
        base[0] = fx; base[1] = py; base[2] = pz - M(2);
        mid[0] = fx;  mid[1] = py;  mid[2] = pz + M(46);
        top[0] = fx;  top[1] = py;  top[2] = pz + M(92);
        stroke_add(f, base, top, 420, 260, 0xD3F, STROKE_LIGHT);
        int pulse = 900 + (fx_sin(g_beats * 1400 + k * 5000) >> 5);
        glow_add(f, top[0], top[1], top[2], pulse, 0xF5F, GLOW_ROUND);
        glow_add(f, mid[0], mid[1], mid[2], pulse * 2 / 3, 0xFAF, GLOW_ROUND);
        if (k){
          stroke_add(f, prev_top, top, 240, 240, 0xF6F, STROKE_LIGHT);
          stroke_add(f, prev_mid, mid, 180, 180, 0xE4F, STROKE_LIGHT);
        }
        prev_top[0] = top[0]; prev_top[1] = top[1]; prev_top[2] = top[2];
        prev_mid[0] = mid[0]; prev_mid[1] = mid[1]; prev_mid[2] = mid[2];
      }
    }
  }
  /* Draw the two canyon rock arches (intact overhead span, or jagged collapsed pillars). */
  for (int k = 0; k < ARCH_COUNT; ++k){
    struct CanyonArch* a = &arches[k];
    int ax = M(a->x), ay = M(a->y);
    int gz = land_surface(ax, ay);
    int far;
    if (!in_sight(f, ax, ay, gz + M(30), M(90), &far) || far > M(2000)) continue;
    int sx = fx_sin(a->yaw), sy = -fx_cos(a->yaw);
    int lbase[3], ltop[3], rbase[3], rtop[3], crown[3];
    lbase[0] = ax + BYDIR(M(54), sx); lbase[1] = ay + BYDIR(M(54), sy); lbase[2] = land_surface(lbase[0], lbase[1]) - M(4);
    rbase[0] = ax - BYDIR(M(54), sx); rbase[1] = ay - BYDIR(M(54), sy); rbase[2] = land_surface(rbase[0], rbase[1]) - M(4);
    ltop[0] = ax + BYDIR(M(34), sx);  ltop[1] = ay + BYDIR(M(34), sy);  ltop[2] = gz + M(52);
    rtop[0] = ax - BYDIR(M(34), sx);  rtop[1] = ay - BYDIR(M(34), sy);  rtop[2] = gz + M(52);
    crown[0] = ax; crown[1] = ay; crown[2] = gz + M(58);
    stroke_add(f, lbase, ltop, 2800, 2000, 0x465, STROKE_LIT);
    stroke_add(f, rbase, rtop, 2800, 2000, 0x465, STROKE_LIT);
    if (!a->broken){
      stroke_add(f, ltop, crown, 2000, 1700, 0x576, STROKE_LIT);
      stroke_add(f, rtop, crown, 2000, 1700, 0x576, STROKE_LIT);
      /* Faint emerald crystal vein gleaming along the underside of the arch. */
      glow_add(f, crown[0], crown[1], crown[2] - M(6), 900, 0x6F5, GLOW_ROUND);
    } else {
      /* Jagged shattered stubs after the Runner blasts the keystone. */
      int lstub[3], rstub[3];
      lstub[0] = ax + BYDIR(M(18), sx); lstub[1] = ay + BYDIR(M(18), sy); lstub[2] = gz + M(42);
      rstub[0] = ax - BYDIR(M(18), sx); rstub[1] = ay - BYDIR(M(18), sy); rstub[2] = gz + M(42);
      stroke_add(f, ltop, lstub, 1900, 1100, 0x354, STROKE_LIT);
      stroke_add(f, rtop, rstub, 1900, 1100, 0x354, STROKE_LIT);
    }
  }
  /* Draw fluttering stolen colony data shards drifting down after victory. */
  if (shards_on){
    for (int i = 0; i < DATA_SHARDS; ++i){
      struct DataShard* s = &shards[i];
      int far;
      if (!in_sight(f, s->x, s->y, s->z, M(10), &far) || far > M(1400)) continue;
      glow_add(f, s->x, s->y, s->z, 520, (i & 1) ? 0x6FE : 0xEFE, GLOW_GRAIN);
    }
  }
}
