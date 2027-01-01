/* The Works. Current wakes the three shops. The Counter is a row of points
 * just outside the brass face, so counting never dirties a light column.
 * Only the main game tick owns the machinery and the walkers. */
#include "game.h"
#include "plat.h"
#include "models.h"
#include "icons.h"

#define CALM 1
#define COUNTER 40
#define FIRST_CONTACT 41
#define FIRST_FEED 44
#define FIRST_DOOR 47
#define SHOPS 3
#define CLERKS 7
#define CLERK_SPEED 1201             /* 1.1 blocks per second in 16.16 */
#define CENTURY 3155760000u
static struct Mark* digits;
static struct Mark* sockets[SHOPS];
static struct Mark* feeds[SHOPS];
static struct Mark* doors[SHOPS];
static int opened;
static struct Thing* walkers[CLERKS];
static int nclerks;
static struct Thing* hand;

/* Consecutive signal marks trace each feeder from its sun to the gate.
 * The game thread advances the bright front without adding parts to the
 * circuit. The sun bit owns the display, so a reload can finish it at once. */
#define FIRST_LINE 51
#define DOCK_LEAF 54
#define FIRST_BADGE 55
#define SECOND_SIDE_SIGN 58
#define FIRST_SUN 2
#define ALL_SHOPS 14                  /* sun bits one, two and three */

/* The next bend stays in the loaded mark array for the life of the world. */
struct Line {
  struct Mark* bend;
  int x;
  int y;
  int z;
};
static struct Line lines[SHOPS];
static struct Mark* terminals[SHOPS];
static int lit;

/* Only the first dawn can withdraw the hard leaf behind the shutter.
 * A borrowed switch on the gate alone cannot open this side of the dock.
 * Replace only original cells, including when restoring a saved world. */
static void awaken(int i, int early){
  if (!early) edit_begin();
  for (int side = 0; side <= (i != 0); ++side){
    struct Mark* badge = mark_find(MARK_SIGNAL, side ? SECOND_SIDE_SIGN + i - 1 : FIRST_BADGE + i);
    if (!badge) continue;
    int x = badge->x >> FIX_SHIFT;
    int y = badge->y >> FIX_SHIFT;
    int z = badge->z >> FIX_SHIFT;
    for (int d = -1; d <= 1; ++d){
      int bx = side ? x : x + d;
      int bz = side ? z + d : z;
      for (int dy = -1; dy <= 1; ++dy){
        if (d && dy) continue;
        if (world_get(bx, y + dy, bz) != BLOCK_STAR_OUT) continue;
        if (early) VOX(bx, y + dy, bz) = BLOCK_STAR;
        else set_passing(bx, y + dy, bz, BLOCK_STAR);
      }
    }
  }
  struct Mark* m = mark_find(MARK_SIGNAL, DOCK_LEAF);
  if (!i && m){
    int z = m->z >> FIX_SHIFT;
    for (int x = (m->x >> FIX_SHIFT) - 1; x <= (m->x >> FIX_SHIFT) + 1; ++x){
      for (int y = m->y >> FIX_SHIFT; y <= (m->y >> FIX_SHIFT) + 2; ++y){
        if (world_get(x, y, z) != BLOCK_OLD_SEAL) continue;
        if (early) VOX(x, y, z) = BLOCK_AIR;
        else set_passing(x, y, z, BLOCK_AIR);
      }
    }
  }
  if (!early) edit_end();
  lit |= FIRST_SUN << i;
}

/* Advance by one cell. Skip cut sections without replacing player edits. */
static void advance_line(int i, int early){
  struct Line* l = &lines[i];
  struct Mark* m = l->bend;
  if (!m) return;
  if (world_get(l->x, l->y, l->z) == BLOCK_CABLE){
    if (early) VOX(l->x, l->y, l->z) = BLOCK_CABLE_ON;
    else set_passing(l->x, l->y, l->z, BLOCK_CABLE_ON);
  }
  if (l->x == m->x >> FIX_SHIFT && l->y == m->y >> FIX_SHIFT && l->z == m->z >> FIX_SHIFT){
    m += 1;
    if (m == g_marks + g_mark_count || m->kind != MARK_SIGNAL || m->p[0] != FIRST_LINE + i){
      l->bend = NULL;
      return;
    }
    l->bend = m;
  }
  l->x += fx_clamp((m->x >> FIX_SHIFT) - l->x, -1, 1);
  l->y += fx_clamp((m->y >> FIX_SHIFT) - l->y, -1, 1);
  l->z += fx_clamp((m->z >> FIX_SHIFT) - l->z, -1, 1);
}

/* Marks name the middle of each five-wide sill. The side doors face east
 * and west. On load there are no columns, lights or circuit entries yet. */
static void open_shop(int i, int early){
  struct Mark* m = doors[i];
  if (!m) return;
  int x = m->x >> FIX_SHIFT;
  int y = m->y >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  if (!early) edit_begin();
  for (int j = -2; j <= 2; ++j){
    int bx = i ? x : x + j;
    int bz = i ? z + j : z;
    for (int h = y; h < y + 6; ++h){
      if (world_get(bx, h, bz) != BLOCK_OLD_SEAL) continue;
      if (early) VOX(bx, h, bz) = BLOCK_AIR;
      else set_passing(bx, h, bz, BLOCK_AIR);
    }
  }
  if (!early){
    edit_end();
    sound_at(SFX_GATE_OPEN, m->x, m->y, m->z, 255);
  }
  opened |= 2 << i;
}

/* Each spark feeds two branches with a common stem. Expand the short
 * authored polylines once so the cost of one wavefront stays constant. */
#define FIRST_BRANCH 60
#define BRANCHES 6
#define RUN_MAX 64                  /* longest path in engine.feeders is 56 */
struct Branch {
  int length;
  int cursor;
  int stem;                          /* shared cells below the rail */
  int end;                           /* first unpowered cell */
  int cell[RUN_MAX];
};
static struct Branch rail[BRANCHES];
static int power;
static int dirty;
static int severed;
static int dip;
static int flash;
static int answering;
static int called;
#define FLIGHT_TIME (3*TICKS)
static int sweep;
static int stroke;
static int nose;
#define SWEEP_TIME 54               /* lamp fades over 90 ticks */
#define CASE_PENDING 2              /* save made after pickup, before delivery */
static int last_step;

/* A cold cable put back by hand is just as good as a charged one. */
static int cable(int type){
  return type == BLOCK_CABLE || type == BLOCK_CABLE_ON;
}

/* A break on the vertical feed leaves the stub at the spark alive.
 * The two arms of the rail form one load, so a break on either one
 * drops the pair. Recheck only after material changes or a load. */
static int powered(void){
  int mask = 0;
  for (int i = 0; i < SHOPS; ++i){
    struct Mark* m = feeds[i];
    int live = m && world_get(m->x >> FIX_SHIFT,m->y >> FIX_SHIFT,m->z >> FIX_SHIFT) == BLOCK_SPARK;
    int end = live ? RUN_MAX : 0;
    for (int j = 2*i; j < 2*i+2; ++j){
      struct Branch* b = &rail[j];
      for (int k = 0; k < b->length && k < end; ++k){
        int p = b->cell[k];
        if (!cable(world_get(p&255,p>>16,(p>>8)&255))) end = fx_min(k,b->stem);
      }
    }
    if (end == RUN_MAX) mask |= 1 << i;
    for (int j = 2*i; j < 2*i+2; ++j){
      struct Branch* b = &rail[j];
      b->end = fx_min(end,b->length);
      b->cursor = 0;
    }
  }
  return mask;
}

/* The gauge marks are on the outside of the iron facing. Each cross
 * is a separate small light edit, keeping the update off the far wall. */
#define FIRST_GAUGE 66
/* Update the cross-shaped star gauges on the iron facing for shops in the changed bitmask, writing directly on early load or via edits in play. */
static void gauges(int changed, int early){
  for (int j = 0; j < g_mark_count; ++j){
    struct Mark* m = &g_marks[j];
    int i = m->p[0] - FIRST_GAUGE;
    if (m->kind != MARK_SIGNAL || i < 0 || i >= SHOPS || !(changed & (1 << i))) continue;
    int x = m->x >> FIX_SHIFT;
    int y = m->y >> FIX_SHIFT;
    int z = m->z >> FIX_SHIFT;
    int side = x == 110 || x == 129;
    int type = (power & (1 << i)) ? BLOCK_STAR : BLOCK_STAR_OUT;
    if (!early) edit_begin();
    /* Even offsets select the horizontal bar, odd ones the vertical. */
    for (int k = -2; k <= 2; ++k){
      int d = k/2;
      int u = side ? x : x+d;
      int v = side ? z+d : z;
      int h = y+k%2;
      if (early) VOX(u,h,v) = (unsigned char)type;
      else set_passing(u,h,v,type);
    }
    if (!early) edit_end();
  }
}

