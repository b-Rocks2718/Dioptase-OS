/* Automated stress-tester for DELVE 2: headless wanderers, perverse order tests,
 * and collectible reachability auditor. Built against the game's own C sources
 * via tools/host/build.sh (with UBSan trap checks when CHECKS is set).
 *
 *   monkey [-root DELVE2] [-save DIR] -wander REGION SEED MINUTES [VARIANT]
 *   monkey [-root DELVE2] [-save DIR] -perverse REGION SEED
 *   monkey [-root DELVE2] [-save DIR] -collect [REGION|all]
 */
#include "host.h"
#include "../../realm.h"
#include "../../body.h"
#include "../../figure.h"
#include "../../plat.h"

extern char* host_root;
extern char* host_saves;
extern int stand_in_tell;

static const char* region_names[REGIONS] = {
  "home", "shaft", "mine", "halls", "sea", "wood", "house", "small"
};

/* Signs a player typically knows when first arriving in each region. */
static const int local_known[REGIONS] = {
  0x00, /* home: learns as they go */
  0x00, /* shaft */
  0x04, /* mine: OPEN/CLOSE */
  0x0F, /* halls: LIGHT..COLD */
  0x3F, /* sea: LIGHT..FALL */
  0x7F, /* wood: LIGHT..BEFORE */
  0xFF, /* house: all */
  0xFF, /* small: all */
};

static unsigned rng_state = 1;
static int last_keys;

/* Advance the monkey's private RNG (independent of game g_seed). */
static unsigned mrand(void){
  rng_state = rng_state * 1664525u + 1013904223u;
  return rng_state >> 8;
}

/* Look up a region index (0..REGIONS-1) by its short CLI name, or return -1. */
static int region_from(const char* name){
  for (int i = 0; i < REGIONS; ++i)
    if (!strcmp(region_names[i], name)) return i;
  return -1;
}

/* Advance one game beat with the given input keys and look deltas. */
static void mbeat(int keys, int turn, int look){
  struct Input in;
  in.held = keys;
  in.pressed = keys & ~last_keys;
  in.turn = turn;
  in.look = look;
  in.hand_x = 0;
  in.hand_y = 0;
  in.scroll = 0;
  last_keys = keys;
  game_beat(&in);
}

/* Write and cast a sign (how: 0 send, 1 self, 2 set) directly through input. */
static void mcast(int sign, int how){
  if (sign < 0 || sign >= SIGN_COUNT || !sign_known(sign)) return;
  if (pl.breath < g_sign[sign].cost) return;
  while (g_staff.writing) mbeat(0, 0, 0);
  mbeat(0, 0, 0);
  for (int i = 0; i < 4; ++i) mbeat(IN_WRITE, 0, 0);
  for (int k = 0; k < g_sign[sign].strokes; ++k){
    int st_dir = g_sign[sign].stroke[k];
    int key = st_dir == STROKE_U ? IN_UP : st_dir == STROKE_D ? IN_DOWN : st_dir == STROKE_L ? IN_WEST : IN_EAST;
    for (int i = 0; i < 4; ++i) mbeat(IN_WRITE | key, 0, 0);
    for (int i = 0; i < 3; ++i) mbeat(IN_WRITE, 0, 0);
  }
  mbeat(0, 0, 0);
  mbeat(0, 0, 0);
  if (sign >= SIGN_HELLO) return;
  int use_k = how == 1 ? IN_SELF : how == 2 ? IN_SET : IN_SEND;
  mbeat(use_k, 0, 0);
  mbeat(use_k, 0, 0);
  mbeat(0, 0, 0);
}

/* Aim the player camera at world point (x, y, z). */
static void maim(int x, int y, int z){
  int dx = x - pl.m.x;
  int dy = y - pl.m.y;
  int dz = z - player_z(pl.eye);
  pl.yaw = fx_atan2(dy, dx) & ANGLE_MASK;
  pl.pitch = fx_clamp(fx_turn(0, fx_atan2(dz, fx_hypot(dx, dy))), -14500, 14500);
}

/* ---- Finding deduplication ---- */

#define FIND_MAX 256
/* Deduplication key for a monkey bug finding, bucketed by kind and 2-metre grid cell. */
struct Finding {
  int kind;
  int cx;
  int cy;
  int cz;
};
static struct Finding seen_finds[FIND_MAX];
static int nseen_finds;
static int total_findings;

/* Print a finding once per (kind, 2m cell) bucket with player position, zone, and diagnostic detail. */
static void report_finding(const char* reg, const char* var, unsigned seed, int kind_id, const char* kind_name, const char* detail){
  int cx = (pl.m.x >> 16) / 2;
  int cy = (pl.m.y >> 16) / 2;
  int cz = (pl.m.z >> 16) / 2;
  for (int i = 0; i < nseen_finds; ++i){
    if (seen_finds[i].kind == kind_id && seen_finds[i].cx == cx && seen_finds[i].cy == cy && seen_finds[i].cz == cz) return;
  }
  if (nseen_finds < FIND_MAX){
    seen_finds[nseen_finds].kind = kind_id;
    seen_finds[nseen_finds].cx = cx;
    seen_finds[nseen_finds].cy = cy;
    seen_finds[nseen_finds].cz = cz;
    nseen_finds += 1;
  }
  total_findings += 1;
  printf("FINDING region=%s variant=%s seed=%u tick=%d kind=%s at=%.2f,%.2f,%.2f zone=%d over=%d detail=%s\n",
    reg, var, seed, g_ticks, kind_name, pl.m.x / 65536.0, pl.m.y / 65536.0, pl.m.z / 65536.0, pl.zone, pl.over, detail);
  fflush(0);
}

