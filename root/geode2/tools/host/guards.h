/* Trying out fights with the guardians on the development machine (fights.h includes this).
 *
 *   geode HEART [ITEM COAT HEALTH MEALS]   before the heart of the nearest geode of a colour (0 green
 *                           ..), with that weapon, coat, points of health and pieces of roast meat
 *   gwake                   touch the heart; the fight begins by itself after some seconds
 *   gphase N                go on with phase N (what is lost until then is lost)
 *   gfight SECONDS          the test player (player REACT HEED ERR) fights the guardian
 *   gfgo SECONDS            the same, and it goes on where it was
 *   gknows 0|1              it knows the trick of every phase, or does only what everybody would
 *   gtell                   the course of the fight in a line
 *   gtry ROUNDS             it fights that often from the start: how often it wins, how long that
 *                           takes, what hits it how often, in which phase it falls
 *   gsay 0|1                tell every blow that hits it
 *   gkill                   the guardian has one point left
 *   gtest HEART             all that could go wrong around a fight: the hall is as it was, dying,
 *                           leaving, building, saving and loading in the middle, the end
 *
 * The test player sees the zones of s_guard.h, REACT ticks late, and does not see some at all (HEED of
 * 100); it goes where none of them will be, jumps over what is low, dodges when it is too late for
 * that, strikes what lies bare, and eats when nothing is about to happen. */
#include "../../s_guard.h"

struct GuardSight {
  struct Zone zones[ZONES];
  int bare[GUARD_PARTS];                   /* PART_* */
  int x[GUARD_PARTS];
  int y[GUARD_PARTS];
  int z[GUARD_PARTS];
};
static struct GuardSight gsights[SIGHTS];
static int gcount;
static int gheeds[ZONES];
static int goff[ZONES];
static int gknown[ZONES];            /* the tick at which the zone in this place has begun */
static int gknows = 1;
static int gsay;
static int gblames[16];
static int geat;                     /* ticks it is still eating */
static int gmeals;
static int gjump;                    /* ticks it still holds the key for jumping */
static int gwait;                    /* ticks until it strikes again */
static int gitem = ITEM_SWORD + 2;
static int gcoat = ITEM_COAT_COPPER;
static int ghealth = 14;
static int gfood = 4;

static void gear(void){
  for (int i = 0; i < PACK; ++i) sb.pack[i].count = 0;
  if (gitem) pack_add(gitem, 1);
  if (gfood) pack_add(ITEM_ROAST_MEAT, gfood);
  sb.slot = 0;
  sb.tools = 4;
  sb.worn[WORN_COAT].item = (short)gcoat;
  sb.worn[WORN_COAT].count = gcoat > 0;
  sb.most = ghealth;
  sb.health = ghealth;
  for (int i = 0; i < BOONS; ++i) sb.boon[i] = 0;
  gmeals = gfood;
  sb.hints = -1;
}

static int heart_at[5];
static int geode_goto(int heart){
  int at[3];
  if (!terra_nearest(PLACE_GEODE + heart, win_x + 120, win_z + 120, 3000, at)) return 0;
  sand_travel(win_realm, at[0] + 3, at[1] - 3, at[2]);
  for (int i = 0; i < 60; ++i) tick(0, 0, 0);
  terra_geode(at[0], at[1], at[2], heart_at);
  return 1;
}

static void before_heart(void){
  int hx = heart_at[0] - win_x;
  int hz = heart_at[2] - win_z;
  player_place(((hx + 3) << 16) + 32768, (heart_at[1] - heart_at[4]) << 16, (hz << 16) + 32768, 32768);
}

static void gsee(void){
  struct GuardSight* s = &gsights[gcount % SIGHTS];
  gcount += 1;
  for (int i = 0; i < ZONES; ++i) s->zones[i] = zones[i];
  for (int i = 0; i < GUARD_PARTS; ++i){
    struct Mob* m = part_mob(i);
    s->bare[i] = !m || m->a ? PART_GONE : m->b;
    if (!m) continue;
    s->x[i] = m->x;
    s->y[i] = m->y + mob_kinds[m->kind].height / 2;
    s->z[i] = m->z;
  }
}