/* Clear the south pane and light a short carpet down into the recess.
 * Preserve anything other than glass in the opening on a reload. */
static void unseal(int early){
  if (!early) edit_begin();
  for (int x = 119; x <= 121; ++x){
    for (int y = 10; y <= 13; ++y){
      if (world_get(x,y,122) != BLOCK_GLASS) continue;
      if (early) VOX(x,y,122) = BLOCK_AIR;
      else set_passing(x,y,122,BLOCK_AIR);
    }
    for (int z = 121; z <= 123; ++z){
      if (world_get(x,9,z) != BLOCK_OLD_TILE) continue;
      if (early) VOX(x,9,z) = BLOCK_OLD_WINDOW;
      else set_passing(x,9,z,BLOCK_OLD_WINDOW);
    }
  }
  if (!early){
    edit_end();
    spark_burst(120*FIX_ONE+FIX_HALF,11*FIX_ONE,123*FIX_ONE,0xBFF,32,8000,8);
  }
}

/* Only change intact wire. A cut cable is a separate repair job. */
static void light_cell(struct Branch* b, int early){
  int live = b->cursor < b->end;
  int cell = b->cell[b->cursor++];
  int x = cell & 255;
  int y = cell >> 16;
  int z = (cell >> 8) & 255;
  int type = live ? BLOCK_CABLE_ON : BLOCK_CABLE;
  if (world_get(x,y,z) != (live ? BLOCK_CABLE : BLOCK_CABLE_ON)) return;
  if (early) VOX(x,y,z) = (unsigned char)type;
  else set_passing(x,y,z,type);
}

/* The saved parts determine the settled appearance on load.
 * Duplicated cells of a stem are harmless since light_cell skips them. */
static void lay_rail(void){
  for (int i = 0; i < BRANCHES; ++i){
    struct Branch* b = &rail[i];
    struct Mark* m = mark_find(MARK_SIGNAL,FIRST_BRANCH+i);
    b->length = 0;
    b->stem = 0;
    if (!m) continue;
    int x = m->x >> FIX_SHIFT;
    int y = m->y >> FIX_SHIFT;
    int z = m->z >> FIX_SHIFT;
    while (m < g_marks + g_mark_count && m->kind == MARK_SIGNAL && m->p[0] == FIRST_BRANCH+i && b->length < RUN_MAX){
      x += fx_clamp((m->x >> FIX_SHIFT)-x,-1,1);
      y += fx_clamp((m->y >> FIX_SHIFT)-y,-1,1);
      z += fx_clamp((m->z >> FIX_SHIFT)-z,-1,1);
      if (y < 42) b->stem += 1;
      b->cell[b->length++] = x | z << 8 | y << 16;
      if (x == m->x >> FIX_SHIFT && y == m->y >> FIX_SHIFT && z == m->z >> FIX_SHIFT) m += 1;
    }
  }
  power = powered();
  if (HERE->flags & CALM){
    power = 0;
    unseal(1);
  }
  gauges((1 << SHOPS)-1,1);
  dirty = 0;
  severed = 0;
  dip = 0;
  for (int i = 0; i < BRANCHES; ++i){
    struct Branch* b = &rail[i];
    if (!power) b->end = 0;
    while (b->cursor < b->length) light_cell(b,1);
  }
}

#define FIRST_RISE 4                 /* flags 4, 8 and 16 remember current already delivered */
#define RISE_TICKS 60                /* the lights fly so long from a contact to its sun */
static int rises[SHOPS];             /* ticks until this sun wakes, or 0 */
static int billet;                   /* the place in the stock to which one is on its way + 1, or 0 */
static int billet_time;
/* Resolve signals once, before the circuit list is populated. */
void works_prepare(void){
  digits = mark_find(MARK_SIGNAL, COUNTER);
  hand = NULL;
  opened = 0;
  lit = 0;
  billet = 0;
  for (int i = 0; i < SHOPS; ++i){
    sockets[i] = mark_find(MARK_SIGNAL, FIRST_CONTACT + i);
    rises[i] = 0;
    feeds[i] = mark_find(MARK_SIGNAL, FIRST_FEED + i);
    doors[i] = mark_find(MARK_SIGNAL, FIRST_DOOR + i);
    struct Line* l = &lines[i];
    l->bend = mark_find(MARK_SIGNAL, FIRST_LINE + i);
    terminals[i] = l->bend;
    if (HERE->suns & (FIRST_SUN << i)) awaken(i, 1);
    if (l->bend){
      struct Mark* end = l->bend;
      while (end + 1 < g_marks + g_mark_count && end[1].kind == MARK_SIGNAL &&
             end[1].p[0] == FIRST_LINE + i) end += 1;
      terminals[i] = end;
      l->x = l->bend->x >> FIX_SHIFT;
      l->y = l->bend->y >> FIX_SHIFT;
      l->z = l->bend->z >> FIX_SHIFT;
      if (HERE->suns & (2 << i)) while (l->bend) advance_line(i, 1);
    }
    if ((HERE->suns & ALL_SHOPS) == ALL_SHOPS) open_shop(i, 1);
  }
  lay_rail();
}

/* From the contact that has got its current lights go up to the sun, and it wakes when the
 * last of them is there: whoever has laid the missing wire sees where they fly, and looks up
 * in time. Never remove gate parts while circuit.c is walking its list. The next world tick
 * services the new sun bit, including after a saved dawn. */
#define RISE_LIGHTS 9
static void rise(int i){
  struct Mark* m = sockets[i];
  struct Thing* sun = thing_find(THING_SUN, i + 1);
  /* Current can be only a pulse. The wire's transient on-state is
   * gone on reload even if the light is still travelling. */
  HERE->flags |= FIRST_RISE << i;
  rises[i] = RISE_TICKS;
  if (!sun) return;
  for (int k = 0; k < RISE_LIGHTS; ++k)
    spark_fly(m->x + FIX_HALF, m->y + FIX_HALF, m->z + FIX_HALF, sun->x, sun->y, sun->z, k & 1 ? 0xFFF : 0x6DF, RISE_TICKS - 3 * k);
}

void works_current(int x, int y, int z){
  for (int i = 0; i < SHOPS; ++i){
    struct Mark* m = sockets[i];
    if (!m || rises[i] || (HERE->suns & (2 << i))) continue;
    if ((m->x >> FIX_SHIFT) == x && (m->y >> FIX_SHIFT) == y && (m->z >> FIX_SHIFT) == z){
      audio_effect(SFX_WIRE_PULSE, 225);
      audio_effect(SFX_LAMP_RUSH, 130);
      spark_burst(m->x + FIX_HALF, m->y + FIX_ONE, m->z + FIX_HALF, 0x6DF, 20, 5200, 7);
      rise(i);
    }
  }
}

/* Return 0 off the track, 1 clear, or -1 blocked. The player is an
 * obstacle only on this floor, even where the six circuits overlap. */
static int track(int x, int y, int z, int d){
  x += dir_x[d];
  z += dir_z[d];
  int type = world_get(x, y - 1, z);
  if (type != BLOCK_BRASS && type != BLOCK_PLATE && type != BLOCK_PLATE_ON) return 0;
  if (g_blocks[world_get(x, y, z)].flags & BF_SOLID) return -1;
  if ((pl.x >> FIX_SHIFT) == x && (pl.z >> FIX_SHIFT) == z && fx_abs(pl.y - y * FIX_ONE) < FIX_ONE) return -1;
  return 1;
}

/* a holds a horizontal dir, b the fraction left to the next centre, c the
 * time spent staring at a barrier. Only decide a turn at a cell centre. */