/* ---- Per-tick invariant checks ---- */

static int solid_ticks;
static int fall_ticks;

/* Inspect world bounds, rock-zone containment, solid clipping, and fall duration on the current tick. */
static void check_invariants(const char* reg, const char* var, unsigned seed){
  int nzone = g_region.head ? g_region.head->nzone : 0;
  int npiece = g_region.head ? g_region.head->npiece : 0;
  int nlight = g_region.head ? g_region.head->nlight : 0;
  int nthing = g_region.head ? fx_min(g_region.head->nthing, THINGS_MAX) : 0;

  /* 1. Bounds & open-space zone check. */
  if (fx_abs(pl.m.x) > M(450) || fx_abs(pl.m.y) > M(450) || pl.m.z < M(-250) || pl.m.z > M(250)){
    report_finding(reg, var, seed, 1, "WORLD_OOB", "player outside +/-450m or z outside +/-250m");
  }
  if (!pl.dead && !game_fading()){
    int z = region_zone(pl.m.x, pl.m.y, player_z(CM(50)), pl.zone, 0);
    if (z < 0){
      char msg[128];
      sprintf(msg, "player center in rock (climb=%d cling=%d crouch=%d gnd=%d on=%d)", pl.climb, pl.cling, pl.crouch, pl.m.ground, pl.m.on);
      report_finding(reg, var, seed, 2, "ZONE_OOB", msg);
    }
    int h = pl.crouch ? PLAYER_LOW : PLAYER_HEIGHT;
    if (!pl.climb && !clip_free(pl.m.x, pl.m.y, player_low() + CM(8), PLAYER_RADIUS - 14, h - 24, CLIP_WORLD)){
      if (++solid_ticks == 20){
        /* Identify what solid we are overlapping (world vs specific piece). */
        int hit = 0;
        int what = -1;
        int f0[3];
        int t0[3];
        struct Sweep s;
        f0[0] = pl.m.x; f0[1] = pl.m.y; f0[2] = player_low() + CM(8);
        t0[0] = pl.m.x; t0[1] = pl.m.y; t0[2] = f0[2] + FROM_UNITS(h - 24);
        clip_sweep(&s, f0, t0, 0, 0, 0, CLIP_WORLD);
        if (s.hit){ hit = s.hit; what = s.what; }
        for (int k = 0; k < 4 && !hit; ++k){
          int dx = k == 0 ? PLAYER_RADIUS - 14 : k == 1 ? -(PLAYER_RADIUS - 14) : 0;
          int dy = k == 2 ? PLAYER_RADIUS - 14 : k == 3 ? -(PLAYER_RADIUS - 14) : 0;
          t0[0] = f0[0] + FROM_UNITS(dx); t0[1] = f0[1] + FROM_UNITS(dy); t0[2] = f0[2];
          clip_sweep(&s, f0, t0, 1, 0, h - 24, CLIP_WORLD);
          if (s.hit){ hit = s.hit; what = s.what; }
        }
        const char* pname = (hit == HIT_PIECE && what >= 0 && what < g_region.head->npiece) ? region_name(g_region.pieces[what].name) : "-";
        char msg[160];
        sprintf(msg, "embedded in solid >20t (hit=%d piece=%d:%s cling=%d crouch=%d gnd=%d on=%d)", hit, what, pname, pl.cling, pl.crouch, pl.m.ground, pl.m.on);
        report_finding(reg, var, seed, 3, "IN_SOLID", msg);
      }
    } else solid_ticks = 0;
  } else solid_ticks = 0;

  /* 2. Prolonged falling (> 8 seconds = 480 ticks). */
  int falling = !pl.dead && !game_fading() && !pl.m.ground && !pl.wet && !pl.cling && !pl.climb && (pl.over ? pl.m.vz > 1000 : pl.m.vz < -1000);
  if (falling){
    if (++fall_ticks == 480) report_finding(reg, var, seed, 4, "FALL_LONG", "falling continuously for >8 seconds");
  } else fall_ticks = 0;

  /* 3. Player scalar sanity. */
  if (pl.flames < 0 || pl.flames > flames_most()){
    char msg[96];
    sprintf(msg, "flames=%d max=%d", pl.flames, flames_most());
    report_finding(reg, var, seed, 5, "BAD_FLAMES", msg);
  }
  if (pl.breath < 0 || pl.breath > breath_most()){
    char msg[96];
    sprintf(msg, "breath=%d max=%d", pl.breath, breath_most());
    report_finding(reg, var, seed, 6, "BAD_BREATH", msg);
  }
  if (fx_abs(pl.m.vx) > M(12) || fx_abs(pl.m.vy) > M(12) || fx_abs(pl.m.vz) > M(12)){
    char msg[96];
    sprintf(msg, "vel=(%d,%d,%d)", pl.m.vx, pl.m.vy, pl.m.vz);
    report_finding(reg, var, seed, 7, "BAD_SPEED", msg);
  }
  if (pl.zone < -1 || pl.zone >= nzone){
    char msg[96];
    sprintf(msg, "pl.zone=%d nzone=%d", pl.zone, nzone);
    report_finding(reg, var, seed, 8, "BAD_ZONE_IDX", msg);
  }

  /* 4. Item, Beast, Shot, Loose sanity (sampled every 4 ticks for speed; player checked every tick). */
  if ((g_ticks & 3) == 0){
    for (int i = 0; i < nthing; ++i){
      struct Item* it = &items[i];
      if (it->piece < -1 || it->piece >= npiece || it->piece2 < -1 || it->piece2 >= npiece || it->light < -1 || it->light >= nlight || it->beast < -1 || it->beast >= BEASTS_MAX){
        char msg[128];
        sprintf(msg, "item[%d] piece=%d piece2=%d light=%d beast=%d", i, it->piece, it->piece2, it->light, it->beast);
        report_finding(reg, var, seed, 9, "BAD_ITEM_IDX", msg);
      }
    }
    for (int i = 0; i < BEASTS_MAX; ++i){
      struct Beast* b = &beasts[i];
      if (!b->kind) continue;
      if (b->kind < 0 || b->kind >= BEAST_KINDS || b->zone < -1 || b->zone >= nzone || fx_abs(b->m.x) > M(500) || fx_abs(b->m.y) > M(500) || b->m.z < M(-500) || b->m.z > M(500)){
        char msg[128];
        sprintf(msg, "beast[%d] kind=%d zone=%d at=%.1f,%.1f,%.1f", i, b->kind, b->zone, b->m.x / 65536.0, b->m.y / 65536.0, b->m.z / 65536.0);
        report_finding(reg, var, seed, 10, "BAD_BEAST", msg);
      }
    }
    for (int i = 0; i < SHOTS_MAX; ++i){
      struct Shot* s = &shots[i];
      if (!s->kind) continue;
      if (s->zone < -1 || s->zone >= nzone || fx_abs(s->x) > M(500) || fx_abs(s->y) > M(500) || fx_abs(s->z) > M(500)){
        char msg[128];
        sprintf(msg, "shot[%d] kind=%d zone=%d", i, s->kind, s->zone);
        report_finding(reg, var, seed, 11, "BAD_SHOT", msg);
      }
    }
    for (int i = 0; i < LOOSE_MAX; ++i){
      struct Loose* l = &loose[i];
      if (!l->kind) continue;
      if (l->zone < -1 || l->zone >= nzone || fx_abs(l->x) > M(500) || fx_abs(l->y) > M(500) || l->z < M(-500) || l->z > M(500)){
        char msg[128];
        sprintf(msg, "loose[%d] kind=%d zone=%d at=%.1f,%.1f,%.1f", i, l->kind, l->zone, l->x / 65536.0, l->y / 65536.0, l->z / 65536.0);
        report_finding(reg, var, seed, 12, "BAD_LOOSE", msg);
      }
    }
  }
}