/* Will something be there so many ticks from now, as far as the player can tell? The number of
 * the zone + 1, or 0. low: only what one jumps over; else only what one goes away from. */
static int gdanger(struct GuardSight* s, int x, int y, int z, int later, int low){
  for (int i = 0; i < ZONES; ++i){
    struct Zone* n = &s->zones[i];
    if (!n->shape || !gheeds[i] || (n->high <= 72000) != low) continue;
    if (zone_holds(n, x, y, z, BODY_HALF + 9000, later + bot_react + goff[i])) return i + 1;
  }
  return 0;
}

/* The way round what stands in the hall: the place to go to next on the shortest way over its
 * floor to (gx, gz), at the height the player is at. */
static void gway(int* gx, int* gz){
  static int far[48 * 48];
  static short queue[48 * 48];
  int y = ((pl.y + 600) >> 16) + 0;
  int ox = (guard.x >> 16) - 24;
  int oz = (guard.z >> 16) - 24;
  int from = ((pl.z >> 16) - oz) * 48 + (pl.x >> 16) - ox;
  int to = ((*gz >> 16) - oz) * 48 + (*gx >> 16) - ox;
  if (from < 0 || from >= 48 * 48 || to < 0 || to >= 48 * 48 || from == to) return;
  for (int i = 0; i < 48 * 48; ++i) far[i] = 9999;
  int in = 0;
  int out = 0;
  far[to] = 0;
  queue[in++] = (short)to;
  while (out < in && far[from] == 9999){
    int at = queue[out++];
    for (int k = 0; k < 8; ++k){
      static int sx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
      static int sz[8] = {0, 0, 1, -1, 1, -1, 1, -1};
      int x = at % 48 + sx[k];
      int z = at / 48 + sz[k];
      if (x < 0 || z < 0 || x >= 48 || z >= 48 || far[z * 48 + x] != 9999) continue;
      if ((g_blocks[world_get(ox + x, y + 1, oz + z)].flags & BF_SOLID) || (k > 3 && ((g_blocks[world_get(ox + x, y + 1, oz + at / 48)].flags & BF_SOLID) || (g_blocks[world_get(ox + at % 48, y + 1, oz + z)].flags & BF_SOLID)))) continue;
      far[z * 48 + x] = far[at] + 1;
      if (in < 48 * 48) queue[in++] = (short)(z * 48 + x);
    }
  }
  if (far[from] == 9999) return;
  int at = from;
  for (int n = 0; n < 1 && far[at]; ++n){
    int best = at;
    for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx){
      int x = at % 48 + dx;
      int z = at / 48 + dz;
      if (x >= 0 && z >= 0 && x < 48 && z < 48 && far[z * 48 + x] < far[best]) best = z * 48 + x;
    }
    at = best;
  }
  if (at == to) return;
  *gx = ((ox + at % 48) << 16) + 32768;
  *gz = ((oz + at / 48) << 16) + 32768;
}

static int gkeys[9] = {0, IN_FORWARD, IN_FORWARD | IN_RIGHT, IN_RIGHT, IN_BACK | IN_RIGHT, IN_BACK, IN_BACK | IN_LEFT, IN_LEFT, IN_FORWARD | IN_LEFT};