static void clerk(struct Thing* t){
  if (fx_near_hypot(t->x - pl.x, t->z - pl.z) > 70 * FIX_ONE) return;
  int d = t->a;
  if (t->c){
    t->pose = POSE_CLERK_STAND;
    t->c -= 1;
    if (!t->c){
      t->a = d ^ 1;
      t->pose = POSE_CLERK_TURN;
    }
    return;
  }
  if (!t->b){
    int x = t->x >> FIX_SHIFT;
    int y = t->y >> FIX_SHIFT;
    int z = t->z >> FIX_SHIFT;
    int free = track(x, y, z, d);
    if (!free){
      int turn = d < 2 ? 2 : 0;
      if (!track(x, y, z, turn)) turn ^= 1;
      if (track(x, y, z, turn)) d = turn;
      else d ^= 1;
      free = track(x, y, z, d);
    }
    t->a = d;
    if (free != 1){
      t->c = TICKS / 2;
      return;
    }
    t->yaw = (short)(d < 2 ? d * 2048 : d == 2 ? 1024 : 3072);
    t->b = FIX_ONE;
    if (g_ticks - last_step >= TICKS/3 && fx_abs(t->y-pl.y) < 5*FIX_ONE &&
        fx_near_hypot(t->x-pl.x,t->z-pl.z) < 9*FIX_ONE){
      sound_at(SFX_CLERK_STEP, t->x, t->y, t->z, 70);
      last_step = g_ticks;
    }
  }
  int step = fx_min(CLERK_SPEED, t->b);
  t->x += dir_x[d] * step;
  t->z += dir_z[d] * step;
  t->b -= step;
  t->pose = (short)(POSE_CLERK_WALK + (t->timer / 8) % POSES_CLERK_WALK);
}

/* The bridge crane. Its track is square but the trolley can travel out
 * over the hall to work. In flight it keeps its choice until the next
 * stop, so a new problem cannot interrupt a stroke already announced. */
#define PATROL 0
#define FETCH 1
#define AIM 2
#define GRAB 3
#define LIFT 4
#define RETURN 5
#define LOWER 6
#define REST 7
#define HOIST 8
#define STACK 9
#define SET_DOWN 10
#define RELEASE 11
#define CASE_X 124
#define CASE_Y 32
#define CASE_Z 145
#define CASE_REACH 48                     /* slow descent for a load, never a blow */
static int cargo;
static int receiving;
#define HIGH (36 * FIX_ONE)
#define RAIL (42 * FIX_ONE)
#define DECK (30 * FIX_ONE)
#define AIM_TIME 90
#define WARNING 48
#define STROKE 12
#define TRAVEL 4200                  /* 16.16 blocks per tick at full power */
#define SIGHT (10 * FIX_ONE)
#define GOLD 0x5DF
#define HOT 0x26F
#define CELL_MASK 0x00ffffffu
#define PLAYER_TARGET -1
static int fighting;
static int door;
static int grace;
static int approach;
static int crossing;
static int dark;
static int stagger;
static int corner;
static int tx;
static int ty;
static int tz;
static int target;
static int stop_y;
static int fixing;
static int count;
static int scan;
static int closest;
static int best;
/* Original blocks, packed as in edit.c. One entry per changed place,
 * regardless of how often it changes. No scan of the hall is necessary. Memory
 * for EDITS_MAX of them is taken when the first one comes. */
static unsigned* jobs;

/* Only the inside of the walls belongs to the hand. The doors, roof
 * and external cables are outside, even at the instant a gate opens. */
static int inside(int x, int y, int z){
  return x > 90 && x < 150 && z > 90 && z < 150 && y >= 9 && y < 46;
}

/* Keep the first material seen, including air. Circuit state transitions
 * at an already recorded place do not create additional work. */
void works_changed(int x, int y, int z, int before){
  /* push_on moves the last billet first and extends the ram last.
   * Sample the new nose once per stroke, never on retraction. A stroke
   * into the empty bed moves nothing: no light runs and nothing is heard. */
  if (x == 178 && y == 35 && z == 113 && world_get(x,y,z) == BLOCK_MOVER_HEAD && (g_blocks[before].flags & BF_SOLID)){
    stroke = 36;
    nose = x;
    while (nose < 185 && (g_blocks[world_get(nose+1,y,z)].flags & BF_SOLID)) nose += 1;
  }
  if (!hand || (HERE->flags & CALM) || !inside(x, y, z)) return;
  int after = world_get(x,y,z);
  if (cable(before) != cable(after)) severed = 1;
  if (severed || before == BLOCK_SPARK || after == BLOCK_SPARK) dirty = 1;
  if (fixing) return;
  if (!jobs) jobs = (unsigned*)plat_alloc(EDITS_MAX * 4);
  if (!jobs) return;
  unsigned p = (unsigned)(x | z << 8 | y << 16);
  for (int i = 0; i < count; ++i) if ((jobs[i] & CELL_MASK) == p) return;
  if (count < EDITS_MAX) jobs[count++] = p | (unsigned)before << 24;
}

/* Restoring a circuit must update its part, column, light and save entry
 * just like placing it by hand. Never build stone through the player. */
static void restore(int i, int reset){
  unsigned e = jobs[i];
  int x = (int)(e & 255);
  int z = (int)(e >> 8) & 255;
  int y = (int)(e >> 16) & 255;
  int type = (int)(e >> 24);
  if (!reset && (g_blocks[type].flags & BF_SOLID) &&
      fx_abs(x * FIX_ONE + FIX_HALF - pl.x) < BODY_HALF + FIX_HALF &&
      fx_abs(z * FIX_ONE + FIX_HALF - pl.z) < BODY_HALF + FIX_HALF &&
      pl.y < (y + 1) * FIX_ONE && pl.y + BODY_HEIGHT > y * FIX_ONE) return;
  fixing = 1;
  set_block(x, y, z, type);
  fixing = 0;
  count -= 1;
  jobs[i] = jobs[count];
}

/* The hand's timer also drives the pose and warning ring. */
static void phase(int state){
  hand->state = (short)state;
  hand->timer = 0;
  scan = 0;
}

/* Return the first obstruction above a standing player or the rail.
 * Galleries are permanent cover. A slab interposed during a warning
 * can intercept the descending hand even on the last tick. */
static int cover(void){
  int x = pl.x >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  for (int y = (pl.y + BODY_HEIGHT) >> FIX_SHIFT; y < 42; ++y){
    if (g_blocks[world_get(x, y, z)].flags & BF_SOLID) return y;
  }
  return 42;
}

/* The eye stops on the first floor beneath it, including the treads. */
static int landing(void){
  int x = hand->x >> FIX_SHIFT;
  int z = hand->z >> FIX_SHIFT;
  for (int y = (hand->y >> FIX_SHIFT) - 1; y > 8; --y){
    if (g_blocks[world_get(x, y, z)].flags & BF_SOLID) return (y + 1) * FIX_ONE;
  }
  return 9 * FIX_ONE;
}

/* Move without overshoot. Chebyshev normalisation with a small diagonal
 * correction is accurate enough at this scale and avoids a square root. */
static int travel(int x, int z, int speed){
  int dx = x - hand->x;
  int dz = z - hand->z;
  int far = fx_near_hypot(dx, dz);
  if (far <= speed){
    hand->x = x;
    hand->z = z;
    return 1;
  }
  hand->x += fx_mul(fx_div(dx, far), speed);
  hand->z += fx_mul(fx_div(dz, far), speed);
  hand->yaw = (short)fx_atan2(dz, dx);
  return 0;
}

/* Go round the brass shaft when the direct path crosses its footprint.
 * First clear a corner on the present side, then approach from the new
 * side. The two-block margin keeps a carried player off the cog bands. */
static int across(int x, int z, int speed){
  int low = 109 * FIX_ONE;
  int high = 131 * FIX_ONE;
  int a = hand->x;
  int b = hand->z;
  if ((x > low && x < high && z > low && z < high) ||
      (a <= low && x <= low) || (a >= high && x >= high) ||
      (b <= low && z <= low) || (b >= high && z >= high)) return travel(x, z, speed);
  int u = x < 120 * FIX_ONE ? low : high;
  int v = z < 120 * FIX_ONE ? low : high;
  if ((b <= low || b >= high) && a > low && a < high){
    travel(u, b <= low ? low : high, speed);
  } else if ((a <= low || a >= high) && b > low && b < high){
    travel(a <= low ? low : high, v, speed);
  } else if ((a <= low || a >= high) && (b <= low || b >= high)){
    if (x > low && x < high) travel(a, v, speed);
    else travel(u, b, speed);
  } else return travel(x, z, speed);
  return 0;
}

/* Decide in bounded batches. Completed jobs are removed in place before
 * advancing the cursor. Spend two extra blocks of travel to save a feed. */