/* Set up a fresh region start with optional variant (tide, day/night, ceiling, local signs). */
static int start_region(int reg, const char* var, unsigned seed){
  save_new();
  g_seed = seed ? seed : 1;
  rng_state = seed * 2654435761u + 17u;
  last_keys = 0;
  solid_ticks = 0;
  fall_ticks = 0;
  g_visiting = 1; /* stay inside the region during wandering */

  int is_local = !strcmp(var, "local");
  st.flags = (reg == REGION_HOME && is_local) ? 0 : (SAVED_STAFF | SAVED_RING | SAVED_SEA | SAVED_WOOD);
  st.known = is_local ? local_known[reg] : 255;
  st.crystals = is_local ? 0 : 60;
  pl.flames = flames_most();
  pl.breath = breath_most();

  /* Configure region-specific variant state before realm_enter. */
  if (reg == REGION_SEA){
    int* own = &st.own[REGION_SEA * 16];
    if (!strcmp(var, "sea_low")){ own[0] = -1; own[1] = -1024; }
    else if (!strcmp(var, "sea_high")){ own[0] = 1; own[1] = 1024; }
  } else if (reg == REGION_WOOD){
    int* own = &st.own[REGION_WOOD * 16];
    if (!strcmp(var, "wood_day")){ own[1] = 2; own[2] = 1; own[4] = 600; }
  } else if (reg == REGION_HOME){
    int* own = &st.own[REGION_HOME * 16];
    if (!strcmp(var, "dawn")) own[2] = 1;
  }

  if (realm_enter(reg, -1)) return -1;
  /* Settle for a few beats. */
  for (int i = 0; i < 10; ++i) mbeat(0, 0, 0);

  if (reg == REGION_HOUSE && !strcmp(var, "house_ceiling")){
    /* Enter the Hall and flip upside-down to the ceiling via house_self(SIGN_RISE). */
    int t = region_thing("Entry");
    if (t >= 0) player_place(items[t].x, items[t].y, items[t].z, items[t].x ? 0 : ANGLE_QUARTER);
    if (!pl.over) player_over(1);
    for (int i = 0; i < 40; ++i) mbeat(0, 0, 0);
  }
  return 0;
}

/* ---- Suite 1: Wanderers ---- */