static void gbot(void){
  gsee();
  if (gcount <= bot_react + 1){
    tick(0, 0, 0);
    return;
  }
  struct GuardSight* s = &gsights[(gcount - 1 - bot_react) % SIGHTS];
  for (int i = 0; i < ZONES; ++i){
    struct Zone* n = &s->zones[i];
    if (!n->shape) continue;
    int began = gcount - n->time;
    if (fx_abs(began - gknown[i]) > 2){
      gheeds[i] = bot_random(100) < bot_heed;
      goff[i] = bot_random(bot_error * 2 + 1) - bot_error;
    }
    gknown[i] = began;
  }
  /* Whom or what it looks at. */
  int look = -1;
  double best = 1e9;
  for (int i = 0; i < GUARD_PARTS; ++i){
    if (s->bare[i] == PART_GONE || s->bare[i] == PART_SHUT) continue;
    double far = fx_near_hypot(s->x[i] - pl.x, s->z[i] - pl.z) / 65536.0;
    if (s->bare[i] == PART_OPEN) far -= 4;
    if (s->y[i] - pl.y > 5 * 65536) far += 30;
    if (far < best) best = far, look = i;
  }
  struct Advice a;
  guard_advice(&a);
  int tx = guard.x;
  int tz = guard.z;
  int ty = guard.floor + 4 * 65536;
  double want = guard.wide / 65536.0 * 0.62;                            /* how far from what it looks at it likes to be */
  double reach = bot_reach();
  if (look >= 0 && best < 30){
    tx = s->x[look];
    tz = s->z[look];
    ty = s->y[look];
    want = mob_kinds[MOB_PART + look].half / 65536.0 + reach - 0.9;
  }
  int gx = tx;
  int gz = tz;
  if (a.go && gknows){
    gx = a.x;
    gz = a.z;
    want = 0;
  }
  if (a.strike && gknows) tx = a.at_x, ty = a.at_y, tz = a.at_z;
  int wx = gx;
  int wz = gz;
  if (!mob_clear_line(pl.x, pl.y + 80000, pl.z, gx, pl.y + 80000, gz)) gway(&wx, &wz);
  if (wx != gx || wz != gz) gx = wx, gz = wz, want = 0;
  double far = fx_near_hypot(tx - pl.x, tz - pl.z) / 65536.0;
  int yaw = fx_atan2((tz - pl.z) >> 4, (tx - pl.x) >> 4) << 4;
  int up = fx_atan2((ty - pl.y - pl.eye) >> 4, (int)(far * 4096));
  if (gcount % 24 == 0) bot_waver = bot_random(bot_error * 1000 + 1) - bot_error * 500;
  int off = wrap(yaw + bot_waver - pl.yaw);
  int off_up = ((up > 2048 ? up - 4096 : up) << 4) - pl.pitch;
  int base = pl.y - guard.floor > 100000 ? pl.y : guard.floor;           /* the height at which it is hit */
  int high = pl.y - guard.floor > 100000 && pl.ground;
  /* Where to go: every way it could take is thought through for the next half second. */
  int keys = 0;
  double least = 1e18;
  int first = 999;
  for (int k = 0; k < 9; ++k){
    static int turns[9] = {0, 0, 512, 1024, 1536, 2048, 2560, 3072, 3584};
    int ang = ((pl.yaw >> 4) + turns[k]) & ANGLE_MASK;
    int fast = k == 0 ? 0 : k == 1 || k == 2 || k == 8 ? 7646 : 4915;
    double cost = 0;
    int hit = 999;
    int x = pl.x;
    int z = pl.z;
    int stuck = 0;
    int off_it = 0;
    if (pl.wet) fast = fast ? 3277 : 0;
    for (int t = 2; t <= 44; t += 3){
      int nx = pl.x + fx_mul(fx_cos(ang), fast * (t < 30 ? t : 30));
      int nz = pl.z + fx_mul(fx_sin(ang), fast * (t < 30 ? t : 30));
      /* Round what stands in the way, and not down from where one stands high. */
      if (stuck || (!body_fits(nx, pl.y + (pl.wet ? -900 : 600), nz, BODY_HALF, BODY_HEIGHT) && !body_fits(nx, (pl.y & ~65535) + 65536 + 600, nz, BODY_HALF, BODY_HEIGHT))){
        if (!stuck && t < 16) cost += 9 - t / 2;
        stuck = 1;
      } else x = nx, z = nz;
      if (high && a.go && !guard_carries() && !off_it && t < 30 && body_fits(nx, pl.y - 2 * 65536, nz, BODY_HALF, 65536)) off_it = 1, cost += 12;
      if (guard_out(x, z) > guard.wide - 20000) cost += 3;
      if (gdanger(s, x, base, z, t, 0) && t < hit) hit = t;
    }
    if (hit < 999) cost += 400 - hit * 6;
    double away = fx_near_hypot(gx - x, gz - z) / 65536.0;
    cost += away > want ? away - want : (want - away) * 0.7;
    if (cost < least) least = cost, keys = k, first = hit;
  }
  int soon = first;
  keys = gkeys[keys];
  if (keys & IN_FORWARD) keys |= IN_RUN;
  if (soon <= 5 && !(gcount % 3)) keys |= IN_DOWN | (keys ? 0 : IN_BACK);
  /* Over what is low it jumps in time, and it stays down when something comes at the height of the
   * head. */
  int jump = 0;
  for (int t = 3; t <= 11; t += 2) jump |= gdanger(s, pl.x + pl.vx * t, base, pl.z + pl.vz * t, t, 1);
  int over = 0;
  for (int t = 0; t <= 40; t += 5) over |= gdanger(s, pl.x, base + 65536, pl.z, t, 0) && !gdanger(s, pl.x, base, pl.z, t, 0);
  if (jump && !over && pl.ground) gjump = 16;
  if (pl.wet) keys |= IN_JUMP;
  if (a.go == 2 && gknows && pl.ground && !(gcount & 7)) gjump = 8;                    /* off it */
  if (gjump > 0){
    gjump -= 1;
    keys |= IN_JUMP;
  }
  /* Striking. */
  if (gwait > 0) gwait -= 1;
  int near = look >= 0 && far < reach + mob_kinds[MOB_PART + look].half / 65536.0 && fx_abs(off) < 5000;
  if (look >= 0 && s->bare[look] == PART_BARE && s->y[look] > pl.y + 4 * 65536) near = 0;
  if (near && !gwait && soon > 16 && !geat){
    keys |= IN_DIG;
    gwait = 9 + bot_random(4 + bot_error * 3);
  }
  /* A bite when there is time for it. */
  if (geat > 0) geat -= 1;
  else if (gmeals > 0 && sb.health * 5 <= sb.most * 2 && soon > 40 && !jump && !near) geat = 34;
  sb.slot = geat ? 1 : 0;
  if (geat){
    if (sb.pack[1].count && soon > 6) keys = (keys & ~(IN_DIG | IN_RUN)) | IN_PUT;
    else geat = 0;
  }
  gmeals = sb.pack[1].count;
  tick(keys, fx_clamp(off / 3, -1100, 1100), fx_clamp(off_up / 4, -700, 700));
}