static void choose_job(void){
  if (!scan){
    closest = -1;
    best = 1000 * FIX_ONE;
  }
  for (int n = 0; n < 24 && scan < count; ++n){
    unsigned e = jobs[scan];
    int x = (int)(e & 255);
    int z = (int)(e >> 8) & 255;
    int y = (int)(e >> 16) & 255;
    int type = (int)(e >> 24);
    int now = world_get(x,y,z);
    if (now == type || (cable(type) && cable(now))){
      count -= 1;
      jobs[scan] = jobs[count];
      continue;
    }
    int dist = fx_near_hypot(x * FIX_ONE + FIX_HALF - hand->x, z * FIX_ONE + FIX_HALF - hand->z);
    if (type == BLOCK_SPARK) dist = fx_max(0,dist-2*FIX_ONE);
    if (dist < best || (dist == best && type == BLOCK_SPARK)){
      best = dist;
      closest = scan;
    }
    scan += 1;
  }
  if (scan < count) return;
  scan = 0;
  int far = fx_near_hypot(pl.x - hand->x, pl.z - hand->z);
  if (fighting && !pl.climbing && !grace && far < SIGHT && far < best && !pl.lost && cover() == 42){
    target = PLAYER_TARGET;
    tx = pl.x;
    ty = pl.y;
    tz = pl.z;
  } else if (closest >= 0){
    target = closest;
    unsigned job = jobs[target];
    tx = (int)(job & 255) * FIX_ONE + FIX_HALF;
    tz = ((int)(job >> 8) & 255) * FIX_ONE + FIX_HALF;
    ty = ((int)(job >> 16) & 255) * FIX_ONE;
  } else return;
  phase(FETCH);
}

/* A brass column stands in front of each side door. Reach the inside
 * lane first, cross the column line in a gap, then turn along the sill. */
static void delivery(void){
  if (approach == 2){
    int lane = door == 1 ? 101 : 139;
    if (across(lane * FIX_ONE + FIX_HALF, crossing, 18000)) approach = 1;
  } else if (approach == 1){
    if (travel(tx, crossing, 18000)) approach = 0;
  } else if (across(tx, tz, 18000)) phase(LOWER);
}

/* A caught player travels with the hand. Release them before any solid
 * obstruction rather than pushing a body through the tower or a ceiling. */
static void carry(void){
  int x = hand->x;
  int z = hand->z;
  int y = hand->y - 2 * FIX_ONE;
  if (hand->state == LIFT){
    y = fx_min(y + 20000, HIGH - 2 * FIX_ONE);
    if (y == HIGH - 2 * FIX_ONE) phase(RETURN);
  } else if (hand->state == RETURN){
    delivery();
    x = hand->x;
    z = hand->z;
  } else y = fx_max(DECK, y - 10000);
  grace = 4 * TICKS;
  if (!body_fits(x, y, z, BODY_HALF, BODY_HEIGHT)){
    phase(PATROL);
    return;
  }
  pl.x = x;
  pl.y = y;
  pl.z = z;
  pl.vx = 0;
  pl.vy = 0;
  pl.vz = 0;
  pl.dig = 0;
  hand->y = y + 2 * FIX_ONE;
  if (hand->state == LOWER && y == DECK) phase(PATROL);
}

/* Strike only the place announced. A near miss throws the player aside.
 * Catching them squarely costs less light but takes them back to the sill. */
static void strike(void){
  int far = fx_near_hypot(pl.x - tx, pl.z - tz);
  if (fighting && !pl.climbing && far < 3 * FIX_ONE && fx_abs(pl.y - ty) < 3 * FIX_ONE){
    int roof = cover();
    if (roof < 42){
      int x = pl.x >> FIX_SHIFT;
      int z = pl.z >> FIX_SHIFT;
      if (world_get(x, roof, z) == BLOCK_OLD_SLAB) set_block(x, roof, z, BLOCK_AIR);
    } else if (far < FIX_ONE && doors[door]){
      player_hurt(FIX_ONE, tx, tz, 0);
      hand->x = pl.x;
      hand->y = pl.y + 2 * FIX_ONE;
      hand->z = pl.z;
      /* Put the player in a recess of the sill, clear of the central
       * lane back to the stacks. The side posts stand at z=119. */
      tx = doors[door]->x + FIX_HALF + (door == 1 ? 1 : door == 2 ? -1 : 2) * FIX_ONE;
      tz = doors[door]->z + FIX_HALF + (door ? 2 : -1) * FIX_ONE;
      crossing = (pl.z < 120 * FIX_ONE ? 114 : 125) * FIX_ONE + FIX_HALF;
      approach = door ? 2 : 0;
      phase(LIFT);
      return;
    } else player_hurt(3 * FIX_ONE, tx, tz, 15000);
  }
  phase(PATROL);
}

/* A high hook brings a missing part down from the magazine. Added
 * blocks go up instead. Never overwrite a player who moved under a load. */
static void unload(void){
  int x = tx >> FIX_SHIFT;
  int y = ty >> FIX_SHIFT;
  int z = tz >> FIX_SHIFT;
  int type = world_get(x,y,z);
  int wanted = (int)(jobs[target] >> 24);
  if (type == wanted || (cable(type) && cable(wanted))){
    /* The player finished it during the warning. Leave their work alone. */
    count -= 1;
    jobs[target] = jobs[count];
    cargo = 0;
    receiving = 0;
    phase(PATROL);
    return;
  }
  if (type && !cargo){
    if (receiving && type == BLOCK_CRATE) HERE->flags |= CASE_PENDING;
    cargo = type;
    fixing = 1;
    set_block(x,y,z,BLOCK_AIR);
    fixing = 0;
    if (!(jobs[target] >> 24)) restore(target, 0);
    phase(HOIST);
  } else {
    if (!type && cargo) restore(target, 0);
    receiving = 0;
    cargo = 0;
    phase(RELEASE);
  }
  sound_at(hand->state == HOIST ? SFX_HAND_GRIP : SFX_HAND_RELEASE, tx, ty, tz, 230);
}

/* A receiving job has a named shelf. Once an ordinary load rises out
 * of reach the overhead store takes it. Hands open before moving away. */
static void stow(void){
  if (hand->state == HOIST){
    int speed = receiving ? 5200 : 37000;
    int top = receiving ? 34 * FIX_ONE + FIX_HALF : RAIL;
    hand->y = fx_min(top, hand->y + speed);
    if (hand->y < top) return;
    if (receiving && cargo == BLOCK_CRATE) phase(STACK);
    else {
      sound_at(SFX_HAND_RELEASE, hand->x,hand->y,hand->z,185);
      spark_burst(hand->x,hand->y-FIX_ONE,hand->z,GOLD,5,2400,6);
      hand->y = HIGH;
      cargo = 0;
      receiving = 0;
      phase(PATROL);
    }
  } else if (hand->state == STACK){
    if (travel(CASE_X * FIX_ONE + FIX_HALF, CASE_Z * FIX_ONE + FIX_HALF, 1950)) phase(SET_DOWN);
  } else if (hand->state == SET_DOWN){
    hand->y = fx_max((CASE_Y+1)*FIX_ONE, hand->y - 4000);
    if (hand->y > (CASE_Y+1)*FIX_ONE) return;
    HERE->flags &= ~CASE_PENDING;
    if (world_get(CASE_X,CASE_Y,CASE_Z) == BLOCK_AIR &&
        (fx_abs(hand->x-pl.x) >= BODY_HALF + FIX_HALF ||
         fx_abs(hand->z-pl.z) >= BODY_HALF + FIX_HALF ||
         pl.y + BODY_HEIGHT <= CASE_Y * FIX_ONE || pl.y >= hand->y)){
      fixing = 1;
      set_block(CASE_X,CASE_Y,CASE_Z,BLOCK_CRATE);
      fixing = 0;
      sound_at(SFX_HAND_RELEASE, hand->x, hand->y, hand->z, 235);
      spark_burst(hand->x, hand->y, hand->z, GOLD, 8, 2500, 6);
    }
    receiving = 0;
    cargo = 0;
    phase(RELEASE);
  } else if (hand->timer >= 16) phase(PATROL);
}

/* During the descent the chosen cell stays fixed. Lift clear before
 * searching again so every individual stroke has a visible end. */