static int run_wander(const char* reg_name, unsigned seed, double minutes, const char* var){
  int reg = region_from(reg_name);
  if (reg < 0){ printf("unknown region %s\n", reg_name); return 1; }
  if (start_region(reg, var, seed)){ printf("cannot enter %s\n", reg_name); return 1; }

  int target_ticks = (int)(minutes * 60.0 * 60.0);
  int start_ticks = g_ticks;
  int nnav = g_region.head->nnav;
  int goal_x = pl.m.x;
  int goal_y = pl.m.y;
  int goal_z = pl.m.z;
  int path_steps = 0;
  int path_idx = 0;
  int repick_at = 0;

  int anchor_x = pl.m.x;
  int anchor_y = pl.m.y;
  int anchor_z = pl.m.z;
  int stuck_ticks = 0;
  int save_checks = 0;
  int last_save_t = g_ticks;

  while (g_ticks - start_ticks < target_ticks){
    /* Keep player alive during long wander runs, while still testing death occasionally. */
    if (pl.flames < 4 && (mrand() & 7)) pl.flames = flames_most();
    if (pl.dead){
      for (int k = 0; k < 240 && (pl.dead || game_fading()); ++k) mbeat(0, 0, 0);
      anchor_x = pl.m.x; anchor_y = pl.m.y; anchor_z = pl.m.z;
      stuck_ticks = 0;
      continue;
    }

    /* Stuck detector: > 20s (1200 ticks) within 0.5m despite trying everything. */
    int moved = fx_near_hypot(fx_near_hypot(pl.m.x - anchor_x, pl.m.y - anchor_y), pl.m.z - anchor_z);
    if (moved > CM(50)){
      anchor_x = pl.m.x;
      anchor_y = pl.m.y;
      anchor_z = pl.m.z;
      stuck_ticks = 0;
    } else {
      stuck_ticks += 1;
      /* Between 8s and 20s, actively execute sustained unstuck maneuvers:
       * hold each compass direction + jump/dash/crouch for 40 ticks, plus RISE/BEFORE/OPEN/PUSH. */
      if (stuck_ticks > 480 && stuck_ticks < 1200){
        int phase = (stuck_ticks - 481) / 80;
        int sub = (stuck_ticks - 481) % 80;
        if (sub == 0){
          if (phase < 4) pl.yaw = (pl.yaw + ANGLE_QUARTER) & ANGLE_MASK;
          else if (phase == 4){ pl.pitch = -9000; mcast(SIGN_RISE, 2); }
          else if (phase == 5){ mcast(SIGN_BEFORE, 1); }
          else if (phase == 6){ mcast(SIGN_OPEN, 0); mcast(SIGN_PUSH, 0); }
          else pl.yaw = (pl.yaw + ANGLE_QUARTER) & ANGLE_MASK;
        }
        int ukeys = IN_FORWARD;
        if (sub < 8) ukeys |= IN_JUMP;
        if (sub == 15) ukeys |= IN_DASH;
        if (phase == 2 || phase == 7) ukeys |= IN_CROUCH;
        mbeat(ukeys, 0, 0);
        check_invariants(reg_name, var, seed);
        continue;
      }
      if (stuck_ticks == 1200){
        report_finding(reg_name, var, seed, 20, "STUCK_20S", "cannot move >0.5m for 20s despite walk/jump/dash/crouch/RISE/BEFORE");
        /* Teleport to a random nav node so the wanderer keeps exploring the rest of the region! */
        if (nnav > 0){
          int pick = (int)(mrand() % (unsigned)nnav);
          player_place(FROM_UNITS(g_region.nav[pick].x), FROM_UNITS(g_region.nav[pick].y), FROM_UNITS(g_region.nav[pick].z), (int)(mrand() & ANGLE_MASK));
          if (reg == REGION_HOUSE && !strcmp(var, "house_ceiling") && !pl.over) player_over(1);
        }
        anchor_x = pl.m.x; anchor_y = pl.m.y; anchor_z = pl.m.z;
        stuck_ticks = 0;
      }
    }

    /* Pick a new random nav destination when reached or timed out. */
    if (g_ticks >= repick_at || fx_near_hypot(pl.m.x - goal_x, pl.m.y - goal_y) < CM(90)){
      if (nnav > 0){
        int from = way_node(pl.m.x, pl.m.y, pl.m.z);
        int to = (int)(mrand() % (unsigned)nnav);
        path_steps = from >= 0 ? way_find(from, to) : -1;
        path_idx = 1;
        if (path_steps > 0 && way_step(1, &goal_x, &goal_y, &goal_z)){
          repick_at = g_ticks + 180;
        } else {
          goal_x = FROM_UNITS(g_region.nav[to].x);
          goal_y = FROM_UNITS(g_region.nav[to].y);
          goal_z = FROM_UNITS(g_region.nav[to].z);
          repick_at = g_ticks + 150;
        }
      } else repick_at = g_ticks + 120;
    } else if (path_steps > 0 && path_idx < path_steps && fx_near_hypot(pl.m.x - goal_x, pl.m.y - goal_y) < M(2)){
      path_idx += 1;
      way_step(path_idx, &goal_x, &goal_y, &goal_z);
      repick_at = g_ticks + 180;
    }

    /* Steering toward current waypoint + deliberate wall-jump/dash/crouch/sign chaos. */
    int dx = goal_x - pl.m.x;
    int dy = goal_y - pl.m.y;
    int want_yaw = fx_atan2(dy, dx);
    int turn = fx_turn(pl.yaw, want_yaw);
    int keys = fx_abs(turn) < 12000 ? IN_FORWARD : 0;
    unsigned r = mrand();
    if ((r & 63) == 0) keys |= IN_JUMP;
    if ((r & 127) == 1) keys |= IN_DASH;
    if ((r & 255) < 14) keys |= IN_CROUCH;
    if ((r & 255) == 20) keys |= IN_LEFT;
    if ((r & 255) == 21) keys |= IN_RIGHT;
    if (pl.m.wall && (r & 15) < 5) keys |= IN_JUMP | ((r & 32) ? IN_DASH : 0);

    int look_delta = 0;
    if ((r & 63) == 2) look_delta = (int)((mrand() % 4001) - 2000);
    else look_delta = -pl.pitch / 16;

    mbeat(keys, -turn / 4 * player_up(), look_delta * player_up());
    check_invariants(reg_name, var, seed);

    /* Periodically cast a random sign in a random way (SEND / SELF / SET) at things or walls. */
    if ((g_ticks & 127) == 0 && (st.flags & SAVED_STAFF) && !pl.dead && !game_fading()){
      int sign = (int)(mrand() % SIGN_COUNT);
      int how = (int)(mrand() % 3);
      /* Avoid randomly un-flipping out of house_ceiling variant. */
      if (reg == REGION_HOUSE && !strcmp(var, "house_ceiling") && sign == SIGN_FALL && how == 1) sign = SIGN_LIGHT;
      /* Occasionally aim directly at a nearby thing. */
      if ((mrand() & 1) && g_region.head->nthing > 0){
        int ti = (int)(mrand() % (unsigned)fx_min(g_region.head->nthing, THINGS_MAX));
        if (fx_near_hypot(items[ti].x - pl.m.x, items[ti].y - pl.m.y) < M(14))
          maim(items[ti].x, items[ti].y, items[ti].z);
      }
      mcast(sign, how);
      check_invariants(reg_name, var, seed);
    }

    /* Every 90 seconds of game time, test save & reload mid-wander! */
    if (g_ticks - last_save_t >= 5400 && !pl.dead && !game_fading()){
      last_save_t = g_ticks;
      save_checks += 1;
      save_write();
      if (save_read() || game_go_on()){
        report_finding(reg_name, var, seed, 30, "SAVE_LOAD_FAIL", "save_read or game_go_on returned nonzero");
        break;
      }
      for (int k = 0; k < 25; ++k) mbeat(0, 0, 0);
      check_invariants(reg_name, var, seed);
      anchor_x = pl.m.x; anchor_y = pl.m.y; anchor_z = pl.m.z;
      stuck_ticks = 0;
    }
  }

  double hours = (g_ticks - start_ticks) / (60.0 * 3600.0);
  printf("SUMMARY mode=wander region=%s variant=%s seed=%u ticks=%d hours=%.3f saves=%d findings=%d\n",
    reg_name, var, seed, g_ticks - start_ticks, hours, save_checks, total_findings);
  return 0;
}