static void gfresh(void){
  gcount = 0;
  geat = 0;
  gwait = 0;
  gjump = 0;
  for (int i = 0; i < ZONES; ++i) gknown[i] = -100;
}

static void gline(void){
  printf("stage %d phase %d for %d s, life %d of %d, health %d of %d, %.1f from the middle (%.1f %.1f %.1f)\n", guard.stage, guard.phase, guard.phase_time / 60, guard.life, guard.most, sb.health, sb.most, guard_out(pl.x, pl.z) / 65536.0,
    (pl.x - guard.x) / 65536.0,  (pl.y - guard.floor) / 65536.0, (pl.z - guard.z) / 65536.0);
}

/* One fight from the heart on. 1: won. */
static int gfight_whole(int* ticks, int* fell){
  struct Where w;
  gear();
  before_heart();
  pl.lost = 0;
  pl.safe = 0;
  guard_touch(heart_at[0] - win_x, heart_at[1], heart_at[2] - win_z);
  gfresh();
  int t = 0;
  int before = sb.health;
  while (guard.stage == GS_WAKES) gbot();
  while (guard.stage == GS_FIGHTS && !pl.lost && t < 60 * 900){
    guard_blame = -1;
    gbot();
    t += 1;
    if (guard_blame >= 0 && guard_blame < 16){
      gblames[guard_blame] += 1;
      if (gsay) printf("  %3d s phase %d: blow %d costs %d; %.2f high for %d ticks, %.1f from the middle\n", t / 60, guard.phase, guard_blame, before - sb.health, (pl.y - guard.floor) / 65536.0, pl.air, guard_out(pl.x, pl.z) / 65536.0);
    }
    before = sb.health;
  }
  int won = guard.stage == GS_FALLS;
  if (gsay || t >= 60 * 900) gline();
  if (gsay) printf("  it has taken %d s\n", t / 60);
  *ticks = t;
  *fell = guard.phase;
  if (guard.stage != GS_NONE) guard_again(&w);
  pl.lost = 0;
  sb.hearts = 0;
  sb.beaten = 0;
  return won;
}

/* ---- around the fight ---- */