static void work(int speed){
  int t = hand->timer;
  if (hand->state >= HOIST){
    stow();
    return;
  }
  if (hand->state >= LIFT){
    carry();
    return;
  }
  /* One sixth of the clear stroke down to the ring per dead feed.
   * Carry players at full height so they still clear the upper deck. */
  int high = HIGH - dark * 2 * FIX_ONE;
  if (hand->state == PATROL){
    if (hand->y != high){
      hand->y += fx_clamp(high-hand->y,-FIX_ONE,2*FIX_ONE);
      return;
    }
    if ((count || fighting) && (scan || t % 3 == 0)) choose_job();
    if (hand->state != PATROL || t < 50) return;
    int x = corner < 2 ? 140 : 100;
    int z = corner == 1 || corner == 2 ? 140 : 100;
    if (across(x * FIX_ONE + FIX_HALF, z * FIX_ONE + FIX_HALF, speed)){
      corner = (corner + 1) & 3;
      phase(PATROL);
    }
  } else if (hand->state == FETCH){
    hand->y += fx_clamp(high-hand->y,-FIX_ONE/4,FIX_ONE/4);
    if (target == PLAYER_TARGET){
      if (!fighting || pl.climbing || cover() != 42 || fx_near_hypot(hand->x - pl.x, hand->z - pl.z) > SIGHT){
        phase(PATROL);
        return;
      }
      tx = pl.x;
      ty = pl.y;
      tz = pl.z;
    }
    if (across(tx, tz, target == PLAYER_TARGET ? speed * 3 : speed)){
      phase(target == PLAYER_TARGET ? GRAB : AIM);
      if (target == PLAYER_TARGET) audio_effect(SFX_DRILL, 195);
      else {
        if (!world_get(tx >> FIX_SHIFT,ty >> FIX_SHIFT,tz >> FIX_SHIFT)) cargo = (int)(jobs[target] >> 24);
        sound_at(SFX_HAND_GRIP, tx, ty, tz, 185);
      }
    }
  } else {
    int delay = hand->state == GRAB ? WARNING : AIM_TIME;
    /* Hold the warning while someone is under the hook. If they
     * step in during descent, take the part back up out of sight. */
    if (hand->state == AIM && !receiving && ty < pl.y+3*FIX_ONE &&
        fx_near_hypot(pl.x-tx,pl.z-tz) < 2*FIX_ONE && t >= delay){
      hand->timer = delay-1;
      hand->y = high;
      return;
    }
    int bottom = fx_min(ty + FIX_ONE, high);
    int duration = hand->state == GRAB ? STROKE : receiving ? CASE_REACH : 24;
    if (t > delay) hand->y = high - (high - bottom) / duration * (t - delay);
    if (t >= delay + duration){
      if (hand->state == GRAB){
        g_quake = 25;
        sound_at(SFX_MOVER, tx, ty, tz, 250);
        strike();
      } else unload();
    }
  }
}

/* Return the arm and all changed blocks on a lost attempt. */
static void restart(void){
  edit_begin();
  while (count){
    unsigned e = jobs[count-1];
    if (count <= 12)
      spark_burst((e&255)*FIX_ONE+FIX_HALF, ((e>>16)&255)*FIX_ONE+FIX_HALF,
                  ((e>>8)&255)*FIX_ONE+FIX_HALF,GOLD,6,5200,7);
    restore(count-1,1);
  }
  if (HERE->flags & CASE_PENDING){
    fixing = 1;
    if (!world_get(120,30,145)) set_block(120,30,145,BLOCK_CRATE);
    fixing = 0;
    HERE->flags &= ~CASE_PENDING;
  }
  edit_end();
  HERE->lamp = door == 2 ? 9 : 10;
  audio_effect(SFX_GATE_CLOSE,205);
  hand->y = HIGH;
  receiving = 0;
  cargo = 0;
  dark = 0;
  stagger = 0;
  corner = 0;
  phase(PATROL);
}

/* With all three seals up, bring the idle hand to the receiving bay.
 * Let an arriving player see the warning, stroke and removal of a crate
 * before becoming a target. A real edit or another entrance takes priority. */
static int receive_load(void){
  if (count || hand->state != PATROL || (HERE->suns & ALL_SHOPS) != ALL_SHOPS ||
      world_get(120, 30, 145) != BLOCK_CRATE || pl.z < 144 * FIX_ONE || pl.z > 185 * FIX_ONE) return 0;
  int x = 120 * FIX_ONE + FIX_HALF;
  int z = 145 * FIX_ONE + FIX_HALF;
  if (hand->y < HIGH || fx_abs(pl.x-x) >= (fighting ? 3 : 24)*FIX_ONE) return 0;
  /* The shop route crosses at z=155. Wait for a person to turn into
   * the doorway so the entire lift happens in front of them. */
  if (across(x, z, TRAVEL * 3) && pl.z < 154 * FIX_ONE && fx_abs(pl.x-x) < 3 * FIX_ONE){
    /* The packing case is meant to go. Queue the same job as for a
     * player's extra block so the arm uses its normal timing and sound. */
    receiving = 1;
    grace = fx_max(grace,2*TICKS);
    works_changed(120, 30, 145, BLOCK_AIR);
    choose_job();
  }
  return 1;
}

/* A pulled spark sends a wave up the line. An actual gap must be
 * obvious at once, including when the player cuts several in a row. */
static void current(void){
  int now = dirty ? powered() : power;
  dirty = 0;
  if (dip) dip -= 1;
  if (flash) flash -= 1;
  if (answering){
    answering -= 1;
    if (!answering){
      flash = TICKS/2;
      for (int i = 0; i < SHOPS; ++i){
        if (!(called & now & (1 << i))) continue;
        struct Mark* m = feeds[i];
        spark_burst(m->x+FIX_HALF,m->y+FIX_HALF,m->z+FIX_HALF,GOLD,12,4400,8);
      }
    }
  }
  fixing = 1;
  int changed = now ^ power;
  if (changed){
    for (int i = 0; i < SHOPS; ++i){
      if (!((power ^ now) & (1 << i))) continue;
      struct Mark* m = feeds[i];
      spark_burst(m->x+FIX_HALF,m->y+FIX_HALF,m->z+FIX_HALF,GOLD,15,5800,7);
      if (!(now & (1 << i))){
        stagger = 36;
        dip = TICKS/2;
      }
    }
    audio_effect((power & ~now) ? SFX_SPARK : SFX_WIRE_PULSE, 225);
    if ((power & ~now) && now) audio_effect(SFX_HAND_WIND_DOWN, 145);
    power = now;
    gauges(changed,0);
  }
  dark = 0;
  for (int i = 0; i < SHOPS; ++i) if (!(now & (1 << i))) dark += 1;
  for (int j = 0; j < BRANCHES; ++j){
    struct Branch* b = &rail[j];
    if (!power) b->end = 0;
    if (severed){
      while (b->cursor < b->length) light_cell(b,0);
    } else if (b->cursor < b->length) light_cell(b,0);
  }
  severed = 0;
  fixing = 0;
  if (g_ticks % 6 == 0 || changed){
    int distance = fx_near_hypot(hand->x-pl.x,hand->z-pl.z) >> FIX_SHIFT;
    audio_hum(HUM_ENGINE, fx_max(0, 32-distance) * (SHOPS-dark) * 2);
    /* The engine chugs at a fixed pitch. Its singing overtone steps
     * down by whole tones (C sharp, B, A), audible across the floor. */
    int level = fighting ? 92 : fx_max(0, 28-distance)*3;
    audio_hum(HUM_BELL_1, dark == 0 ? level : 0);
    audio_hum(HUM_BELL_4, dark == 1 ? level : 0);
    audio_hum(HUM_BELL_0, dark == 2 ? level : 0);
  }
}

/* The three feeds are read directly. No dependence on dig order, the
 * source of a blast, or whether the player replaced an earlier spark. */