/* ---- Suite 2: The Perverse ---- */

/* Place the player at a verified free, in-zone standing spot near (tx, ty, tz).
 * Returns 1 on success, 0 if no clean spot exists nearby (avoiding false OOB/solid hits). */
static int place_safe_near(int tx, int ty, int tz, int prefer_yaw){
  static const int dists[3] = {150, 210, 110};
  static const int dirs[8] = {0, ANGLE_HALF, ANGLE_QUARTER, -ANGLE_QUARTER, ANGLE_QUARTER / 2, -ANGLE_QUARTER / 2, ANGLE_HALF - ANGLE_QUARTER / 2, ANGLE_HALF + ANGLE_QUARTER / 2};
  for (int d = 0; d < 3; ++d){
    for (int a = 0; a < 8; ++a){
      int ang = (prefer_yaw + dirs[a]) & ANGLE_MASK;
      int px = tx + BYDIR(CM(dists[d]), fx_cos(ang));
      int py = ty + BYDIR(CM(dists[d]), fx_sin(ang));
      int fl = clip_floor(px, py, tz + M(1), 512);
      int pz = (fl != CLIP_NONE) ? fl : tz;
      if (region_zone(px, py, pz + CM(50), -1, 0) >= 0 &&
          clip_free(px, py, pz + CM(6), PLAYER_RADIUS, PLAYER_HEIGHT - 12, CLIP_WORLD)){
        player_place(px, py, pz, (ang + ANGLE_HALF) & ANGLE_MASK);
        solid_ticks = 0;
        fall_ticks = 0;
        return 1;
      }
    }
  }
  int node = way_node(tx, ty, tz);
  if (node >= 0){
    int nx = FROM_UNITS(g_region.nav[node].x);
    int ny = FROM_UNITS(g_region.nav[node].y);
    int nz = FROM_UNITS(g_region.nav[node].z);
    if (fx_near_hypot(nx - tx, ny - ty) < M(5) && fx_abs(nz - tz) < M(3) &&
        region_zone(nx, ny, nz + CM(50), -1, 0) >= 0 &&
        clip_free(nx, ny, nz + CM(6), PLAYER_RADIUS, PLAYER_HEIGHT - 12, CLIP_WORLD)){
      player_place(nx, ny, nz, fx_atan2(ty - ny, tx - nx) & ANGLE_MASK);
      solid_ticks = 0;
      fall_ticks = 0;
      return 1;
    }
  }
  return 0;
}

