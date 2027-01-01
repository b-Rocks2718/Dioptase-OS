/* Trying out fights with the guardians on the development machine (fights.h includes this).
 *
 *   geode HEART [ITEM COAT HEALTH MEALS]   before the heart of the nearest geode of a colour (0 green
 *                           ..), with that weapon, coat, points of health and pieces of roast meat
 *   gwake                   touch the heart; the fight begins by itself after some seconds
 *   gphase N                go on with phase N (what is lost until then is lost); of the Eclipse, asleep
 *                           or awake: with its Nth light, those before it are won; 9: the last minute
 *   gfight SECONDS          the test player (player REACT HEED ERR) fights the guardian
 *   gfgo SECONDS            the same, and it goes on where it was
 *   gknows 0|1              it knows the trick of every phase, or does only what everybody would
 *   gtell                   the course of the fight in a line
 *   gtry ROUNDS             it fights that often from the start: how often it wins, how long that
 *                           takes, what hits it how often, in which phase it falls
 *   gslow N                 it lets N ticks more go by between two blows, as people do
 *   gsay 0|1                tell every blow that hits it
 *   gkill                   the guardian has one point left
 *                           8: beside the stone of the Edge, with all hearts; gwake, gfight, gtry go
 *                           on from there
 *   glights MASK            of the Eclipse burn already; 511: it has fallen
 *   gone N [SECONDS]        only light N, by the test player: how long that takes
 *   gstand X Z              stand so far from the middle of its hall, and look at it
 *   greset                  the fight is broken off as if one had died
 *   gend                    in its last minute: all its lights burn, and it falls
 *   gwind [X Z]             with its white light: stand in a wind, or so many blocks beside
 *   gabout N [SECONDS]      wait until the Eclipse is about light N (8 rest, 9 the dark, 10 the last minute)
 *   ghearts MASK            the hearts one has
 *   gtest HEART             all that could go wrong around a fight: the hall is as it was, dying,
 *                           leaving, building, saving and loading in the middle, the end
 *
 * The test player sees the zones of s_guard.h, REACT ticks late, and does not see some at all (HEED of
 * 100); it goes where none of them will be, jumps over what is low, dodges when it is too late for
 * that, strikes what lies bare, and eats when nothing is about to happen. */
#include "../../s_guard.h"
#include "../../s_end.h"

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
static int gslow;
static int gsay;
static int gblames[16];
static int gspent[5];                /* ticks in each phase, over all the fights that were won */
static int geat;                     /* ticks it is still eating */
static int gmeals;
static int gjump;                    /* ticks it still holds the key for jumping */
static int gwait;                    /* ticks until it strikes again */
static int gitem = ITEM_SWORD + 2;
static int gcoat = ITEM_COAT_COPPER;
static int ghealth = 14;
static int gfood = 4;
static int gheart;
static int glights;
static int gdraws;                   /* ticks for which it has drawn a blow back */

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
  if (gheart == ECLIPSE) sb.hearts = 255;
}

static int heart_at[5];
static int geode_goto(int heart){
  int at[3];
  gheart = heart;
  if (heart == ECLIPSE){
    sand_travel(SB_EDGE, 5, EDGE_Y, EDGE_Z);
    for (int i = 0; i < 60; ++i) tick(0, 0, 0);
    heart_at[0] = EDGE_X;
    heart_at[1] = EDGE_Y;
    heart_at[2] = EDGE_Z;
    heart_at[3] = 26;
    heart_at[4] = 0;
    return 1;
  }
  if (!terra_nearest(PLACE_GEODE + heart, win_x + 120, win_z + 120, 3000, at)) return 0;
  sand_travel(win_realm, at[0] + 3, at[1] - 3, at[2]);
  for (int i = 0; i < 60; ++i) tick(0, 0, 0);
  terra_geode(at[0], at[1], at[2], heart_at);
  return 1;
}