static void foreman(void){
  current();
  if (HERE->flags & CALM){
    hand->y = fx_max(stop_y, hand->y - 7200);
    return;
  }
  if (grace) grace -= 1;
  if (fighting && pl.lost && !sweep){
    sweep = SWEEP_TIME;
    hand->y = HIGH;
    stagger = 0;
    audio_effect(SFX_HAND_RELEASE, 210);
  }
  if (sweep){
    /* Cross the front rail once while the lamp gutters. All repairs
     * land together halfway through, before the wake changes worlds. */
    sweep -= 1;
    hand->x = 100*FIX_ONE + FIX_HALF + (SWEEP_TIME-sweep)*(40*FIX_ONE/SWEEP_TIME);
    hand->z = 140*FIX_ONE + FIX_HALF;
    if (sweep%4 == 0) spark_burst(hand->x, HIGH, hand->z, GOLD, 4, 4500, 6);
    if (sweep == SWEEP_TIME/2) restart();
    if (sweep) return;
  }
  int here = !pl.lost && inside(pl.x >> FIX_SHIFT, pl.y >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  if (here != fighting){
    fighting = here;
    if (here) door = pl.z > 144 * FIX_ONE ? 0 : pl.x < 120 * FIX_ONE ? 1 : 2;
    audio_music(here ? MUSIC_GREAT_WORKS : MUSIC_WORKS);
    audio_layers(here ? 3 : 31);
  }
  if (dark == SHOPS){
    cargo = 0;
    receiving = 0;
    stagger = 0;
    HERE->flags &= ~CASE_PENDING;
    HERE->flags |= CALM;
    stop_y = landing();
    phase(REST);
    unseal(0);
    answering = 0;
    flash = 0;
    audio_music(MUSIC_WORKS);
    audio_layers(31);
    audio_effect(SFX_HAND_WIND_DOWN, 240);
    audio_moment(MOMENT_FOUND, 0);
    save_write();
    return;
  }
  if (stagger){
    stagger -= 1;
    /* things_tick advanced this clock. Keep the full warning after a stall. */
    hand->timer -= 1;
  } else if (!receive_load()) work(TRAVEL - dark * (TRAVEL / 6));
}

/* Recreate the walkers at valid points on the six strips. */
void works_begin(void){
  /* The mark list and the sun are both available now. */
  for (int i = 0; i < SHOPS; ++i){
    if (sockets[i] && (HERE->flags & (FIRST_RISE << i))) rise(i);
  }
  count = 0;
  receiving = 0;
  cargo = 0;
  fixing = 0;
  fighting = 0;
  grace = 0;
  nclerks = 0;
  last_step = g_ticks - TICKS/3;
  sweep = 0;
  stroke = 0;
  flash = 0;
  answering = 0;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_CREATURE) continue;
    if (m->p[0] == 5 && nclerks < CLERKS){
      struct Thing* t = thing_new(THING_CLERK, m->x, m->y, m->z);
      if (!t) continue;
      walkers[nclerks++] = t;
      t->model = MODEL_CLERK;
      t->yaw = (short)m->yaw;
      int q = ((m->yaw + 512) >> 10) & 3;
      t->a = (q >> 1) + ((q & 1) << 1);
    }
    if (m->p[0] == 7) hand = thing_new(THING_FOREMAN, m->x, m->y, m->z);
  }
  if (hand){
    /* The beam supplies a brightness floor. Draw the hand with its arm. */
    hand->model = -1;
    hand->y = HIGH;
    corner = 0;
    stagger = 0;
    dark = 0;
    phase(PATROL);
    if (HERE->flags & CALM){
      stop_y = landing();
      hand->y = stop_y;
      phase(REST);
    } else {
      if (HERE->flags & CASE_PENDING){
        receiving = 1;
        cargo = BLOCK_CRATE;
        hand->x = 120*FIX_ONE+FIX_HALF;
        hand->z = CASE_Z*FIX_ONE+FIX_HALF;
        hand->y = 34*FIX_ONE+FIX_HALF;
        phase(STACK);
      }
      /* A saved game can resume in the middle of a repair. The signal
       * records are independent of the edited cells beneath them. */
      for (int i = 0; i < SHOPS; ++i){
        struct Mark* m = feeds[i];
        if (m && world_get(m->x >> FIX_SHIFT, m->y >> FIX_SHIFT, m->z >> FIX_SHIFT) != BLOCK_SPARK)
          works_changed(m->x >> FIX_SHIFT, m->y >> FIX_SHIFT, m->z >> FIX_SHIFT, BLOCK_SPARK);
      }
      /* Both arms share a stem. works_changed coalesces the duplicate
       * coordinates, so a reload still costs one trip per missing piece. */
      for (int j = 0; j < BRANCHES; ++j){
        struct Branch* b = &rail[j];
        for (int k = 0; k < b->length; ++k){
          int p = b->cell[k];
          if (!cable(world_get(p&255,p>>16,(p>>8)&255)))
            works_changed(p&255,p>>16,(p>>8)&255,BLOCK_CABLE_ON);
        }
      }
    }
  }
  for (int i = 0; i < thing_count; ++i){
    if (things[i].kind == THING_PROP && things[i].model == MODEL_MACHINIST) things[i].pose = POSE_MACHINIST_SIT;
  }
}

/* Keep the fingers and the narrowing beam on the same clock. */
static void pose_hand(void){
  int curl = 0;
  if (hand->state == AIM || hand->state == GRAB){
    int delay = hand->state == GRAB ? WARNING : AIM_TIME;
    curl = fx_min(4, 1 + hand->timer * 3 / delay);
  } else if (hand->state == RELEASE) curl = fx_max(0, 4 - hand->timer / 4);
  else if (hand->state >= LIFT && hand->state != REST) curl = 4;
  if (cargo) curl = 3;
  int dim = hand->state == REST || (stagger && (stagger & 4));
  hand->pose = (short)((dim ? POSE_FOREMAN_OPEN_DARK : POSE_FOREMAN_OPEN) + curl);
}

/* What the casting stage lacks asks for itself, as everywhere in these worlds: a drop falls on
 * it. First that is the gap in the lead to the ram; then, as long as the row does not reach
 * the crane, the place before the ram that it leaves empty with every stroke. From the stock
 * of billets beside it lights go there from time to time. */
#define STAGE_GAP 175                /* x; all of it lies at y 35, z 113 */
#define STAGE_BED 178
#define STAGE_LIP 185
#define STAGE_NEAR (40 * FIX_ONE)
#define STAGE_TOP (45 * FIX_ONE)
#define STOCK_LIGHTS 5
#define STOCK_PACE 390               /* ticks */
static void stage_asks(void){
  if ((HERE->suns & (FIRST_SUN << 2)) || fx_abs(pl.x - STAGE_BED * FIX_ONE) > STAGE_NEAR || fx_abs(pl.z - 113 * FIX_ONE) > STAGE_NEAR) return;
  int z = 113 * FIX_ONE + FIX_HALF;
  if (world_get(STAGE_GAP, 35, 113) == BLOCK_AIR){
    light_drips(STAGE_GAP * FIX_ONE + FIX_HALF, STAGE_TOP, z, 0, 4);
    return;
  }
  int bed = world_get(STAGE_BED, 35, 113);
  if ((bed != BLOCK_AIR && bed != BLOCK_MOVER_HEAD) || (g_blocks[world_get(STAGE_LIP, 35, 113)].flags & BF_SOLID)) return;
  light_drips(STAGE_BED * FIX_ONE + FIX_HALF, STAGE_TOP, z, 0, 5);
  if (g_ticks % STOCK_PACE || world_get(176, 36, 118) != BLOCK_STONE) return;
  for (int i = 0; i < STOCK_LIGHTS; ++i)
    spark_fly(176 * FIX_ONE + FIX_HALF, 38 * FIX_ONE, 118 * FIX_ONE + FIX_HALF, STAGE_BED * FIX_ONE + FIX_HALF, 36 * FIX_ONE, z, GOLD, 40 + i * 6);
}

/* The drill by the furnace opens the tap of its pot. From then on melt runs over the bank into
 * the channel, and now and then a light goes from there to the casting stage: when it arrives,
 * a billet that was taken from the stock lies there again. */
#define TAP_X 186
#define TAP_Y 31
#define TAP_Z 90
#define TAP_NEAR (60 * FIX_ONE)
#define TAP_HISS 95                  /* ticks */
#define STOCK 16                     /* billets: four in a row, two rows, two layers */
#define BILLET_PACE 200              /* ticks from one to the next */
#define BILLET_FLIGHT 75
static void tap(void){
  int type = world_get(TAP_X, TAP_Y, TAP_Z);
  if (type == BLOCK_AIR){
    set_block(TAP_X, TAP_Y, TAP_Z, BLOCK_LAVA);
    set_block(TAP_X - 1, TAP_Y, TAP_Z, BLOCK_LAVA);
    set_block(TAP_X - 1, TAP_Y - 1, TAP_Z, BLOCK_LAVA);
    spark_burst(TAP_X * FIX_ONE, TAP_Y * FIX_ONE + FIX_HALF, TAP_Z * FIX_ONE + FIX_HALF, HOT, 60, 6000, 8);
    sound_at(SFX_EMBER_HISS, TAP_X * FIX_ONE, TAP_Y * FIX_ONE, TAP_Z * FIX_ONE, 255);
  }
  if (type != BLOCK_LAVA || fx_abs(pl.x - TAP_X * FIX_ONE) > TAP_NEAR || fx_abs(pl.z - TAP_Z * FIX_ONE) > TAP_NEAR) return;
  /* Drops run down over the front of the bank. */
  if (g_ticks % 3 == 0)
    spark((TAP_X - 1) * FIX_ONE - 5000, (TAP_Y + 1) * FIX_ONE, TAP_Z * FIX_ONE + 9000 + (g_ticks % 48000) * 7919 % 48000, -700, -3400, 0, g_ticks % 2 ? HOT : GOLD, 38, 8);
  if (g_ticks % TAP_HISS == 0) sound_at(SFX_EMBER_HISS, TAP_X * FIX_ONE, TAP_Y * FIX_ONE, TAP_Z * FIX_ONE, 95);
  if (!billet && g_ticks % BILLET_PACE == 0){
    for (int i = 0; i < STOCK && !billet; ++i) if (world_get(174 + (i & 3), 36 + (i >> 3), 118 + ((i >> 2) & 1)) == BLOCK_AIR) billet = i + 1;
    billet_time = BILLET_FLIGHT;
    if (!billet) return;
    for (int k = 0; k < STOCK_LIGHTS; ++k)
      spark_fly(TAP_X * FIX_ONE, TAP_Y * FIX_ONE, TAP_Z * FIX_ONE + FIX_HALF, (174 + ((billet - 1) & 3)) * FIX_ONE + FIX_HALF, 37 * FIX_ONE, 119 * FIX_ONE, k & 1 ? HOT : GOLD, BILLET_FLIGHT - 5 * k);
  }
  if (!billet || --billet_time > 0) return;
  int x = 174 + ((billet - 1) & 3);
  int y = 36 + ((billet - 1) >> 3);
  int z = 118 + (((billet - 1) >> 2) & 1);
  billet = 0;
  /* Not into somebody who stands there. */
  if (world_get(x, y, z) != BLOCK_AIR || (fx_abs(pl.x - x * FIX_ONE - FIX_HALF) < FIX_ONE && fx_abs(pl.z - z * FIX_ONE - FIX_HALF) < FIX_ONE && fx_abs(pl.y - y * FIX_ONE) < 2 * FIX_ONE)) return;
  set_block(x, y, z, BLOCK_STONE);
  sound_at(SFX_PLACE_STONE, x * FIX_ONE, y * FIX_ONE, z * FIX_ONE, 230);
}