/* Run targeted sequence-breaking probes (locked/bolted doors, sign exploits, edge states) on one region. */
static int run_perverse(const char* reg_name, unsigned seed){
  int reg = region_from(reg_name);
  if (reg < 0){ printf("unknown region %s\n", reg_name); return 1; }
  if (start_region(reg, "all", seed)){ printf("cannot enter %s\n", reg_name); return 1; }

  int nthing = fx_min(g_region.head->nthing, THINGS_MAX);

  /* 2.1 Open what should open last first: test every locked (p2=1) and bolted (p2=2) door from both sides! */
  for (int i = 0; i < nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_DOOR) continue;
    int yaw = t->yaw << 4;
    if (t->p[2] == 1){
      /* Locked door: must NOT open on direct OPEN/PUSH/FIRE from either side! */
      for (int side = -1; side <= 1; side += 2){
        int px = items[i].x + BYDIR(M(2) * side, fx_cos(yaw));
        int py = items[i].y + BYDIR(M(2) * side, fx_sin(yaw));
        player_place(px, py, items[i].z, yaw + (side > 0 ? ANGLE_HALF : 0));
        maim(items[i].x, items[i].y, items[i].z + M(1));
        pl.breath = breath_most();
        mcast(SIGN_OPEN, 0);
        for (int k = 0; k < 20; ++k) mbeat(0, 0, 0);
        if (items[i].state == 1){
          char msg[128];
          sprintf(msg, "locked door '%s' opened directly on SIGN_OPEN!", region_name(t->name));
          report_finding(reg_name, "perverse_lock", seed, 40, "LOCKED_DOOR_BYPASS", msg);
        }
      }
    } else if (t->p[2] == 2){
      /* One-way bolted door: must NOT open from the negative (bolted) side! */
      int px = items[i].x - BYDIR(M(2), fx_cos(yaw));
      int py = items[i].y - BYDIR(M(2), fx_sin(yaw));
      player_place(px, py, items[i].z, yaw);
      maim(items[i].x, items[i].y, items[i].z + M(1));
      pl.breath = breath_most();
      mcast(SIGN_OPEN, 0);
      for (int k = 0; k < 20; ++k) mbeat(0, 0, 0);
      if (items[i].state == 1){
        char msg[128];
        sprintf(msg, "one-way bolted door '%s' opened from bolted side!", region_name(t->name));
        report_finding(reg_name, "perverse_bolt", seed, 41, "BOLTED_DOOR_BYPASS", msg);
      }
    }
  }

  /* 2.2 Backwards entry: test every THING_START in the region! */
  for (int i = 0; i < nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_START) continue;
    if (realm_enter(reg, i)){
      char msg[128];
      sprintf(msg, "failed to enter from start '%s' (p0=%d)", region_name(t->name), t->p[0]);
      report_finding(reg_name, "perverse_back", seed, 42, "BACK_ENTRY_FAIL", msg);
      continue;
    }
    solid_ticks = 0;
    fall_ticks = 0;
    for (int k = 0; k < 60; ++k){
      mbeat(k < 25 ? IN_FORWARD : 0, 0, 0);
      check_invariants(reg_name, "perverse_back", seed);
    }
  }

  /* Reload fresh for remaining torture tests. */
  start_region(reg, "all", seed);
  nthing = fx_min(g_region.head->nthing, THINGS_MAX);

  /* 2.3 Die in a doorway: stand inside an openable door (or doorway threshold), die, verify clean wake! */
  for (int i = 0; i < nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_DOOR) continue;
    if (!place_safe_near(items[i].x, items[i].y, items[i].z, t->yaw << 4)) continue;
    maim(items[i].x, items[i].y, items[i].z + M(1));
    if (t->p[2] == 0){
      mcast(SIGN_OPEN, 0);
      for (int k = 0; k < 60; ++k) mbeat(0, 0, 0);
      if (clip_free(items[i].x, items[i].y, items[i].z + CM(6), PLAYER_RADIUS, PLAYER_HEIGHT - 12, CLIP_WORLD))
        player_place(items[i].x, items[i].y, items[i].z, t->yaw << 4);
    }
    pl.flames = 1;
    player_hurt(4, pl.m.x + M(1), pl.m.y, 2000);
    for (int k = 0; k < 700 && (pl.dead || game_fading() || k < 60); ++k) mbeat(0, 0, 0);
    if (pl.dead || game_fading()){
      report_finding(reg_name, "perverse_die_door", seed, 43, "DIE_DOOR_STUCK", "did not finish waking within 700 ticks after dying in doorway");
    }
    solid_ticks = 0;
    for (int k = 0; k < 30; ++k){
      mbeat(0, 0, 0);
      check_invariants(reg_name, "perverse_die_door", seed);
    }
    break;
  }

  /* 2.4 Save & load mid-fight + leave fight in the middle & return! */
  start_region(reg, "all", seed);
  struct Beast* target_b = NULL;
  for (int i = 0; i < BEASTS_MAX; ++i){
    if (beasts[i].kind && g_beast[beasts[i].kind].great){ target_b = &beasts[i]; break; }
  }
  if (!target_b){
    for (int i = 0; i < BEASTS_MAX; ++i)
      if (beasts[i].kind && beasts[i].kind < BEAST_GOODDOG){ target_b = &beasts[i]; break; }
  }
  if (target_b && place_safe_near(target_b->m.x, target_b->m.y, target_b->m.z, 0)){
    int bk = target_b->kind;
    for (int k = 0; k < 120; ++k){
      if (pl.flames < 8) pl.flames = flames_most();
      mbeat(0, 0, 0);
      check_invariants(reg_name, "perverse_fight_engage", seed);
    }
    /* Hurt it once, then save & load mid-fight! */
    maim(target_b->m.x, target_b->m.y, target_b->m.z + M(1));
    mcast(SIGN_FIRE, 0);
    for (int k = 0; k < 40; ++k) mbeat(0, 0, 0);
    save_write();
    if (save_read() || game_go_on()){
      report_finding(reg_name, "perverse_fight_save", seed, 44, "FIGHT_SAVE_FAIL", "save/load inside fight failed");
    } else {
      solid_ticks = 0;
      for (int k = 0; k < 120; ++k){
        if (pl.flames < 8) pl.flames = flames_most();
        mbeat(0, 0, 0);
        check_invariants(reg_name, "perverse_fight_reload", seed);
      }
      /* Check we did not spawn duplicate great beasts on reload! */
      if (g_beast[bk].great){
        int cnt = 0;
        for (int i = 0; i < BEASTS_MAX; ++i) cnt += (beasts[i].kind == bk);
        if (cnt > 1){
          char msg[96];
          sprintf(msg, "great beast kind=%d duplicated (%d instances) after mid-fight save/load", bk, cnt);
          report_finding(reg_name, "perverse_fight_reload", seed, 45, "DUP_BOSS", msg);
        }
      }
    }
    /* Leave the region mid-fight (travel to shaft) and come right back! */
    if (reg != REGION_SHAFT){
      if (!realm_enter(REGION_SHAFT, -1)){
        for (int k = 0; k < 30; ++k) mbeat(0, 0, 0);
        if (realm_enter(reg, -1)) report_finding(reg_name, "perverse_leave_fight", seed, 46, "RETURN_FAIL", "failed returning after leaving fight");
        else {
          solid_ticks = 0;
          for (int k = 0; k < 60; ++k){
            mbeat(0, 0, 0);
            check_invariants(reg_name, "perverse_return_fight", seed);
          }
        }
      }
    }
  }

  /* 2.5 Attack what should help one (friendly beasts: gooddog, verger, lamplighter). */
  start_region(reg, "all", seed);
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->kind < BEAST_GOODDOG) continue;
    if (!place_safe_near(b->m.x, b->m.y, b->m.z, 0)) continue;
    maim(b->m.x, b->m.y, b->m.z + M(1));
    int signs[5] = {SIGN_FIRE, SIGN_COLD, SIGN_AFTER, SIGN_PUSH, SIGN_FALL};
    for (int s = 0; s < 5; ++s){
      pl.breath = breath_most();
      mcast(signs[s], 0);
      for (int k = 0; k < 25; ++k) mbeat(0, 0, 0);
    }
    if (b->mood == MOOD_DEAD || !b->kind){
      char msg[96];
      sprintf(msg, "helper beast kind=%d was killed or vanished!", b->kind);
      report_finding(reg_name, "perverse_helper", seed, 47, "HELPER_KILLED", msg);
    }
    check_invariants(reg_name, "perverse_helper", seed);
  }

  /* 2.6 Say BEFORE and AFTER to every interactive thing twice! */
  start_region(reg, "all", seed);
  nthing = fx_min(g_region.head->nthing, THINGS_MAX);
  for (int i = 0; i < nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind == THING_START || t->kind == THING_WAY || t->kind == THING_SOUND || t->kind == THING_ROOM || t->kind == THING_HINT || t->kind == THING_TITLE || t->kind == THING_GOAL || t->kind == THING_AREA) continue;
    if (!place_safe_near(items[i].x, items[i].y, items[i].z, t->yaw << 4)) continue;
    maim(items[i].x, items[i].y, items[i].z + CM(40));
    int seq[5] = {SIGN_BEFORE, SIGN_BEFORE, SIGN_AFTER, SIGN_AFTER, SIGN_BEFORE};
    for (int s = 0; s < 5; ++s){
      pl.breath = breath_most();
      pl.flames = flames_most();
      mcast(seq[s], 0);
      for (int k = 0; k < 35; ++k){
        mbeat(0, 0, 0);
        check_invariants(reg_name, "perverse_before_after", seed);
      }
    }
  }

  /* 2.7 Push loose bodies into doors, lifts, water, and each other! */
  start_region(reg, "all", seed);
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* l = &loose[i];
    if (!l->kind) continue;
    if (!place_safe_near(l->x, l->y, l->z, ANGLE_HALF)) continue;
    maim(l->x, l->y, l->z + CM(30));
    pl.breath = breath_most();
    mcast(SIGN_PUSH, 0);
    for (int k = 0; k < 60; ++k){
      mbeat(0, 0, 0);
      check_invariants(reg_name, "perverse_loose", seed);
    }
    if (l->kind && (l->z < M(-200) || fx_abs(l->x) > M(450) || fx_abs(l->y) > M(450))){
      char msg[96];
      sprintf(msg, "loose[%d] kind=%d flew OOB to %.1f,%.1f,%.1f", i, l->kind, l->x / 65536.0, l->y / 65536.0, l->z / 65536.0);
      report_finding(reg_name, "perverse_loose", seed, 48, "LOOSE_OOB", msg);
    }
  }

  /* Save perverse state so the runner can check post-perverse tour finishability if desired. */
  save_write();
  printf("SUMMARY mode=perverse region=%s seed=%u findings=%d\n", reg_name, seed, total_findings);
  return 0;
}