static int gbad;
static void gis(int right, const char* what){
  if (right) return;
  gbad += 1;
  failures += 1;
  printf("  NOT SO: %s (stage %d, %d ticks)\n", what, guard.stage, guard.time);
}

/* What differs from the time hall_keep was called. */
static unsigned char hall_kept[44][44][44];
static void hall_keep(int look){
  int r = heart_at[3] + 3;
  int n = 0;
  for (int z = -r; z <= r; ++z) for (int x = -r; x <= r; ++x) for (int y = 0; y < 44; ++y){
    int type = world_get(heart_at[0] - win_x + x, heart_at[1] - 14 + y > 2 ? heart_at[1] - 14 + y : 2, heart_at[2] - win_z + z);
    unsigned char* k = &hall_kept[z + r][x + r][y];
    if (look && *k != type && n++ < 12) printf("    at %d %d %d was %d is %d\n", x, y - 14 + heart_at[4], z, *k, type);
    if (!look) *k = (unsigned char)type;
  }
}

/* A sum over all blocks of the ball and a little around it. */
static unsigned hall_sum(void){
  unsigned sum = 1;
  int r = heart_at[3] + 3;
  for (int z = -r; z <= r; ++z) for (int x = -r; x <= r; ++x) for (int y = heart_at[1] - 14; y < heart_at[1] + 30; ++y)
    sum = sum * 31 + (unsigned)world_get(heart_at[0] - win_x + x, y > 2 ? y : 2, heart_at[2] - win_z + z);
  return sum;
}

static void idle(int ticks, int keys){ for (int i = 0; i < ticks; ++i) tick(keys, 0, 0); }
static void wake_it(void){
  before_heart();
  guard_touch(heart_at[0] - win_x, heart_at[1], heart_at[2] - win_z);
}
static void until_it_fights(void){ for (int i = 0; i < 900 && guard.stage == GS_WAKES; ++i) sb.health = sb.most, tick(0, 0, 0); }

/* Beside the shell, in a tunnel that leads through it. */
static void at_the_door(void){
  int y = heart_at[1] - heart_at[4];
  int r = heart_at[3] + 2;
  int x = heart_at[0] - win_x;
  int z = heart_at[2] - win_z;
  for (int k = heart_at[3] - 5; k <= r + 5; ++k) for (int h = 0; h < 2; ++h) set_block(x + k, y + h, z, BLOCK_AIR);
  set_block(x + r + 3, y - 1, z, BLOCK_STONE);
  set_block(x + r + 4, y - 1, z, BLOCK_STONE);
  player_place(((x + r + 4) << 16) + 32768, y << 16, (z << 16) + 32768, 32768);
  idle(90, 0);
}