/* Service the deferred openings after circuit propagation. */
void works_tick(void){
  if (stroke){
    stroke -= 1;
    if (!stroke && nose > 178){
      sound_at(nose == 185 ? SFX_PLACE_METAL : SFX_PLACE_STONE, nose*FIX_ONE, 36*FIX_ONE,113*FIX_ONE,255);
      if (nose == 185) spark_burst(186*FIX_ONE,36*FIX_ONE,113*FIX_ONE+FIX_HALF,GOLD,14,4200,8);
    }
  }
  for (int i = 0; i < SHOPS; ++i){
    if (rises[i] && --rises[i] == 0){
      HERE->flags &= ~(FIRST_RISE << i);
      realm_sun(i + 1);
    }
    if (HERE->suns & (FIRST_SUN << i)){
      if (!(lit & (FIRST_SUN << i))) awaken(i, 0);
      advance_line(i, 0);
    }
    if ((HERE->suns & ALL_SHOPS) == ALL_SHOPS && !(opened & (2 << i))) open_shop(i, 0);
  }
  if (hand){
    foreman();
    pose_hand();
  }
  for (int i = 0; i < nclerks; ++i) clerk(walkers[i]);
  stage_asks();
  tap();
}

/* A light that respects opaque walls and the frame's shared spot limit. */
static void point(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots++];
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

/* A caller stands in a narrow hole in the crystal. As for a lamp
 * selection, the reply alone is visible through the casing. Let the
 * three points separate before sending them to their powered cages. */
static void reply(struct Frame* f){
  int t = FLIGHT_TIME - answering;
  for (int i = 0; i < SHOPS; ++i){
    if (!(called & power & (1 << i))) continue;
    struct Mark* m = feeds[i];
    for (int j = 0; j < 6; ++j){
      int step = t - j*4;
      if (step < 0 || f->spots == SPOTS_MAX) break;
      int a = fx_max(0, step-30)*256/(FLIGHT_TIME-30);
      int p = a*a/256*(768-2*a)/256;
      int spread = fx_min(24,step)*1350*(256-p)/256;
      int x = 120*FIX_ONE+FIX_HALF + (m->x-120*FIX_ONE)/256*p;
      int z = 120*FIX_ONE+FIX_HALF + (m->z-120*FIX_ONE)/256*p;
      int y = 11*FIX_ONE+FIX_HALF + (m->y-11*FIX_ONE)/256*p;
      if (i < 2) x += i ? spread : -spread;
      else y -= spread;
      point(f,x,y,z,fx_max(2,6+p/9-j*2),i==2 ? 0xBFF : GOLD,8-j);
      f->spot[f->spots-1].over = 1;
    }
  }
}

/* Pulses skim the inner face of each riser and the underside of the
 * rail. Draw the common stem only once, and never light a missing cell. */
static void stream(struct Frame* f){
  if (fx_abs(pl.x-120*FIX_ONE) > 45*FIX_ONE || fx_abs(pl.z-120*FIX_ONE) > 48*FIX_ONE) return;
  for (int j = 0; j < BRANCHES; ++j){
    struct Branch* b = &rail[j];
    for (int k = (g_ticks/4)%10; k < b->length; k += 10){
      int cell = b->cell[k];
      int x = cell & 255;
      int y = cell >> 16;
      int z = (cell >> 8) & 255;
      if ((j & 1) && y < 42) continue;
      if (world_get(x,y,z) != BLOCK_CABLE_ON) continue;
      int a = x*FIX_ONE + FIX_HALF;
      int h = y*FIX_ONE + FIX_HALF;
      int c = z*FIX_ONE + FIX_HALF;
      if (y >= 41) h -= 42000;
      else {
        c += z < 120 ? 42000 : -42000;
        h += (g_ticks%4-2)*(FIX_ONE/4);
      }
      point(f,a,h,c,flash ? 35 : 16,flash ? 0xFFF : GOLD,7);
    }
  }
}

/* The visible circle and the target test share a radius. During a
 * warning it draws inward to the footprint of the blow. */
static void crane(struct Frame* f){
  if (fx_near_hypot(hand->x - pl.x, hand->z - pl.z) > 85 * FIX_ONE) return;
  int still = hand->state == REST;
  int warning = hand->state == AIM || hand->state == GRAB;
  int delay = hand->state == GRAB ? WARNING : AIM_TIME;
  int dim = still || (stagger && (stagger & 4));
  int x = hand->x + (stagger ? fx_sin(stagger * 1230) / 5 : 0);
  int z = hand->z;
  int wrist = hand->y - fx_min(stagger,36-stagger) * 6200;
  /* Three separate bulbs face the observer on the wrist collar. */
  int angle = fx_atan2(pl.z-z, pl.x-x);
  for (int i = 0; i < SHOPS; ++i){
    if (!(power & (1 << i))) continue;
    int a = angle + (i-1)*360;
    point(f,x+fx_cos(a)*2,wrist+3*FIX_ONE,z+fx_sin(a)*2,16,GOLD,6);
  }
  int eye = answering || flash ? fx_atan2(120*FIX_ONE-z,120*FIX_ONE-x) : hand->yaw;
  for (int y = wrist; y < RAIL && f->models < DRAWN_MODELS; y += FIX_ONE){
    int palm = y == wrist;
    struct ModelDraw* m = &f->model[f->models++];
    m->model = (short)(palm ? MODEL_FOREMAN : MODEL_FOREMAN_ARM);
    m->pose = (short)(palm ? hand->pose : dim ? POSE_FOREMAN_ARM_DARK : POSE_FOREMAN_ARM_LIT);
    m->x = x;
    m->y = y;
    m->z = z;
    m->yaw = eye;
    m->hue = HUE_OWN;
    m->bright = (short)(dim ? 50 : palm ? 210 : 108);
    if (palm) y += 2 * FIX_ONE;
  }
  if (cargo && f->bodies < DRAWN_BODIES){
    struct BodyDraw* d = &f->body[f->bodies++];
    d->which = -cargo;
    d->x = x;
    d->y = wrist - FIX_ONE;
    d->z = z;
    d->yaw = 0;
    d->flash = 0;
  }
  if (dim || hand->state >= LIFT) return;
  if (hand->state == AIM || (hand->state == FETCH && target != PLAYER_TARGET)){
    int y = hand->y + FIX_ONE;
    for (int j = 0; j < 40; ++j)
      point(f, tx + (x-tx)/40*j, ty + FIX_ONE + (y-ty-FIX_ONE)/40*j,
            tz + (z-tz)/40*j, 5, GOLD, 5);
    point(f, tx, ty+FIX_ONE, tz, 15, GOLD, 7);
    return;
  }
  int bottom = (warning ? ty + (hand->state == AIM ? FIX_ONE : 0) : landing()) + 9000;
  int radius = warning ? 3 * FIX_ONE - fx_min(delay, hand->timer) * (FIX_ONE / delay) : SIGHT;
  int colour = warning ? HOT : GOLD;
  int high = hand->y + FIX_ONE;
  for (int i = 0; i < 32; ++i){
    if (!(power & (1 << (i*SHOPS/32)))) continue;
    int a = i * 128 + g_ticks * 3;
    int dx = fx_mul(fx_cos(a), radius);
    int dz = fx_mul(fx_sin(a), radius);
    point(f, x + dx, bottom, z + dz, warning ? 13 : 9, colour, 6);
    if (!(i & 3)){
      for (int j = 1; j < 8; ++j)
        point(f, x + dx / 8 * j, high + (bottom - high) / 8 * j, z + dz / 8 * j, 6, colour, 4);
    }
  }
  if (warning) point(f, x, bottom, z, 28, HOT, 8);
}