/* ---- Suite 3: Collectors ---- */

static void collect_region(int reg, int* grand_crystals, int* grand_chest_crystals, int* grand_pics, int* grand_beds, int* grand_scenes){
  const char* rname = region_names[reg];
  save_new();
  st.flags = SAVED_STAFF | SAVED_RING | SAVED_SEA | SAVED_WOOD;
  st.known = 255;
  if (realm_enter(reg, -1)){
    printf("COLLECT_ERR region=%s cannot enter\n", rname);
    return;
  }
  int start_node = way_node(pl.m.x, pl.m.y, pl.m.z);
  int nthing = fx_min(g_region.head->nthing, THINGS_MAX);
  int nnav = g_region.head->nnav;

  int reg_c = 0;
  int reg_cc = 0;
  int reg_p = 0;
  int reg_b = 0;
  int reg_s = 0;
  int unreach = 0;

  for (int i = 0; i < nthing; ++i){
    struct Thing* t = &g_region.things[i];
    const char* kstr = NULL;
    int worth = 0;
    if (t->kind == THING_CRYSTAL){ kstr = "crystal"; worth = fx_max(t->p[0], 1); reg_c += worth; }
    else if (t->kind == THING_CHEST){ kstr = "chest"; worth = t->p[0]; reg_cc += worth; }
    else if (t->kind == THING_PICTURE){ kstr = "picture"; worth = t->p[0]; reg_p += 1; }
    else if (t->kind == THING_BED){ kstr = "bed"; worth = t->p[0]; reg_b += 1; }
    else if (t->kind == THING_SCENE){ kstr = "scene"; worth = t->p[0]; reg_s += 1; }
    else continue;

    int x = items[i].x;
    int y = items[i].y;
    int z = items[i].z;
    int zone = region_zone(x, y, z + CM(20), -1, 0);

    /* Find closest reachable nav node from start_node! */
    int best_xy = 0x7FFFFFFF;
    int best_dz = 0;
    int best_node = -1;
    int exact_node = way_node(x, y, z);
    int direct_steps = (start_node >= 0 && exact_node >= 0) ? way_find(start_node, exact_node) : -1;
    if (direct_steps >= 0 && exact_node >= 0){
      best_node = exact_node;
      best_xy = fx_near_hypot(FROM_UNITS(g_region.nav[exact_node].x) - x, FROM_UNITS(g_region.nav[exact_node].y) - y);
      best_dz = z - FROM_UNITS(g_region.nav[exact_node].z);
    } else if (start_node >= 0){
      /* Scan nav nodes near the collectible to see if any reachable stand is close enough to leap/PULL/RISE. */
      for (int k = 0; k < nnav; ++k){
        int dxy = fx_near_hypot(FROM_UNITS(g_region.nav[k].x) - x, FROM_UNITS(g_region.nav[k].y) - y);
        int dz = z - FROM_UNITS(g_region.nav[k].z);
        if (dxy > M(10) || fx_abs(dz) > M(8)) continue;
        if (dxy + fx_abs(dz) >= best_xy + fx_abs(best_dz) && best_node >= 0) continue;
        if (way_find(start_node, k) >= 0){
          best_xy = dxy;
          best_dz = dz;
          best_node = k;
        }
      }
    }

    const char* how = "UNREACHABLE";
    if (best_node >= 0){
      if (best_xy < CM(260) && best_dz > CM(-180) && best_dz < CM(190)) how = "walk";
      else if (best_xy < M(4) && best_dz >= CM(190) && best_dz < M(3)) how = "jump/ledge";
      else if (t->kind == THING_CRYSTAL && best_xy < M(9) && fx_abs(best_dz) < M(5)) how = "PULL";
      else if (best_xy < M(6) && best_dz >= M(3) && best_dz < M(7)) how = "RISE/climb";
      else if (best_xy < M(6) && best_dz <= CM(-180)) how = "drop";
      else how = "far_nav";
    } else if (zone < 0) {
      how = "IN_ROCK";
    }
    if (!strcmp(how, "UNREACHABLE") || !strcmp(how, "IN_ROCK") || !strcmp(how, "far_nav")) unreach += 1;

    printf("COLLECT region=%s kind=%s name=%s val=%d at=%.2f,%.2f,%.2f zone=%d how=%s dxy=%.2f dz=%.2f\n",
      rname, kstr, region_name(t->name), worth, x / 65536.0, y / 65536.0, z / 65536.0, zone, how,
      best_node >= 0 ? best_xy / 65536.0 : -1.0, best_node >= 0 ? best_dz / 65536.0 : 0.0);
  }

  printf("COLLECT_REGION region=%s crystals=%d chest_crystals=%d total_crystals=%d pictures=%d beds=%d scenes=%d flagged=%d\n",
    rname, reg_c, reg_cc, reg_c + reg_cc, reg_p, reg_b, reg_s, unreach);
  *grand_crystals += reg_c;
  *grand_chest_crystals += reg_cc;
  *grand_pics += reg_p;
  *grand_beds += reg_b;
  *grand_scenes += reg_s;
}