static void gtest(int heart){
  struct Mob* none = NULL;
  gbad = 0;
  mob_alone = 1;
  if (!geode_goto(heart)) printf("no such geode\n");
  gear();
  pack_add(BLOCK_PLANKS, 20);
  at_the_door();
  int hx = heart_at[0] - win_x;
  int hz = heart_at[2] - win_z;
  int fy = heart_at[1] - heart_at[4];
  /* Somebody has lived here. */
  for (int k = 0; k < 6; ++k) set_block(hx - 6 + k, fy, hz + 5, BLOCK_PLANKS);
  set_block(hx - 6, fy + 1, hz + 5, BLOCK_TORCH);
  set_block(hx - 5, fy - 1, hz - 4, BLOCK_AIR);
  set_block(hx - 5, fy - 2, hz - 4, BLOCK_AIR);
  set_block(hx - 3, fy, hz - 6, BLOCK_CHEST);
  idle(5, 0);
  unsigned before = hall_sum();
  hall_keep(0);
  int planks = pack_count(BLOCK_PLANKS);

  /* It wakes; the hall is clean and shut. */
  wake_it();
  gis(guard.stage == GS_WAKES, "touching the heart wakes it");
  until_it_fights();
  gis(guard.stage == GS_FIGHTS, "it fights");
  hx = heart_at[0] - win_x;
  hz = heart_at[2] - win_z;
  gis(world_get(hx - 6, fy, hz + 5) == BLOCK_AIR, "what somebody has built is away");
  gis(world_get(hx - 5, fy - 1, hz - 4) != BLOCK_AIR, "the hole in the floor is shut");
  /* ball_column can carve air up to r - 1. At r the two-block tunnel crosses solid shell. */
  for (int dy = 0; dy < 2; ++dy)
    gis(g_blocks[world_get(hx + heart_at[3], fy + dy, hz)].flags & BF_SOLID, "the shell closes both heights of the entrance");

  /* A block that is put there, crumbles, and comes back; the floor is not to be dug. */
  sb.health = sb.most;
  int bx = (pl.x >> 16) + 2;
  int bz = pl.z >> 16;
  if (world_get(bx, fy, bz) != BLOCK_AIR) bx -= 4;
  pack_take(BLOCK_PLANKS, 1);
  set_block(bx, fy, bz, BLOCK_PLANKS);
  gis(world_get(bx, fy, bz) == BLOCK_PLANKS, "one can put a block");
  gis(guard_holds(bx, fy - 1, bz) && !guard_holds(bx, fy, bz), "the floor is held, the block is not");
  for (int i = 0; i < 420; ++i){
    sb.health = sb.most;
    tick(0, 0, 0);
  }
  gis(world_get(bx, fy, bz) != BLOCK_PLANKS, "it has crumbled");

  /* Saved and loaded in the middle. */
  sand_save();
  keep_flush();
  win_leave();
  sand_load(0);
  idle(10, 0);
  gis(guard.stage == GS_NONE, "after loading nobody is awake");
  gis(hall_sum() == before, "after loading the hall is what it was");
  hall_keep(1);
  gis(body_fits(pl.x, pl.y, pl.z, BODY_HALF, BODY_HEIGHT), "one does not stand in a wall");

  /* Dying. */
  at_the_door();
  before = hall_sum();
  int had = pack_count(ITEM_ROAST_MEAT);
  wake_it();
  until_it_fights();
  idle(30, 0);
  pl.safe = 0;
  sb.mode = SB_SURVIVAL;
  sb.health = 1;
  sand_hurt(20, pl.x + 1000, pl.z, 0);
  gis(pl.lost, "one can die");
  idle(200, 0);
  gis(!pl.lost && sb.health == sb.most && guard.stage == GS_NONE, "one wakes in full health");
  gis(fx_near_hypot(pl.x - ((heart_at[0] - win_x) << 16), pl.z - ((heart_at[2] - win_z) << 16)) > (heart_at[3] + 2) << 16, "before the shell");
  printf("  one wakes %.1f from the heart, %.1f high\n", fx_near_hypot(pl.x - ((heart_at[0] - win_x) << 16), pl.z - ((heart_at[2] - win_z) << 16)) / 65536.0, pl.y / 65536.0 - fy);
  gis(pack_count(ITEM_ROAST_MEAT) == had && sb.grave.realm < 0, "with everything one had");
  gis(hall_sum() == before, "after dying the hall is what it was");

  /* Leaving. */
  wake_it();
  until_it_fights();
  player_place(((heart_at[0] - win_x + heart_at[3] + 6) << 16) + 32768, fy << 16, ((heart_at[2] - win_z) << 16) + 32768, 0);
  idle(220, 0);
  gis(guard.stage == GS_NONE && hall_sum() == before, "whoever leaves finds everything as it was");
  wake_it();
  until_it_fights();
  sand_travel(win_realm, heart_at[0] + 600, 0, heart_at[2]);
  idle(80, 0);
  gis(guard.stage == GS_NONE, "far away it is over");
  sand_travel(win_realm, heart_at[0] + 3, fy, heart_at[2]);
  idle(80, 0);
  gis(hall_sum() == before, "and the hall is what it was when one comes back");

  /* The end; first broken off in its middle. */
  gis(!(sb.hearts >> heart & 1), "one has not got the heart yet");
  int most = sb.most;
  wake_it();
  until_it_fights();
  guard.least = 0;
  guard.life = 0;
  idle(3, 0);
  gis(guard.stage == GS_FALLS, "it falls");
  idle(20, 0);
  pl.safe = 0;
  sand_save();
  keep_flush();
  gis(sb.hearts >> heart & 1, "a save in the middle of the end keeps the heart");
  for (int i = 0; i < 1400 && guard.stage != GS_NONE; ++i) tick(0, 0, 0);
  gis(guard.stage == GS_NONE, "the end has an end");
  gis(sb.most == most + 2 && sb.beaten >> heart & 1, "health and the mark that it is beaten");
  gis(world_get(heart_at[0] - win_x, heart_at[1], heart_at[2] - win_z) != BLOCK_HEARTSTONE, "the heart is gone from the hall");
  gis(world_get(heart_at[0] - win_x - 6, fy, heart_at[2] - win_z + 5) == BLOCK_PLANKS, "what one has built is back");
  before = hall_sum();
  sand_save();
  keep_flush();
  win_leave();
  sand_load(0);
  idle(10, 0);
  gis(hall_sum() == before, "and all that is kept");
  gis(pack_count(BLOCK_PLANKS) <= planks, "nothing has become more");
  gis(none == NULL && pl.y > 0, "alive");
  printf("guardian %d: %s\n", heart, gbad ? "NOT GOOD" : "all as it should be");
}