/* Trace the underside of an unlit cable backwards from its crown.
 * Up to three pulses fit each run. Measure distance in fifths of a block
 * so the sparks move smoothly at twelve blocks a second. */
#define PULSE_TICKS 5
#define PULSE_PERIOD (4 * TICKS)
/* Draw moving cyan guide pulses backward along an unlit shop feeder polyline from its terminal toward its source. */
static void guide(struct Frame* f, int i){
  struct Mark* m = terminals[i];
  int at = g_ticks % PULSE_PERIOD;
  while (m && m > g_marks && m[-1].kind == MARK_SIGNAL && m[-1].p[0] == FIRST_LINE + i){
    int dx = (m[-1].x - m->x) >> FIX_SHIFT;
    int dy = (m[-1].y - m->y) >> FIX_SHIFT;
    int dz = (m[-1].z - m->z) >> FIX_SHIFT;
    int length = (fx_abs(dx) + fx_abs(dy) + fx_abs(dz)) * PULSE_TICKS;
    while (at < length){
      int offset = at * FIX_ONE / PULSE_TICKS;
      int x = m->x + FIX_HALF + fx_clamp(dx, -1, 1) * offset;
      int y = m->y - FIX_HALF + fx_clamp(dy, -1, 1) * offset;
      int z = m->z + FIX_ONE + FIX_HALF + fx_clamp(dz, -1, 1) * offset;
      point(f, x, y, z, 36, 0x6DF, 10);
      point(f, x, y, z, 15, 0xFFF, 12);
      at += PULSE_PERIOD;
    }
    at -= length;
    m -= 1;
  }
}

/* Only the tips of the real fingers are in front of the near plane
 * during a lift. Show the grip from inside, like the player's own hands.
 * Mirror the knuckles and leave the centre clear to follow the journey. */
static void plate(struct Frame* f, int side, int x, int y, int w, int h, int colour){
  if (y+h <= 0) return;
  if (y < 0){
    h += y;
    y = 0;
  }
  hud_box(f,side ? VIEW_W-x-w : x,y,w,h,colour,0);
}

/* Slide the two pairs down in succession and open them on the way out.
 * The dark steel backs wrap over the brass pins and pale gripping pads. */
static void grip(struct Frame* f){
  int t = hand->state == LIFT ? fx_min(hand->timer,10) : 10;
  if (hand->state == LOWER) t = fx_clamp((hand->y-DECK-2*FIX_ONE)/10000,0,10);
  for (int side = 0; side < 2; ++side){
    for (int j = 0; j < 2; ++j){
      int x = 7 + 34*j + t;
      int y = t*9 - 32 - j*30 + (fx_sin(g_ticks*48+side*2048)>>14);
      plate(f,side,x-4,y-74,31,78,0x123);
      plate(f,side,x-2,y-74,27,72,0x445);
      plate(f,side,x+3,y-74,15,72,0x678);
      plate(f,side,x+18,y-74,4,72,0x9AB);
      plate(f,side,x-5,y-12,34,22,0x123);
      plate(f,side,x-3,y-10,30,16,0x268);
      plate(f,side,x-3,y-9,30,4,0x6BF);
      plate(f,side,x+7,y-8,11,12,0x123);
      plate(f,side,x+9,y-6,7,7,0x7DF);
      plate(f,side,x+2,y+7,26,23,0x123);
      plate(f,side,x+5,y+9,21,18,0x567);
      plate(f,side,x+19,y+9,6,18,0x9AB);
      plate(f,side,x+8,y+24,25,13,0x123);
      plate(f,side,x+10,y+24,21,9,0x89A);
      plate(f,side,x+14,y+25,17,3,0xCDE);
    }
  }
}

/* Put the flash just clear of each glass face. Blinking the reflected
 * light avoids rebuilding the light field on each beat of an answer. */
static void beacons(struct Frame* f){
  if (fx_abs(pl.x-120*FIX_ONE) > 35*FIX_ONE || fx_abs(pl.z-120*FIX_ONE) > 38*FIX_ONE || pl.y >= 46*FIX_ONE) return;
  if (HERE->flags & CALM){
    /* The far pane can look like a closed door. Send two streams of
     * white sparks under the south lintel until the player goes inside. */
    if (!(HERE->suns & 1)){
      for (int side = -1; side <= 1; side += 2){
        for (int i = 0; i < 9; ++i){
          int t = (g_ticks+i*10)%90;
          point(f,120*FIX_ONE+FIX_HALF+side*76000,10*FIX_ONE+12000,
                124*FIX_ONE-t*2300,10,0xBFF,8);
        }
      }
    }
    return;
  }
  int pulse = flash || (answering && (answering/12)%2 == 0);
  for (int j = 0; j < g_mark_count; ++j){
    struct Mark* m = &g_marks[j];
    int i = m->p[0] - FIRST_GAUGE;
    if (m->kind != MARK_SIGNAL || i < 0 || i >= SHOPS || !(power & (1 << i))) continue;
    int x = m->x + FIX_HALF;
    int z = m->z + FIX_HALF;
    if (x < 111*FIX_ONE) x -= 40000;
    if (x > 129*FIX_ONE) x += 40000;
    if (z < 111*FIX_ONE) z -= 40000;
    if (z > 129*FIX_ONE) z += 40000;
    point(f,x,m->y+FIX_HALF,z,52,0xFFF,8);
    if (pulse && (called & (1 << i))) point(f,x,m->y+FIX_HALF,z,94,GOLD,8);
  }
}

/* Low bit at the foot. Keep the count unsigned past the signed word limit. */
void works_draw(struct Frame* f){
  /* Moving highlights follow the billets a block along the bed. The
   * last joint stays lit as long as the stone touches the crane lip. */
  if (fx_abs(pl.x-178*FIX_ONE) < 28*FIX_ONE && fx_abs(pl.z-113*FIX_ONE) < 26*FIX_ONE){
    if (stroke){
      for (int x = 179; x <= nose; ++x)
        point(f,x*FIX_ONE+FIX_HALF-stroke*(FIX_ONE/36),36*FIX_ONE+8000,113*FIX_ONE+FIX_HALF,16,GOLD,7);
    }
    if (g_blocks[world_get(185,35,113)].flags & BF_SOLID)
      point(f,186*FIX_ONE,36*FIX_ONE+9000,113*FIX_ONE+FIX_HALF,21,0x9FF,7);
  }
  if (hand){
    if (dip && fighting) f->dark = fx_max(f->dark, dip*6/(TICKS/2)+1);
    if (hand->state >= LIFT && hand->state <= LOWER) grip(f);
    else crane(f);
    beacons(f);
    stream(f);
    if (answering) reply(f);
  }
  if (lit & FIRST_SUN){
    for (int i = 1; i < SHOPS; ++i){
      if (!(lit & (FIRST_SUN << i))) guide(f, i);
    }
  }
  unsigned n = HERE->suns & 1 ? ~0u : CENTURY + (unsigned)st.ticks / TICKS;
  if (digits){
    for (int i = 0; i < 32; ++i){
      if (n >> i & 1) point(f, digits->x + FIX_HALF, digits->y + FIX_HALF + i * 2 * FIX_ONE,
                            digits->z + FIX_ONE + 4000, 28, 0x6DF, 8);
    }
  }
}

/* Set the pick before the dawn writes the save. */
void works_heart(void){
  if (HERE->suns & 1) return;
  if ((HERE->suns & ALL_SHOPS) != ALL_SHOPS || !(HERE->flags & CALM)){
    answering = FLIGHT_TIME;
    called = power;
    if (hand) hand->yaw = (short)fx_atan2(pl.z-hand->z,pl.x-hand->x);
    audio_effect(SFX_PLACE_WOOD, 245);
    return;
  }
  st.pick = 3;
  game_gift(ICON_PICK3, 420);
  realm_sun(0);
}