/* Touch it, whichever it is. */
static void gwakes(void){
  if (gheart == ECLIPSE) guard_lay_hand();
  else guard_touch(heart_at[0] - win_x, heart_at[1], heart_at[2] - win_z);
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

/* What a power needs of the keys, in place of what it would do else. */
static int gpower(struct Advice* a, int keys, int off, int off_up){
  int aims = fx_abs(off) < 3000;
  int beat = gcount % 24;
  if (a->keys & ADVICE_ROOT) keys = aims && (fx_abs(off_up) < 5000 || pl.pitch > 8000) && beat < 3 ? IN_ROOT : 0;
  if (a->keys & ADVICE_UP) keys = IN_FORWARD | IN_JUMP;
  if (a->keys & ADVICE_RUN) keys = IN_FORWARD | (aims ? IN_RUN : 0) | (beat < 2 ? IN_JUMP : 0);
  if (a->keys & ADVICE_GLIDE) keys = (keys & ~IN_DOWN) | (pl.ground && beat < 4 ? 0 : IN_JUMP);
  if (a->keys & ADVICE_BELL && beat < 3) keys |= IN_BELL;
  if (a->keys & ADVICE_USE && beat < 3) keys |= IN_USE;
  if (a->keys & ADVICE_DASH) keys = IN_FORWARD | (aims && beat < 4 ? IN_DOWN : 0);
  if (a->keys & ADVICE_STRIKE && gcount % 14 < 3) keys |= IN_DIG;
  if (a->keys & ADVICE_HEAVY){
    gdraws = gdraws > 60 ? 0 : gdraws + 1;
    keys = (keys & ~IN_DIG) | (gdraws < 50 ? IN_DIG : 0);
  }
  return keys;
}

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
    gwait = 9 + gslow + bot_random(4 + bot_error * 3);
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
  if (a.keys && gknows && !geat && (soon > 12 || a.keys & (ADVICE_UP | ADVICE_GLIDE) || pl.y > guard.floor + 90000)) keys = gpower(&a, keys, off, off_up);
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
  if (guard.heart == ECLIPSE) printf("about %d, lights %d; ", eclipse_about(), sb.lights);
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
  sb.lights = glights;
  gwakes();
  gfresh();
  int t = 0;
  int spent[5] = {0};
  int before = sb.health;
  while (guard.stage == GS_WAKES) gbot();
  while (guard.stage == GS_FIGHTS && !pl.lost && t < 60 * 900){
    guard_blame = -1;
    gbot();
    t += 1;
    spent[guard.phase & 3] += 1;
    if (guard_blame >= 0 && guard_blame < 16){
      gblames[guard_blame] += 1;
      if (gsay) printf("  %3d s phase %d: blow %d costs %d; %.2f high for %d ticks, %.1f from the middle\n", t / 60, guard.phase, guard_blame, before - sb.health, (pl.y - guard.floor) / 65536.0, pl.air, guard_out(pl.x, pl.z) / 65536.0);
    }
    before = sb.health;
  }
  int won = guard.stage == GS_FALLS;
  if (won) for (int i = 1; i < 4; ++i) gspent[i] += spent[i];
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
  gwakes();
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

/* ---- the same for the Eclipse, whose hall is the disc of the Edge ---- */

static unsigned char disc_kept[63][63][30];
/* Keep the disc and what is round it; or how many blocks of it are something else now. */
static int disc_look(int keep){
  int n = 0;
  for (int z = -31; z <= 31; ++z) for (int x = -31; x <= 31; ++x) for (int y = 0; y < 30; ++y){
    int type = world_get(EDGE_X - win_x + x, EDGE_Y - 6 + y, EDGE_Z - win_z + z);
    unsigned char* k = &disc_kept[z + 31][x + 31][y];
    if (!x && !z && y == 7) type = BLOCK_SOCKET;                         /* that it burns in the end is as it should be */
    if (!keep && *k != type && n++ < 6) printf("    at %d %d %d was %d is %d\n", x, y - 6, z, *k, type);
    if (keep) *k = (unsigned char)type;
  }
  return n;
}
static int pillars_burn(void){
  int n = 0;
  for (int i = 0; i < 8; ++i){
    int X;
    int y;
    int Z;
    edge_light(i, &X, &y, &Z);
    n += world_get(X - win_x, y, Z - win_z) != BLOCK_NIGHTGLASS;
  }
  return n;
}
static void quits(void){
  sand_save();
  keep_flush();
  win_leave();
  sand_load(0, 1);
  idle(10, 0);
}
static void dies(void){
  pl.safe = 0;
  sb.health = 1;
  sand_hurt(20, pl.x + 1000, pl.z, 0);
  gis(pl.lost, "one can die");
  idle(200, 0);
}
/* Over, and everything is where it was. */
static void eis(const char* when){
  char what[200];
  sprintf(what, "%s: nobody is awake, one is alive", when);
  gis(guard.stage == GS_NONE && !pl.lost, what);
  sprintf(what, "%s: the disc is what it was", when);
  gis(!disc_look(0), what);
  sprintf(what, "%s: the pillars burn", when);
  gis(pillars_burn() == 8, what);
  sprintf(what, "%s: one stands on the disc", when);
  gis(pl.y >> 16 == EDGE_Y && fx_near_hypot(pl.x - (EDGE_X - win_x << 16), pl.z - (EDGE_Z - win_z << 16)) < 30 << 16 && body_fits(pl.x, pl.y, pl.z, BODY_HALF, BODY_HEIGHT), what);
}
/* Wake it, and wait until it is about a light, for so many ticks. */
static void about(int lights, int what, int ticks){
  struct Where w;
  if (guard.stage != GS_NONE) guard_again(&w);
  sb.lights = lights;
  sb.health = sb.most;
  before_heart();
  gwakes();
  for (int i = 0; i < 1500 && !(guard.stage == GS_FIGHTS && eclipse_about() == what); ++i) sb.health = sb.most, tick(0, 0, 0);
  for (int i = 0; i < ticks; ++i) sb.health = sb.most, tick(0, 0, 0);
  if (guard.stage != GS_FIGHTS || eclipse_about() != what) printf("  wanted %d with %d, it is %d with %d\n", what, lights, eclipse_about(), sb.lights);
  gis(guard.stage == GS_FIGHTS && eclipse_about() == what, "it is about that light");
}
static int bits_of(int v){
  int n = 0;
  for (int i = 0; i < 8; ++i) n += v >> i & 1;
  return n;
}
static void falls_down(int ticks){
  before_heart();
  gwakes();
  for (int i = 0; i < 900 && guard.stage != GS_FALLS; ++i) tick(0, 0, 0);
  gis(guard.stage == GS_FALLS, "it falls");
  idle(ticks, 0);
}
/* Beside it, and a hand on it. */
static void lays_hand(void){
  for (int i = 0; i < 600 && !end_given(); ++i){
    if (i > 170) player_place(guard.x + (7 << 16), guard.floor, guard.z, 32768);
    tick(i % 20 < 3 ? IN_USE : 0, 0, 0);
  }
  gis(end_given(), "one can lay a hand on it");
}

static void etest(void){
  char what[100];
  gbad = 0;
  mob_alone = 1;
  geode_goto(ECLIPSE);
  gear();
  sb.mode = SB_SURVIVAL;
  int x = EDGE_X - win_x;
  int z = EDGE_Z - win_z;
  /* Somebody has lived here; the stone has been taken away, but it comes back. */
  for (int k = 0; k < 6; ++k) set_block(x + 8 + k, EDGE_Y, z + 9, BLOCK_PLANKS);
  set_block(x + 8, EDGE_Y + 1, z + 9, BLOCK_TORCH);
  set_block(x - 10, EDGE_Y, z - 12, BLOCK_CHEST);
  set_block(x + 14, EDGE_Y - 1, z, BLOCK_AIR);
  set_block(x + 14, EDGE_Y - 2, z, BLOCK_AIR);
  set_block(x, EDGE_Y + 1, z, BLOCK_AIR);
  idle(120, 0);
  gis(world_get(x, EDGE_Y + 1, z) == BLOCK_SOCKET, "the stone comes back");
  disc_look(1);
  sb.hearts = 127;
  before_heart();
  gwakes();
  gis(guard.stage == GS_NONE, "with seven hearts it does not wake");
  sb.hearts = 255;
  /* In each of its lights: die, go away, save and quit. */
  for (int h = 0; h < 8; ++h){
    about(255 & ~(1 << h), h, 90 + h * 20);
    dies();
    sprintf(what, "dead at light %d", h);
    eis(what);
    gis(bits_of(sb.lights) == 6, "one light less");
    gis(sb.grave.realm < 0 && pack_count(ITEM_ROAST_MEAT) == gfood, "with everything one had");
    about(255 & ~(1 << h), h, 70 + h * 9);
    quits();
    sprintf(what, "quit at light %d", h);
    before_heart();
    eis(what);
    gis(bits_of(sb.lights) == 7, "the lights one had");
    about(255 & ~(1 << h), h, 75);
    player_place(guard.x + (40 << 16), guard.floor + (2 << 16), guard.z, 0);
    pl.flying = 1;
    for (int i = 0; i < 260 && guard.stage != GS_NONE; ++i) pl.vy = 0, player_place(guard.x + (40 << 16), guard.floor + (2 << 16), guard.z, 0), tick(0, 0, 0);
    pl.flying = 0;
    before_heart();
    sprintf(what, "gone at light %d", h);
    eis(what);
  }
  /* It cannot be fallen out of. */
  about(0xFE, 0, 100);
  player_place(guard.x + (31 << 16), guard.floor - (60 << 16), guard.z, 0);
  sb.health = 20;
  idle(30, 0);
  gis(guard.stage == GS_FIGHTS && pl.y >> 16 == EDGE_Y && sb.health >= 9, "whoever falls is back on the disc");
  /* In the dark, and in the last minute. */
  for (int k = 9; k < 11; ++k){
    about(255, k, 40);
    dies();
    eis(k == 9 ? "dead in the dark" : "dead in the last minute");
    about(255, k, 100);
    quits();
    before_heart();
    eis(k == 9 ? "quit in the dark" : "quit in the last minute");
  }
  /* It falls: before a hand is on it it is found lying again, and after that it is done. */
  static int whens[7] = {20, 80, 250, 0, 0, 0, 0};
  for (int k = 0; k < 3; ++k){
    sb.lights = 511;
    falls_down(whens[k]);
    if (k == 1) sb.mode = SB_SURVIVAL, dies();
    else quits();
    before_heart();
    eis("broken off while it falls or lies");
    gis(sb.lights == 511 && !(sb.beaten >> 8 & 1), "it still lies there");
  }
  static int after[4] = {60, 460, 650, 1150};
  for (int k = 0; k < 4; ++k){
    sb.lights = 511;
    sb.beaten = 0;
    set_block(EDGE_X - win_x, EDGE_Y + 1, EDGE_Z - win_z, BLOCK_SOCKET);
    falls_down(10);
    lays_hand();
    idle(after[k], 0);
    printf("  %d ticks after the hand: stage %d, star %d\n", after[k], guard.stage, end_star());
    quits();
    before_heart();
    idle(60, 0);
    eis("quit after the hand");
    gis(sb.beaten >> 8 & 1 && end_star() == 2 && !sb.lights, "it is done, and the star shines");
    gis(world_get(EDGE_X - win_x, EDGE_Y + 1, EDGE_Z - win_z) == BLOCK_SOCKET_LIT, "the stone burns");
  }
  /* And once without a break. */
  sb.lights = 511;
  sb.beaten = 0;
  falls_down(10);
  lays_hand();
  int t = 0;
  while (guard.stage != GS_NONE && t < 4000) tick(0, 0, 0), t += 1;
  gis(end_shown(), "at the end there is the page");
  printf("  from the hand to the page %d ticks\n", t);
  idle(200, 0);
  gis(end_shown(), "it stays");
  idle(3, IN_FORWARD);
  idle(40, 0);
  gis(!end_shown() && sand_flies(), "it goes, and one can fly");
  before_heart();
  eis("after the end");
  gwakes();
  gis(end_shown() && guard.stage == GS_NONE, "a hand on the stone shows the page again");
  idle(100, 0);
  idle(3, IN_JUMP);
  idle(40, 0);
  gis(sb.hearts == 255, "the hearts are one's own");
  gis(!sb.lost[0].count && pl.y > 0, "alive");
  printf("the Eclipse: %s\n", gbad ? "NOT GOOD" : "all as it should be");
}

static void gtest(int heart){
  if (heart == ECLIPSE){
    etest();
    return;
  }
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
  sand_load(0, 1);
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
  sand_load(0, 1);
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
    gwakes();
    return 1;
  }
  if (!strcmp(word, "gphase") && gheart == ECLIPSE){
    struct Where w;
    if (guard.stage != GS_NONE) guard_again(&w);
    pl.lost = 0;
    sb.lights = 0;
    gwakes();
    eclipse_wins((int)v[0] - 1);
    for (int i = 0; i < 1200 && !(guard.stage == GS_FIGHTS && eclipse_about() != 8); ++i) sb.health = sb.most, tick(0, 0, 0);
    printf("the Eclipse with %d lights, it is about %d\n", eclipse_count(), eclipse_about());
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
  if (!strcmp(word, "glights")){
    glights = (int)v[0];
    sb.lights = glights;
    return 1;
  }
  if (!strcmp(word, "gone")){
    /* One light alone: how long somebody needs who fights as the test player does. */
    struct Where w;
    int h = (int)v[0];
    if (guard.stage != GS_NONE) guard_again(&w);
    gear();
    before_heart();
    pl.lost = 0;
    sb.lights = 255 & ~(1 << h);
    gwakes();
    gfresh();
    for (int i = 0; i < 1200 && !(guard.stage == GS_FIGHTS && eclipse_about() == h); ++i) gbot();
    int t = 0;
    for (; t < 60 * (v[1] > 0 ? (int)v[1] : 90) && eclipse_about() == h && !pl.lost && guard.stage == GS_FIGHTS; ++t) gbot();
    printf("light %d: %s after %.1f s, health %d; ", h, sb.lights == 255 ? "burns" : pl.lost ? "dead" : "NOT YET", t / 60.0, sb.health);
    gline();
    pl.lost = 0;
    return 1;
  }
  if (!strcmp(word, "greset")){
    struct Where w;
    if (guard.stage != GS_NONE) guard_again(&w);
    pl.lost = 0;
    sb.health = sb.most;
    return 1;
  }
  if (!strcmp(word, "gstand")){
    player_place(guard.x + (int)(v[0] * 65536), guard.floor, guard.z + (int)(v[1] * 65536), 32768);
    return 1;
  }
  if (!strcmp(word, "gwind")){
    /* Where the test player would go who wants to be carried up. */
    struct Advice a;
    guard_advice(&a);
    player_place(a.x + (int)(v[0] * 65536), guard.floor, a.z + (int)(v[1] * 65536), guard_way(a.x, a.z) * 16 + 32768 & 65535);
    return 1;
  }
  if (!strcmp(word, "gend")){
    /* All of its lights burn: it falls. */
    for (int i = 0; i < 60 && guard.stage == GS_FIGHTS; ++i) eclipse_wins(8), sb.health = sb.most, tick(0, 0, 0);
    return 1;
  }
  if (!strcmp(word, "gabout")){
    for (int i = 0; i < (int)((v[1] > 0 ? v[1] : 20) * 60) && !(guard.stage == GS_FIGHTS && eclipse_about() == (int)v[0]); ++i) sb.health = sb.most, tick(0, 0, 0);
    return 1;
  }
  if (!strcmp(word, "ghearts")){
    sb.hearts = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "gknows")){
    gknows = (int)v[0];
    return 1;
  }
  if (!strcmp(word, "gslow")){
    gslow = (int)v[0];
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
    for (int i = 0; i < 5; ++i) gspent[i] = 0;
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
    printf("heart %d, item %d coat %d health %d meals %d, react %d heed %d err %d knows %d: won %d of %d in %d s (%d + %d + %d, at most %d), %.1f blows a fight; fell in phase 1: %d, 2: %d, 3: %d; blows", guard.heart, gitem, gcoat, ghealth, gfood,
      bot_react, bot_heed, bot_error, gknows, won, rounds, won ? time / 60 / won : 0, won ? gspent[1] / 60 / won : 0, won ? gspent[2] / 60 / won : 0, won ? gspent[3] / 60 / won : 0, slowest / 60, hits / (double)rounds, falls[1], falls[2], falls[3]);
    for (int i = 0; i < 16; ++i) if (gblames[i]) printf(" %d:%d", i, gblames[i]);
    printf("\n");
    return 1;
  }
  return 0;
}