static int guard_command(const char* word, const char* arg, double* v, char* rest){
  if (!strcmp(word, "geode")){
    while (*rest == ' ') ++rest;
    while (*rest && *rest != ' ') ++rest;
    if (*rest == ' '){
      gitem = (int)strtod(rest, &rest);
      gcoat = (int)strtod(rest, &rest);
      ghealth = (int)strtod(rest, &rest);
      gfood = (int)strtod(rest, &rest);
    }
    if (!geode_goto(atoi(arg))) printf("no such geode\n");
    before_heart();
    gear();
    return 1;
  }
  if (!strcmp(word, "gwake")){
    guard_touch(heart_at[0] - win_x, heart_at[1], heart_at[2] - win_z);
    return 1;
  }
  if (!strcmp(word, "gphase")){
    for (int i = 0; i < 2400 && guard.phase < (int)v[0]; ++i){
      sb.health = sb.most;
      if (guard.stage == GS_FIGHTS && guard.phase < (int)v[0] && guard.least) guard.life = guard.least;
      tick(0, 0, 0);
    }
    return 1;
  }
  if (!strcmp(word, "gtest")){
    gtest((int)v[0]);
    return 1;
  }
  if (!strcmp(word, "gkill")){
    guard.life = 1;
    return 1;
  }
  if (!strcmp(word, "gknows")){
    gknows = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "gsay")){
    gsay = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "gtell")){
    gline();
    return 1;
  }
  if (!strcmp(word, "gfight") || !strcmp(word, "gfgo")){
    if (!strcmp(word, "gfight")) gfresh();
    for (int i = 0; i < (int)(v[0] * 60) && !pl.lost && guard.stage != GS_NONE; ++i){
      guard_blame = -1;
      gbot();
      if (guard_blame >= 0 && gsay) printf("  phase %d at %d: blow %d, health %d\n", guard.phase, guard.phase_time, guard_blame, sb.health);
    }
    return 1;
  }
  if (!strcmp(word, "gtry")){
    int rounds = (int)v[0];
    int won = 0;
    int time = 0;
    int falls[5] = {0};
    int hits = 0;
    int slowest = 0;
    for (int i = 0; i < 16; ++i) gblames[i] = 0;
    for (int r = 0; r < rounds; ++r){
      int t;
      int fell;
      if (gfight_whole(&t, &fell)){
        won += 1;
        time += t;
        if (t > slowest) slowest = t;
      } else falls[fell > 4 ? 4 : fell] += 1;
    }
    for (int i = 0; i < 16; ++i) hits += gblames[i];
    printf("heart %d, item %d coat %d health %d meals %d, react %d heed %d err %d knows %d: won %d of %d in %d s (at most %d), %.1f blows a fight; fell in phase 1: %d, 2: %d, 3: %d; blows", guard.heart, gitem, gcoat, ghealth, gfood,
      bot_react, bot_heed, bot_error, gknows, won, rounds, won ? time / 60 / won : 0, slowest / 60, hits / (double)rounds, falls[1], falls[2], falls[3]);
    for (int i = 0; i < 16; ++i) if (gblames[i]) printf(" %d:%d", i, gblames[i]);
    printf("\n");
    return 1;
  }
  return 0;
}