/* Parse monkey CLI mode (-wander, -perverse, or -collect), initialize the host engine, and run the harness. */
int main(int argc, char** argv){
  const char* mode = NULL;
  const char* reg = "all";
  const char* var = "all";
  unsigned seed = 1;
  double minutes = 60.0;

  fx_init();
  for (int i = 1; i < argc; ++i){
    if (!strcmp(argv[i], "-root") && i + 1 < argc) host_root = argv[++i];
    else if (!strcmp(argv[i], "-save") && i + 1 < argc) host_saves = argv[++i];
    else if (!strcmp(argv[i], "-wander") && i + 3 < argc){
      mode = "wander";
      reg = argv[++i];
      seed = (unsigned)atoi(argv[++i]);
      minutes = (double)atoi(argv[++i]);
      if (i + 1 < argc && argv[i + 1][0] != '-') var = argv[++i];
    } else if (!strcmp(argv[i], "-perverse") && i + 2 < argc){
      mode = "perverse";
      reg = argv[++i];
      seed = (unsigned)atoi(argv[++i]);
    } else if (!strcmp(argv[i], "-collect")){
      mode = "collect";
      if (i + 1 < argc && argv[i + 1][0] != '-') reg = argv[++i];
    }
  }
  if (!mode){
    printf("usage: monkey [-root DIR] [-save DIR] (-wander REG SEED MIN [VAR] | -perverse REG SEED | -collect [REG|all])\n");
    return 1;
  }

  stand_in_tell = 0;
  glow_init();
  figures_load();
  if (pictures_load("/delve2/data/pictures.tex") || draw_init() || picture_init() || clip_init()){
    printf("cannot initialize game\n");
    return 1;
  }
  icons_load("/delve2/data/icons.dat");

  if (!strcmp(mode, "wander")) return run_wander(reg, seed, minutes, var);
  if (!strcmp(mode, "perverse")) return run_perverse(reg, seed);
  if (!strcmp(mode, "collect")){
    int gc = 0, gcc = 0, gp = 0, gb = 0, gs = 0;
    if (!strcmp(reg, "all")){
      for (int r = 0; r < REGIONS; ++r) collect_region(r, &gc, &gcc, &gp, &gb, &gs);
    } else {
      int r = region_from(reg);
      if (r < 0){ printf("unknown region %s\n", reg); return 1; }
      collect_region(r, &gc, &gcc, &gp, &gb, &gs);
    }
    printf("COLLECT_TOTAL crystals=%d chest_crystals=%d grand_crystals=%d pictures=%d beds=%d scenes=%d\n",
      gc, gcc, gc + gcc, gp, gb, gs);
    return 0;
  }
  return 1;
}
