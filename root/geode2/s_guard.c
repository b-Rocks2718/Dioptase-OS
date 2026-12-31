/* The guardians of the geodes (sand.h, s_guard.h): what every fight has in common.
 *
 * Whoever touches the heart of a geode wakes what sleeps under it. The ball shuts, whatever
 * somebody has dug or built in it is as if it had never been, the light changes, and the fight
 * goes on until one of the two has fallen or the player is no longer there. Then the hall is as
 * it was: all that is changed for a fight is changed for its time only (set_passing), and what
 * was there before is remembered block by block. Whoever dies wakes in front of the shell with
 * all they had and may go in again at once.
 *
 * In the hall no pick cuts. What somebody puts there stands for some seconds, long enough to
 * step on it or to hide behind it once, and then crumbles and is back in the pack. So nobody can
 * dig themselves in, and nothing of theirs is lost.
 *
 * A blow is a zone (s_guard.h): a piece of the floor, the time it is announced and the time it
 * hurts. The floor shows it, the guardian shows it with its body, the test player of
 * tools/host/guards.h sees it, too, and only what is in it when it comes is hit.
 *
 * How to add a guardian: a file s_guard_NAME.c with the functions that s_guard.h lists for the
 * others, NAME_wakes to NAME_advice, a line for its heart in each `switch` below and in `kinds`,
 * a colour in the tables that go by heart. It keeps its places in 16.16 blocks of the window,
 * measured from guard.x, guard.z and guard.floor, and shifts them in NAME_shift; it says with
 * part_at where it can be hit, with zone_new where it hits, and calls guard_phase itself. When
 * guard.life has come to 0 it gets no more NAME_tick but NAME_falls, for the time its row says. */
#include "s_guard.h"
#include "s_end.h"
#include "air.h"
#include "plat.h"

struct Guard guard;
struct Zone zones[ZONES];
int guard_blame = -1;

/* What is known of each guardian before it wakes. */
struct GuardKind {
  short life;
  short wakes;                       /* ticks until it fights */
  short falls;                       /* and for its end */
  short item;                        /* what it leaves besides its light, */
  short shards;                      /* and so many shards of its colour */
  short lamp;                        /* what its hall is lit with from then on */
};
static struct GuardKind kinds[9] = {
  /* The lives: eight blows on what lies open are a seventh of it with iron on the Surface, a sixth
   * with star metal in the Hollow. */
  {1370, 230, 460, ITEM_CHARM + CHARM_MOSS, 6, BLOCK_LAMP_GREEN},
  {1400, 240, 460, ITEM_CHARM + CHARM_TIDE, 6, BLOCK_LAMP_BLUE},
  {1400, 240, 460, ITEM_CHARM + CHARM_FEATHER, 6, BLOCK_LAMP_WHITE},
  {1400, 230, 480, ITEM_CHARM + CHARM_SWIFT, 6, BLOCK_LAMP_YELLOW},
  {1680, 240, 430, ITEM_BELL_HAMMER, 8, BLOCK_LAMP_VIOLET},
  {1680, 240, 430, ITEM_CINDER_BLADE, 8, BLOCK_LAMP_RED},
  {1680, 240, 430, ITEM_CHARM + CHARM_GLOW, 8, BLOCK_LAMP_OPAL},
  {1680, 240, 430, ITEM_CHARM + CHARM_MOON, 8, BLOCK_LAMP_BLACK},
  {30000, 370, 0, 0, 0, 0}};           /* the Eclipse: its end is as long as it takes */
/* 0x0BGR, as sparks have it. */
static short guard_lights[9] = {0x6E8, 0xF95, 0xFFF, 0x5DF, 0xF7B, 0x55F, 0xDAF, 0xB79, 0xFDE};

#define SHUTS 46                     /* ticks in which the ball shuts and is made ready */
#define FLOOR_FROM 40                /* then its floor changes, from the middle outwards */
#define FLOOR_PACE 7                 /* ticks for a block of that */
#define AWAY_MOST 150                /* ticks outside until it goes to sleep again */
#define STANDS_THERE 60              /* and over the Edge, where nobody is to build their way up */
#define STANDS 260                   /* ticks that a block stands which somebody has put into the hall */
#define THROWN_BACK 11000            /* how the player is pushed off when it wakes */

static int awarded;                  /* what one has won has been given */
static int plays;                    /* the music is the fight's */

/* ---- numbers ---- */

int guard_random(int n){ return fx_random(&g_seed, n); }
int guard_between(int a, int b){ return ((a - b + 2048) & ANGLE_MASK) - 2048; }
int guard_out(int x, int z){ return fx_hypot(x - guard.x, z - guard.z); }
int guard_way(int x, int z){ return fx_atan2((z - guard.z) >> 4, (x - guard.x) >> 4) & ANGLE_MASK; }
int guard_far(int x, int z){ return fx_hypot(pl.x - x, pl.z - z); }
int guard_angle(int x, int z){ return fx_atan2((pl.z - z) >> 4, (pl.x - x) >> 4) & ANGLE_MASK; }
int guard_turn(int from, int to, int most){ return (from + fx_clamp(guard_between(to, from), -most, most)) & ANGLE_MASK; }
int guard_near(int from, int to, int most){ return from + fx_clamp(to - from, -most, most); }

void guard_inside(int* x, int* z, int most){
  int out = guard_out(*x, *z);
  if (out <= most) return;
  int a = guard_way(*x, *z);
  *x = guard.x + fx_mul(fx_cos(a), most);
  *z = guard.z + fx_mul(fx_sin(a), most);
}

void guard_makes_room(int x, int z, int far){
  if (pl.lost || guard_far(x, z) >= far) return;
  int a = guard_angle(x, z);
  if (guard_out(pl.x + fx_cos(a), pl.z + fx_sin(a)) > guard.wide) a = guard_way(pl.x, pl.z) + 1024;
  pl.vx = guard_near(pl.vx, fx_mul(fx_cos(a & ANGLE_MASK), 7000), 1200);
  pl.vz = guard_near(pl.vz, fx_mul(fx_sin(a & ANGLE_MASK), 7000), 1200);
}

void guard_stands(int x, int z, int wide){
  int far = guard_far(x, z);
  if (far >= wide || pl.lost) return;
  int a = guard_angle(x, z);
  int out = fx_min(wide - far, 14000);
  int to_x = pl.x + fx_mul(fx_cos(a), out);
  int to_z = pl.z + fx_mul(fx_sin(a), out);
  if (!body_fits(to_x, pl.y, to_z, BODY_HALF, BODY_HEIGHT)) return;
  pl.x = to_x;
  pl.z = to_z;
}

int guard_ticks(int ticks){
  if (sb.level == SB_CALM) return ticks * 5 / 4;
  if (sb.level == SB_HARD) return ticks * 7 / 8;
  return ticks;
}

int guard_awake(void){ return guard.stage != GS_NONE; }
int guard_lets(int x, int z){ return guard.stage == GS_NONE || guard_out(x, z) < guard.wide; }
int guard_plays(void){ return plays; }

void guard_shake(int much){ g_quake = fx_max(g_quake, much); }

void guard_music(int piece, int layers){
  plays = 1;
  audio_music(piece);
  audio_layers(layers);
}

void guard_dust(int x, int z, int type, int count){ dust(x >> FIX_SHIFT, guard.y, z >> FIX_SHIFT, type, count); }

/* ---- the hall ----
 *
 * `was` holds what stood there before the fight, `want` what the hall is made of for its time:
 * the ball as the land has made it, with the floor of the guardian. */

#define BALL_SIDE 38                 /* columns; the largest ball has 37 */
#define BALL_TALL 40
#define DISC_SIDE 57                 /* and the disc of the Edge */
#define DISC_TALL 17
#define CELLS 57760                  /* BALL_SIDE * BALL_SIDE * BALL_TALL, and that is more than the disc has */
static int side = BALL_SIDE;
static int tall = BALL_TALL;
#define NOTHING 255                  /* no block: this place does not belong to the ball */
static unsigned char* was;
static unsigned char* want;
static int half;                     /* the column of the middle */
static int low;                      /* the height of the lowest layer */
static int made;                     /* columns that are ready */
int guard_tide;
static int water_top;                /* under this height what is empty is water */
static int own;                      /* 1: it is the fight that changes a block just now */

static int cell_of(int cx, int y, int cz){
  if (cx < 0 || cz < 0 || cx > half * 2 || cz > half * 2 || y < low || y >= low + tall) return -1;
  return (cz * side + cx) * tall + y - low;
}
static int cell_at(int x, int y, int z){ return cell_of(x + win_x - guard.X + half, y, z + win_z - guard.Z + half); }

static void put(int x, int y, int z, int type){
  own = 1;
  set_passing(x, y, z, type);
  own = 0;
}

static int in_the_way(int x, int y, int z){
  int bx = x << FIX_SHIFT;
  int by = y << FIX_SHIFT;
  int bz = z << FIX_SHIFT;
  return pl.x + BODY_HALF > bx && pl.x - BODY_HALF < bx + FIX_ONE && pl.z + BODY_HALF > bz && pl.z - BODY_HALF < bz + FIX_ONE && pl.y + BODY_HEIGHT > by && pl.y < by + FIX_ONE;
}

int hall_taken(int dx, int dy, int dz){ return in_the_way(guard.X - win_x + dx, guard.y + dy, guard.Z - win_z + dz); }
int hall_get(int dx, int dy, int dz){ return world_get(guard.X - win_x + dx, guard.y + dy, guard.Z - win_z + dz); }
int hall_was(int dx, int dy, int dz){
  int at = cell_of(dx + half, guard.y + dy, dz + half);
  return at < 0 || want[at] == NOTHING ? BLOCK_NIGHTGLASS : want[at];
}
void hall_put(int dx, int dy, int dz, int type){
  if ((g_blocks[type].flags & BF_SOLID) && hall_taken(dx, dy, dz)) return;
  put(guard.X - win_x + dx, guard.y + dy, guard.Z - win_z + dz, type);
}

void hall_build(int dx, int dy, int dz, int type){
  int at = cell_of(dx + half, guard.y + dy, dz + half);
  if (at < 0 || want[at] == NOTHING) return;
  if ((g_blocks[type].flags & BF_SOLID) && hall_taken(dx, dy, dz)) pl.y = (guard.y + dy + 1) << FIX_SHIFT;
  want[at] = (unsigned char)type;
  put(guard.X - win_x + dx, guard.y + dy, guard.Z - win_z + dz, type);
}

void hall_water(int dy){
  water_top = dy ? guard.y + dy : 0;
  guard_tide = 1;
}

int guard_waters(int x, int y, int z){
  if (guard.stage == GS_NONE) return 0;
  int at = cell_at(x, y, z);
  return at >= 0 && want[at] != NOTHING;
}

int hall_solid(int x, int z){ return g_blocks[world_get(x >> FIX_SHIFT, guard.y + 1, z >> FIX_SHIFT)].flags & BF_SOLID; }

int hall_reach(int x, int z, int yaw, int from, int most){
  int c = fx_cos(yaw & ANGLE_MASK);
  int s = fx_sin(yaw & ANGLE_MASK);
  int far = from;
  while (far < most && !hall_solid(x + fx_mul(c, far), z + fx_mul(s, far))) far += FIX_HALF;
  return far;
}

int hall_shelters(int x, int z, int yaw){
  int c = fx_cos(yaw & ANGLE_MASK);
  int s = fx_sin(yaw & ANGLE_MASK);
  for (int far = 40000; far <= 200000; far += 40000) if (hall_solid(x - fx_mul(c, far), z - fx_mul(s, far))) return 1;
  return 0;
}

/* The guardian's floor in place of the land's. */
static int floor_of(int dx, int dz, int type){
  switch (guard.heart){
  case HEART_GREEN: root_floor(dx, dz, &type); break;
  case HEART_BLUE: wyrm_floor(dx, dz, &type); break;
  case HEART_WHITE: gale_floor(dx, dz, &type); break;
  case HEART_YELLOW: dynamo_floor(dx, dz, &type); break;
  case HEART_VIOLET: bells_floor(dx, dz, &type); break;
  case HEART_RED: kiln_floor(dx, dz, &type); break;
  case HEART_OPAL: prism_floor(dx, dz, &type); break;
  case HEART_BLACK: umbra_floor(dx, dz, &type); break;
  }
  return type;
}

/* Look at one column: what is there is noted, and what does not belong there goes. Fixtures go
 * first, or they would fall down when what carries them does. Returns how many blocks changed. */
#define RIM_HIGH 4                   /* so high over the floor nothing is left open behind the crystals */
static int column_ready(int cx, int cz){
  static unsigned char col[WORLD_H];
  int dx = cx - half;
  int dz = cz - half;
  int x = guard.X - win_x + dx;
  int z = guard.Z - win_z + dz;
  int n = 0;
  for (int k = 0; k < tall; ++k) col[low + k] = NOTHING;
  if (guard.heart == ECLIPSE) eclipse_column(dx, dz, x, z, col);
  else terra_geode_column(guard.heart, guard.X, guard.Z, dx, dz, col);
  /* Between the crystals and the shell nobody is to get wedged: the rim is smooth. */
  if (guard.heart != ECLIPSE && fx_hypot(dx << FIX_SHIFT, dz << FIX_SHIFT) > guard.wide){
    for (int y = guard.y; y < guard.y + RIM_HIGH; ++y) if (col[y] == BLOCK_AIR) col[y] = BLOCK_NIGHTGLASS;
  }
  int at = (cz * side + cx) * tall;
  for (int k = 0; k < tall; ++k){
    was[at + k] = (unsigned char)world_get(x, low + k, z);
    want[at + k] = col[low + k];
  }
  for (int pass = 0; pass < 2; ++pass){
    for (int k = tall - 1; k >= 0; --k){
      int now = world_get(x, low + k, z);
      if (want[at + k] == NOTHING || now == want[at + k] || (!pass && !(g_blocks[now].flags & BF_SHAPE))) continue;
      if ((g_blocks[want[at + k]].flags & BF_SOLID) && in_the_way(x, low + k, z)) continue;
      put(x, low + k, z, want[at + k]);
      n += 1;
    }
  }
  return n;
}

/* The same block for block, once more: whatever could not go where the player stood. */
static void again(void){
  int moved = 0;
  for (int cz = 0; cz <= half * 2; ++cz) for (int cx = 0; cx <= half * 2; ++cx){
    int at = (cz * side + cx) * tall;
    int x = guard.X - win_x + cx - half;
    int z = guard.Z - win_z + cz - half;
    if (fx_abs((x << FIX_SHIFT) + FIX_HALF - pl.x) > 4 * FIX_ONE || fx_abs((z << FIX_SHIFT) + FIX_HALF - pl.z) > 4 * FIX_ONE) continue;
    for (int k = 0; k < tall; ++k){
      if (want[at + k] == NOTHING || want[at + k] == world_get(x, low + k, z) || !(g_blocks[want[at + k]].flags & BF_SOLID)) continue;
      if (in_the_way(x, low + k, z) && !moved){
        /* They stand in the wall: into the hall with them. */
        int a = guard_way(pl.x, pl.z);
        player_place(guard.x + fx_mul(fx_cos(a), guard.wide - FIX_ONE), guard.floor, guard.z + fx_mul(fx_sin(a), guard.wide - FIX_ONE), pl.yaw);
        moved = 1;
      }
      put(x, low + k, z, want[at + k]);
    }
  }
}

/* The floor of the guardian spreads from the middle; so many rings of it are there. */
static int floored;
static void floor_spreads(int to){
  while (floored <= to && floored <= half){
    int most = floored * floored;
    int least = (floored - 1) * (floored - 1);
    for (int dz = -floored; dz <= floored; ++dz) for (int dx = -floored; dx <= floored; ++dx){
      int flat = dx * dx + dz * dz;
      if (flat > most || (flat <= least && floored) || flat > (guard.r - 3) * (guard.r - 3)) continue;
      int at = cell_of(dx + half, guard.y - 1, dz + half);
      int type = floor_of(dx, dz, want[at]);
      if (type == want[at]) continue;
      want[at] = (unsigned char)type;
      put(guard.X - win_x + dx, guard.y - 1, guard.Z - win_z + dz, type);
      if (((dx + dz) & 1) == 0) dust(guard.X - win_x + dx, guard.y, guard.Z - win_z + dz, type, 1);
    }
    floored += 1;
  }
}

/* Everything as it was before the fight. Solid things first, so that the others have a hold. */
static void restore(int floor_too){
  for (int pass = 0; pass < 2; ++pass){
    for (int cz = 0; cz <= half * 2; ++cz) for (int cx = 0; cx <= half * 2; ++cx){
      if (cz * (half * 2 + 1) + cx >= made) break;
      int at = (cz * side + cx) * tall;
      int x = guard.X - win_x + cx - half;
      int z = guard.Z - win_z + cz - half;
      for (int k = 0; k < tall; ++k){
        int type = was[at + k];
        if (want[at + k] == NOTHING || type == world_get(x, low + k, z)) continue;
        if (!floor_too && low + k == guard.y - 1 && (cx - half) * (cx - half) + (cz - half) * (cz - half) <= (guard.r - 3) * (guard.r - 3)) continue;
        if (!pass == !!(g_blocks[type].flags & BF_SHAPE)) continue;
        put(x, low + k, z, type);
      }
    }
  }
}

/* ---- what somebody puts into the hall ---- */

struct Loose {
  short x;                           /* from the middle; y the height itself */
  short y;
  short z;
  short type;                        /* 0: a free place */
  int time;
};
#define LOOSE 48
static struct Loose loose[LOOSE];

static void crumble(struct Loose* l){
  int x = guard.X - win_x + l->x;
  int z = guard.Z - win_z + l->z;
  int type = l->type;
  l->type = 0;
  if (world_get(x, l->y, z) != type) return;
  dust(x, l->y, z, g_blocks[type].flags & BF_SHAPE ? BLOCK_LEAVES : type, 12);
  sound_at(SFX_BREAK_SOFT + hand_voice(type), (x << FIX_SHIFT) + FIX_HALF, l->y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, 170);
  put(x, l->y, z, l->y < water_top ? BLOCK_WATER : BLOCK_AIR);
  fix_gone(x, l->y, z, type);
  if (sb.mode == SB_SURVIVAL && g_blocks[type].gives) loot((x << FIX_SHIFT) + FIX_HALF, (l->y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, g_blocks[type].gives, 1);
}

static void loose_tick(void){
  for (int i = 0; i < LOOSE; ++i){
    struct Loose* l = &loose[i];
    if (!l->type) continue;
    l->time += 1;
    int stands = guard.heart == ECLIPSE ? STANDS_THERE : STANDS;
    if (l->time > stands - 60 && l->time % 9 == 0) dust(guard.X - win_x + l->x, l->y, guard.Z - win_z + l->z, l->type, 2);
    if (l->time > stands) crumble(l);
  }
}

void guard_changed(int x, int y, int z, int before, int now){
  if (guard.stage == GS_NONE || own) return;
  int at = cell_at(x, y, z);
  if (at < 0 || want[at] == NOTHING) return;
  /* The world is to remember what was there before the fight. */
  if (keep_made(win_x + x, y, win_z + z)) keep_put(win_x + x, y, win_z + z, was[at]);
  int dx = x + win_x - guard.X;
  int dz = z + win_z - guard.Z;
  if (now == BLOCK_AIR || now == BLOCK_FALL){
    if (now == BLOCK_AIR && y < water_top) put(x, y, z, BLOCK_WATER);
    for (int i = 0; i < LOOSE; ++i) if (loose[i].type && loose[i].type == before && loose[i].x == dx && loose[i].y == y && loose[i].z == dz) loose[i].type = 0;
    return;
  }
  int best = 0;
  for (int i = 0; i < LOOSE; ++i){
    if (loose[i].type && loose[i].x == dx && loose[i].y == y && loose[i].z == dz) loose[i].type = 0;
    if (!loose[i].type || (loose[best].type && loose[i].time > loose[best].time)) best = i;
  }
  if (loose[best].type) crumble(&loose[best]);
  loose[best].x = (short)dx;
  loose[best].y = (short)y;
  loose[best].z = (short)dz;
  loose[best].type = (short)now;
  loose[best].time = 0;
}

int guard_holds(int x, int y, int z){
  if (guard.stage == GS_NONE) return 0;
  int at = cell_at(x, y, z);
  if (at < 0 || want[at] == NOTHING) return 0;
  if (guard.heart == ECLIPSE){
    /* What it has made there is not to be cut either; only what somebody has put. */
    for (int i = 0; i < LOOSE; ++i) if (loose[i].type && loose[i].x == x + win_x - guard.X && loose[i].y == y && loose[i].z == z + win_z - guard.Z) return 0;
    return 1;
  }
  int type = world_get(x, y, z);
  return type == want[at];
}

/* ---- the light and the air of the hall ---- */

static int light_now = 0xFFFFFF;
static int light_goal = 0xFFFFFF;
static int air_now;
static int air_share;
static int air_goal;
static int share_goal;
#define LIGHT_GAP 12                 /* ticks from one step to the next: so long the tables take */

static int step_colour(int from, int to, int most){
  int r = guard_near(from >> 16 & 255, to >> 16 & 255, most);
  int g = guard_near(from >> 8 & 255, to >> 8 & 255, most);
  int b = guard_near(from & 255, to & 255, most);
  return r << 16 | g << 8 | b;
}

static void light_set(int rgb){
  /* Over the Edge there are no crystals whose light that would be. */
  if (guard.heart == ECLIPSE) return;
  int hue = guard.heart + 1;
  int* mine = &light_hues[hue * 3];
  light_now = rgb;
  air_hue(hue, mine[0] * (rgb >> 16 & 255) / 255, mine[1] * (rgb >> 8 & 255) / 255, mine[2] * (rgb & 255) / 255);
}

void hall_light(int rgb){ light_goal = rgb; }
void hall_air(int rgb, int share){
  if (!air_share) air_now = rgb;
  air_goal = rgb;
  share_goal = share;
}

static void light_tick(void){
  air_share = guard_near(air_share, share_goal, 4);
  if (g_ticks & 1) air_now = step_colour(air_now, air_goal, 3);
  if (g_ticks % LIGHT_GAP == 0 && light_now != light_goal) light_set(step_colour(light_now, light_goal, 40));
}

int guard_air(int* rgb){
  *rgb = air_now;
  return air_share;
}

/* ---- zones ---- */

void zones_clear(void){ for (int i = 0; i < ZONES; ++i) zones[i].shape = 0; }

struct Zone* zone_new(int shape, int name, int x, int z, int sign, int lasts, int harm, int push){
  int at = 0;
  for (int i = 0; i < ZONES; ++i){
    if (!zones[i].shape){
      at = i;
      break;
    }
    if (zones[i].time - zones[i].sign > zones[at].time - zones[at].sign) at = i;
  }
  struct Zone* n = &zones[at];
  n->shape = (short)shape;
  n->name = (short)name;
  n->x = x;
  n->z = z;
  n->sign = (short)sign;
  n->lasts = (short)lasts;
  n->harm = (short)harm;
  n->push = push;
  n->time = 0;
  n->r0 = 0;
  n->r = 0;
  n->half = 30000;
  n->yaw = 0;
  n->speed = 0;
  n->low = 0;
  n->high = 163840;
  n->done = 0;
  n->shown = 1;
  n->plane = 0;
  return n;
}

int zone_index(struct Zone* z){
  for (int i = 0; i < ZONES; ++i) if (&zones[i] == z) return i;
  return 0;
}

int zone_comes(struct Zone* z){ return fx_max(z->sign - z->time, 0); }

int zone_holds(struct Zone* z, int x, int y, int zz, int more, int later){
  int t = z->time + later - z->sign;
  if (!z->shape || t < 0 || t >= z->lasts) return 0;
  if (y - guard.floor >= z->high || y - guard.floor + BODY_HEIGHT <= z->low) return 0;
  int dx = x - z->x;
  int dz = zz - z->z;
  int most = z->r + more;
  if (fx_abs(dx) > most || fx_abs(dz) > most) return 0;
  if (z->shape == ZONE_DISC) return fx_hypot(dx, dz) < most;
  if (z->shape == ZONE_RING){
    int rim = z->r0 + z->speed * t;
    int far = fx_hypot(dx, dz);
    return rim < z->r && fx_abs(far - rim) < z->half + more;
  }
  if (z->shape == ZONE_PIE){
    int far = fx_hypot(dx, dz);
    int wide = z->half + (more << 6) / fx_max(far >> 4, 1) * 41 / 256;
    return far > z->r0 && far < most && fx_abs(guard_between(fx_atan2(dz >> 4, dx >> 4), z->yaw)) < wide;
  }
  if (z->shape == ZONE_WALL){
    int along = fx_mul(dx, fx_cos(z->yaw)) + fx_mul(dz, fx_sin(z->yaw)) - z->r0 - z->speed * t;
    return fx_abs(along) < z->half + more && !hall_shelters(x, zz, z->yaw);
  }
  int a = z->shape == ZONE_SWEEP ? (z->yaw + z->speed * t) & ANGLE_MASK : z->yaw;
  int c = fx_cos(a);
  int s = fx_sin(a);
  int along = fx_mul(dx, c) + fx_mul(dz, s);
  int aside = fx_mul(dz, c) - fx_mul(dx, s);
  return along > z->r0 - more && along < most && fx_abs(aside) < z->half + more;
}

int guard_hits(int name, int harm, int from_x, int from_z, int push){
  if (pl.lost || guard.stage != GS_FIGHTS) return 0;
  if (fight_dodges()){
    fight_slipped();
    return 2;
  }
  if (sb.mode == SB_CREATIVE || !sand_hurt(harm, from_x, from_z, push)) return 0;
  guard_blame = name;
  guard_shake(8 + harm * 3);
  return 1;
}

static void zones_tick(void){
  for (int i = 0; i < ZONES; ++i){
    struct Zone* z = &zones[i];
    if (!z->shape) continue;
    z->time += 1;
    if (z->time >= z->sign + z->lasts){
      z->shape = 0;
      continue;
    }
    if (z->done || !zone_holds(z, pl.x, pl.y, pl.z, BODY_HALF, 0)) continue;
    /* A blow pushes away from where it comes from: from the middle, or out of the way of a lane. */
    int from_x = z->x;
    int from_z = z->z;
    if (z->shape == ZONE_WALL){
      from_x = pl.x - fx_cos(z->yaw);
      from_z = pl.z - fx_sin(z->yaw);
    }
    if (!guard_hits(z->name, z->harm, from_x, from_z, z->push)) continue;
    z->done = 1;
    /* Two arms of the same sweep are one blow. */
    if (z->shape == ZONE_SWEEP) for (int k = 0; k < ZONES; ++k) if (zones[k].shape == ZONE_SWEEP && zones[k].name == z->name && zones[k].time == z->time) zones[k].done = 1;
  }
}

/* ---- its body ---- */

static int parts[GUARD_PARTS];             /* their places in mobs[], or -1 */
static int flesh = BLOCK_DEADWOOD;
static int flesh_sound = SFX_HIT;
#define PART_LIFE 30000
#define OPEN_PAYS 3                  /* what lies open takes so much more */
#define OPEN_GIVES 7                 /* and one opening gives at most this part of its life */
#define ARROW_FALLS 26               /* ticks in which an arrow that has rung off gets away from it */
static int rung[GUARD_PARTS];
static int asked;                    /* the last tick in which something lay open */
int guard_full(void){ return guard.taken >= guard.most / OPEN_GIVES; }

struct Mob* part_mob(int which){
  int at = parts[which];
  return at < 0 || mobs[at].kind != MOB_PART + which ? NULL : &mobs[at];
}

struct Mob* guard_part(int which, int half_wide, int height){
  struct MobKind* k = &mob_kinds[MOB_PART + which];
  k->model = -1;
  k->life = PART_LIFE;
  k->half = half_wide;
  k->height = height;
  k->flags = MF_FLIES;
  k->push = 0;
  struct Mob* m = part_mob(which);
  if (m) return m;
  parts[which] = mob_new(MOB_PART + which, guard.x, guard.floor, guard.z);
  m = part_mob(which);
  if (m) m->a = 1;
  return m;
}

void part_at(int which, int x, int y, int z, int state){
  struct Mob* m = part_mob(which);
  if (!m) return;
  m->x = x;
  m->y = y;
  m->z = z;
  if (state == PART_OPEN){
    asked = g_ticks;
    if (guard_full()) state = PART_BARE;
  }
  if (rung[which] > 0) rung[which] = m->b == state ? rung[which] - 1 : 0;
  m->a = state == PART_GONE || rung[which] > 0;
  m->b = state;
  m->state = (short)(state == PART_OPEN ? MS_OPEN : MS_HUNT);
  m->time = 0;
}

int part_flash(int which){
  struct Mob* m = part_mob(which);
  return m ? m->flash : 0;
}

void guard_flesh(int block, int sound){
  flesh = block;
  flesh_sound = sound;
}

static void parts_clear(void){
  for (int i = 0; i < GUARD_PARTS; ++i){
    if (guard.stage != GS_NONE && part_mob(i)) mob_free(part_mob(i));
    parts[i] = -1;
  }
}

/* A blow of the player on one of its parts: what the guardian says it loses, with all that makes
 * one feel that it has hit. */
int guard_struck(struct Mob* m, int harm, int yaw, int how){
  int which = m->kind - MOB_PART;
  struct MobKind* k = &mob_kinds[m->kind];
  if (guard.stage == GS_FALLS && guard.heart == ECLIPSE && !m->a && how <= HOW_SPEAR) sound_at(SFX_BELL_0, pl.x, pl.y, pl.z, 60);
  if (guard.stage != GS_FIGHTS || m->a) return 0;
  /* Where the blow meets it: on this side, at about the height of the eye. */
  int mx = m->x - fx_mul(fx_cos(yaw), k->half);
  int mz = m->z - fx_mul(fx_sin(yaw), k->half);
  int my = fx_clamp(pl.y + FIX_ONE + look_y * 2, m->y, m->y + k->height);
  if (how == HOW_ARROW || how == HOW_FROST) my = m->y + k->height / 2;
  if (m->b == PART_OPEN) harm *= OPEN_PAYS;
  int lost = m->b == PART_SHUT ? -1 : harm;
  switch (guard.heart){
  case HEART_GREEN: lost = root_hit(which, harm, how); break;
  case HEART_BLUE: lost = wyrm_hit(which, harm, how); break;
  case HEART_WHITE: lost = gale_hit(which, harm, how); break;
  case HEART_YELLOW: lost = dynamo_hit(which, harm, how); break;
  case HEART_VIOLET: lost = bells_hit(which, harm, how); break;
  case HEART_RED: lost = kiln_hit(which, harm, how); break;
  case HEART_OPAL: lost = prism_hit(which, harm, how); break;
  case HEART_BLACK: lost = umbra_hit(which, harm, how); break;
  case ECLIPSE: lost = eclipse_hit(which, harm, how); break;
  }
  if (lost < 0){
    spark_burst(mx, my, mz, 0x8DF, 9, 5200, 6);
    sound_at(SFX_GLANCE, mx, my, mz, 220);
    if (how <= HOW_SPEAR) fight_stop(3);
    else if (how == HOW_ARROW || how == HOW_FROST || how == HOW_FIRE){
      /* It falls past all that is shut, not from one to the next. */
      for (int i = 0; i < GUARD_PARTS; ++i) if (part_mob(i) && (i == which || part_mob(i)->b == PART_SHUT)){
        rung[i] = ARROW_FALLS;
        part_mob(i)->a = 1;
      }
    }
    return 0;
  }
  if (!lost) return 0;
  guard.life = fx_max(guard.life - lost, guard.least);
  guard.struck = 0;
  m->flash = MOB_WHITE;
  if (m->b == PART_OPEN && !guard_full()){
    guard.taken += lost;
    if (guard_full()){
      /* All of it: that is worth a cry. */
      spark_burst(mx, my, mz, 0xFFF, 30, 9000, 8);
      spark_burst(mx, my, mz, guard_lights[guard.heart], 50, 12000, 8);
      audio_effect(SFX_COUNTER, 240);
      guard_shake(30);
      fight_stop(8);
    }
  }
  if (how <= HOW_SPEAR) fight_stop(m->b == PART_OPEN || harm >= 12 ? 5 : 3);
  dust((mx - FIX_HALF) >> FIX_SHIFT, (my - FIX_HALF) >> FIX_SHIFT, (mz - FIX_HALF) >> FIX_SHIFT, flesh, 4);
  spark_burst(mx, my, mz, m->b == PART_OPEN ? guard_lights[guard.heart] : 0xDEF, m->b == PART_OPEN ? 12 : 6, 4600, 6);
  sound_at(flesh_sound, m->x, my, m->z, 240);
  return 1;
}

/* ---- where one wakes who has fallen here ---- */

static struct Where door;            /* where one stood last before the shell of a geode */
static int fought = -1;              /* the heart of the guardian one has fought last, since one came here */
static int door_yaw;
static int near_one;                 /* 1: there is a geode near by: this one */
static int near_at[5];

static void door_tick(void){
  if (g_ticks % 40 == 0) near_one = terra_geode(win_x + (pl.x >> FIX_SHIFT), pl.y >> FIX_SHIFT, win_z + (pl.z >> FIX_SHIFT), near_at) >= 0;
  if (!near_one || g_ticks % 5 || !pl.ground || pl.lost || pl.wet) return;
  int dx = pl.x - ((near_at[0] - win_x) << FIX_SHIFT) - FIX_HALF;
  int dy = pl.y - ((near_at[1] - near_at[4] + near_at[3] / 2) << FIX_SHIFT);
  int dz = pl.z - ((near_at[2] - win_z) << FIX_SHIFT) - FIX_HALF;
  int far = fx_hypot(fx_hypot(dx, dz), dy);
  if (far < (near_at[3] + 3) << FIX_SHIFT) return;
  where_is(&door, pl.x >> FIX_SHIFT, (pl.y + 9000) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  door_yaw = fx_atan2(-dz >> 4, -dx >> 4) << 4;
}

/* Is the player in the ball? */
static int inside(void){
  if (guard.heart == ECLIPSE) return guard_out(pl.x, pl.z) < 36 << FIX_SHIFT;
  int dy = pl.y + FIX_ONE - guard.floor - (guard.r << (FIX_SHIFT - 1));
  return fx_hypot(guard_out(pl.x, pl.z), dy) < (guard.r + 1) << FIX_SHIFT;
}

/* ---- the course of it ---- */

/* Everything the fight has brought with it goes; the hall is as it was. */
static void ends(int floor_too){
  if (guard.stage == GS_NONE) return;
  if (guard.heart == ECLIPSE) eclipse_pillars(255);
  for (int i = 0; i < LOOSE; ++i) if (loose[i].type) crumble(&loose[i]);
  restore(floor_too);
  guard_tide = 0;
  water_top = 0;
  parts_clear();
  zones_clear();
  shots_clear();
  light_goal = 0xFFFFFF;
  light_set(0xFFFFFF);
  share_goal = 0;
  if (plays) audio_music(MUSIC_NONE);
  plays = 0;
  guard.stage = GS_NONE;
}

void guard_ends(void){ ends(1); }

void guard_clear(void){
  if (guard.stage != GS_NONE){
    if (guard.stage == GS_FALLS) guard_award();
    light_goal = 0xFFFFFF;
    if (guard.heart != ECLIPSE) air_hue_own(guard.heart + 1);
    light_now = 0xFFFFFF;
    if (plays) audio_music(MUSIC_NONE);
  }
  plays = 0;
  guard_tide = 0;
  water_top = 0;
  air_share = 0;
  share_goal = 0;
  guard.stage = GS_NONE;
  zones_clear();
  for (int i = 0; i < GUARD_PARTS; ++i) parts[i] = -1;
  for (int i = 0; i < LOOSE; ++i) loose[i].type = 0;
  door.realm = -1;
  fought = -1;
  near_one = 0;
}

int guard_again(struct Where* w){
  if (guard.stage == GS_NONE) return 0;
  if (guard.stage == GS_FALLS) guard_award();
  int here = door.realm == win_realm && fx_abs(door.X - guard.X) < 40 && fx_abs(door.Z - guard.Z) < 40;
  if (guard.heart == ECLIPSE){
    /* Beside its stone, with one light less than one had: whoever wins two at a time gets on. */
    if (guard.stage == GS_FIGHTS) eclipse_loses(1);
    where_is(w, (guard.x >> FIX_SHIFT) + 5, guard.y, guard.z >> FIX_SHIFT);
    door_yaw = 32768;
  } else if (here) *w = door;
  else {
    where_is(w, (guard.x + guard.wide - 2 * FIX_ONE) >> FIX_SHIFT, guard.y, guard.z >> FIX_SHIFT);
    door_yaw = 32768;
  }
  ends(1);
  air_share = 0;
  pl.yaw = door_yaw;
  sb.yaw = door_yaw;
  return 1;
}

static void wakes_it(int heart, int* at);
void guard_touch(int x, int y, int z){
  int at[5];
  if (guard.stage != GS_NONE || pl.lost) return;
  int heart = terra_geode(win_x + x, y, win_z + z, at);
  if (heart < 0 || !kinds[heart].life || at[0] != win_x + x || at[1] != y || at[2] != win_z + z){
    /* A heart that nobody guards only rings. */
    audio_effect(SFX_BELL_3, 120);
    return;
  }
  wakes_it(heart, at);
}

/* The stone in the middle of the disc of the Edge. */
int guard_stone(int x, int y, int z){ return win_realm == SB_EDGE && win_x + x == EDGE_X && win_z + z == EDGE_Z && (y == EDGE_Y || y == EDGE_Y + 1); }

void guard_lay_hand(void){
  int at[5];
  if (guard.stage != GS_NONE || pl.lost) return;
  if (sb.beaten >> ECLIPSE & 1){
    end_page();
    return;
  }
  if (sb.mode == SB_SURVIVAL && (sb.hearts & 255) != 255){
    /* Each heart one has answers; there is a place for the others. */
    for (int i = 0; i < 8; ++i) if (sb.hearts >> i & 1) spark_fly(pl.x, pl.y + FIX_ONE, pl.z, (EDGE_X - win_x << FIX_SHIFT) + FIX_HALF, EDGE_Y + 2 << FIX_SHIFT, (EDGE_Z - win_z << FIX_SHIFT) + FIX_HALF, guard_lights[i], 24 + i * 5);
    audio_effect(SFX_BELL_0, 120);
    return;
  }
  at[0] = EDGE_X;
  at[1] = EDGE_Y;
  at[2] = EDGE_Z;
  at[3] = 26;
  at[4] = 0;
  wakes_it(ECLIPSE, at);
}

/* E in a fight, before anything else is asked: 1 if it was for that. */
int guard_use(void){
  if (guard.heart != ECLIPSE || pl.lost) return 0;
  return guard.stage == GS_FIGHTS ? eclipse_use() : guard.stage == GS_FALLS ? end_use() : 0;
}

void guard_hud(struct Frame* f){ if (guard.stage != GS_NONE && guard.heart == ECLIPSE) eclipse_hud(f); }

/* Its stone is always there, whatever somebody has done to it: nobody can lose the end. */
static void stone_stays(void){
  int x = EDGE_X - win_x;
  int z = EDGE_Z - win_z;
  if (win_realm != SB_EDGE || g_ticks % 50 || x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_W - 2 || !win_ready(x, z)) return;
  int is = world_get(x, EDGE_Y + 1, z);
  int want = sb.beaten >> ECLIPSE & 1 ? BLOCK_SOCKET_LIT : BLOCK_SOCKET;
  if (is != want && !in_the_way(x, EDGE_Y + 1, z)) set_block(x, EDGE_Y + 1, z, want);
}

/* It begins: whose hall, where its heart stands, its radius, and how high the heart is over the floor. */
static void wakes_it(int heart, int* at){
  if (!was){
    was = (unsigned char*)plat_alloc(CELLS);
    want = (unsigned char*)plat_alloc(CELLS);
    if (!was || !want) return;
  }
  guard.stage = GS_WAKES;
  guard.time = 0;
  guard.heart = heart;
  guard.X = at[0];
  guard.Z = at[2];
  guard.y = at[1] - at[4];
  guard.high = at[4];
  guard.r = at[3];
  guard.wide = ((guard.r - 3) << FIX_SHIFT) + FIX_HALF;
  guard.top = (guard.r + guard.r / 2 - 2) << FIX_SHIFT;
  guard.floor = guard.y << FIX_SHIFT;
  guard.plane = guard.floor;
  guard.x = ((at[0] - win_x) << FIX_SHIFT) + FIX_HALF;
  guard.z = ((at[2] - win_z) << FIX_SHIFT) + FIX_HALF;
  guard.most = kinds[heart].life;
  guard.life = guard.most;
  guard.phase = 1;
  guard.least = 0;
  guard.phase_time = 0;
  guard.struck = 1000;
  guard.away = 0;
  guard.taken = 0;
  half = guard.r + 2;
  low = fx_max(guard.y + guard.r / 2 - guard.r - 2, 2);
  side = BALL_SIDE;
  tall = BALL_TALL;
  if (heart == ECLIPSE){
    side = DISC_SIDE;
    tall = DISC_TALL;
    low = guard.y - 1;
    guard.wide = 26 << FIX_SHIFT;
  }
  made = 0;
  floored = 0;
  awarded = 0;
  guard_blame = -1;
  zones_clear();
  for (int i = 0; i < GUARD_PARTS; ++i) parts[i] = -1;
  for (int i = 0; i < LOOSE; ++i) loose[i].type = 0;
  /* Whatever small has got in here is gone. */
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || guard_out(m->x, m->z) > (guard.r + 3) << FIX_SHIFT || fx_abs(m->y - guard.floor) > (guard.r * 2) << FIX_SHIFT) continue;
    mob_puff(m, 0x667, 14);
    mob_free(m);
  }
  plays = 1;
  audio_music(MUSIC_NONE);
  audio_effect(SFX_SUN_ASK, 230);
  int lx = guard.x;
  int ly = (at[1] << FIX_SHIFT) + FIX_HALF;
  spark_burst(lx, ly, guard.z, guard_lights[heart], 40, 8000, 7);
  hall_light(0x383838);
  hall_air(0x000000, 0);
  switch (heart){
  case HEART_GREEN: root_wakes(); break;
  case HEART_BLUE: wyrm_wakes(); break;
  case HEART_WHITE: gale_wakes(); break;
  case HEART_YELLOW: dynamo_wakes(); break;
  case HEART_VIOLET: bells_wakes(); break;
  case HEART_RED: kiln_wakes(); break;
  case HEART_OPAL: prism_wakes(); break;
  case HEART_BLACK: umbra_wakes(); break;
  case ECLIPSE: eclipse_wakes(); break;
  }
}

/* The ball shuts, its floor changes, the heart goes down with its pillar. */
static void wakes(void){
  int all = (half * 2 + 1) * (half * 2 + 1);
  if (guard.time == 14){
    /* A wave out of the heart carries off whoever stands close to it. */
    int a = guard_way(pl.x, pl.z);
    int out = guard_out(pl.x, pl.z);
    int far = (guard.wide - out - FIX_ONE) / 24;
    if (far > 0){
      pl.vx = fx_mul(fx_cos(a), fx_min(far, THROWN_BACK));
      pl.vz = fx_mul(fx_sin(a), fx_min(far, THROWN_BACK));
      pl.vy = 3600;
      pl.ground = 0;
    }
    guard_shake(40);
    audio_effect(SFX_BLAST, 170);
    audio_effect(SFX_GATE_CLOSE, 220);
    for (int i = 0; i < 40; ++i) spark(guard.x, guard.floor + FIX_ONE, guard.z, fx_mul(fx_cos(i * 102), 16000), 300, fx_mul(fx_sin(i * 102), 16000), guard_lights[guard.heart], 40, 7);
  }
  if (guard.time > 14 && guard.time < 40){
    /* It carries one on in the air. */
    int a = guard_way(pl.x, pl.z);
    if (guard_out(pl.x, pl.z) < guard.wide - 2 * FIX_ONE){
      pl.vx = guard_near(pl.vx, fx_mul(fx_cos(a), THROWN_BACK), 1600);
      pl.vz = guard_near(pl.vz, fx_mul(fx_sin(a), THROWN_BACK), 1600);
    }
  }
  if (guard.time > 16 && made < all){
    int changed = 0;
    for (int i = 0; i < all / (SHUTS - 18) + 1 && made < all && changed < 60; ++i){
      changed += column_ready(made % (half * 2 + 1), made / (half * 2 + 1));
      made += 1;
    }
    /* Everything waits until the hall is ready. */
    if (guard.time >= SHUTS - 2 && made < all) guard.time -= 1;
    if (made == all) again();
  }
  if (made == all && guard.time > FLOOR_FROM) floor_spreads((guard.time - FLOOR_FROM) / FLOOR_PACE);
  if (guard.time < kinds[guard.heart].wakes) return;
  floor_spreads(half);
  guard.stage = GS_FIGHTS;
  guard.time = 0;
  fought = guard.heart;
}

void guard_award(void){
  if (guard.stage != GS_FALLS || awarded) return;
  if (guard.heart == ECLIPSE){
    /* Until somebody has laid a hand on it sb.lights remembers that it lies there. */
    if (!end_given()) return;
    awarded = 1;
    sb.beaten |= 1 << ECLIPSE;
    sb.lights = 0;
    sb.count[COUNT_BEATEN] += 1;
    sb.health = sb.most;
    return;
  }
  struct GuardKind* k = &kinds[guard.heart];
  int bit = 1 << guard.heart;
  awarded = 1;
  sb.count[COUNT_BEATEN] += 1;
  if (!(sb.beaten & bit)){
    sb.most = fx_min(sb.most + 2, 24);
    if (k->item) pack_add(k->item, 1);
    if (k->item) sand_hud_got(k->item, 1);
  }
  sb.beaten |= bit;
  sb.hearts |= bit;
  sb.health = sb.most;
  if (sb.mode == SB_SURVIVAL){
    pack_add(ITEM_SHARD + guard.heart, k->shards);
    sand_hud_got(ITEM_SHARD + guard.heart, k->shards);
  }
}

#define LIGHT_HIGH 3
/* The hall of light that stays: the floor of the guardian, a ring of lamps in it, and in the
 * place of the heart a pillar of light that leads up into the open (heart_lifts). */
static void stays(void){
  int lamp = kinds[guard.heart].lamp;
  for (int dz = 1 - guard.r; dz < guard.r; ++dz) for (int dx = 1 - guard.r; dx < guard.r; ++dx){
    int flat = dx * dx + dz * dz;
    if (flat > (guard.r - 3) * (guard.r - 3)) continue;
    int at = cell_of(dx + half, guard.y - 1, dz + half);
    int type = want[at];
    if ((dx & 3) == 0 && (dz & 3) == 0 && flat > 20) type = lamp;
    was[at] = (unsigned char)type;
    keep_put(guard.X + dx, guard.y - 1, guard.Z + dz, type);
  }
  for (int k = 0; k <= guard.high; ++k){
    int at = cell_of(half, guard.y + k, half);
    int type = k < LIGHT_HIGH ? BLOCK_VEIL : BLOCK_AIR;
    was[at] = (unsigned char)type;
    keep_put(guard.X, guard.y + k, guard.Z, type);
  }
}

#define HEART_COMES 150              /* ticks before the end: the heart is on its way to the player */
static void falls(void){
  if (guard.heart == ECLIPSE){
    end_tick();
    return;
  }
  int left = kinds[guard.heart].falls - guard.time;
  switch (guard.heart){
  case HEART_GREEN: root_falls(); break;
  case HEART_BLUE: wyrm_falls(); break;
  case HEART_WHITE: gale_falls(); break;
  case HEART_YELLOW: dynamo_falls(); break;
  case HEART_VIOLET: bells_falls(); break;
  case HEART_RED: kiln_falls(); break;
  case HEART_OPAL: prism_falls(); break;
  case HEART_BLACK: umbra_falls(); break;
  }
  if (left == HEART_COMES){
    int y = guard.floor + 3 * FIX_ONE;
    for (int i = 0; i < 9; ++i) spark_fly(guard.from_x, y, guard.from_z, pl.x, pl.y + FIX_ONE, pl.z, i & 1 ? 0xFFF : guard_lights[guard.heart], 40 + i * 4);
    spark_burst(guard.from_x, y, guard.from_z, guard_lights[guard.heart], 40, 5200, 7);
    audio_effect(SFX_CALL_OUT, 200);
  }
  if (left == HEART_COMES - 56){
    guard_award();
    audio_moment(MOMENT_SAND_HEART, guard.heart);
    spark_burst(pl.x, pl.y + FIX_ONE, pl.z, guard_lights[guard.heart], 50, 5200, 7);
    hall_light(0xFFFFFF);
    hall_air(0, 0);
  }
  if (left > 0) return;
  guard_award();
  stays();
  ends(1);
  if (plays) audio_music(MUSIC_NONE);
  plays = 0;
}

/* For tests on the machine: which heart + 1, and the phase it is to begin with. */
static int trying;
static int trying_phase;
void guard_try(int heart, int phase){
  int at[3];
  if (heart == ECLIPSE){
    /* phase: how many of the lights burn already; 7: all, for the last minute; 8: it has fallen; 9: it does not wake. */
    if (win_realm != SB_EDGE){
      trying = -1 - heart;
      trying_phase = phase;
      sand_travel(SB_EDGE, 5, EDGE_Y, EDGE_Z);
      return;
    }
    trying = heart + 1;
    sb.hearts = 255;
    sb.lights = phase == 8 ? 255 | LIGHTS_FALLEN : phase == 7 ? 255 : (1 << phase) - 1;
    return;
  }
  /* The machine starts on the Surface. A negative request waits for the window to change
   * before looking up the geode, since terra_nearest only knows the current realm. */
  if (heart >= HEART_VIOLET && win_realm != SB_HOLLOW){
    trying = -1 - heart;
    trying_phase = phase;
    sand_travel(SB_HOLLOW, 0, 0, 0);
    return;
  }
  trying = 0;
  if (!terra_nearest(PLACE_GEODE + heart, win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT), 3000, at)) return;
  trying = heart + 1;
  trying_phase = phase;
  sand_travel(win_realm, at[0] + 3, at[1] - 3, at[2]);
}

/* The same for the disc: it stands at its rim and looks at what there is to see. */
static void try_disc(void){
  if (guard.stage == GS_NONE && trying_phase < 9 && !(sb.beaten >> ECLIPSE & 1)) guard_lay_hand();
  if (guard.stage == GS_NONE) return;
  if (guard.stage == GS_FALLS && guard.time > 400) guard_use();
  /* Near enough for a hand on it, when it lies there. */
  player_place(guard.x + ((guard.stage == GS_FALLS ? 9 : 15) << FIX_SHIFT), guard.floor, guard.z, 32768);
  pl.pitch = guard.stage == GS_FALLS && end_given() ? 5000 : 2600;
}

static void try_tick(void){
  int at[5];
  if (trying < 0){
    if (win_realm == (trying == -1 - ECLIPSE ? SB_EDGE : SB_HOLLOW)) guard_try(-1 - trying, trying_phase);
    return;
  }
  sb.health = sb.most;
  sb.hints = -1;
  if (trying == ECLIPSE + 1){
    try_disc();
    return;
  }
  if (guard.stage == GS_NONE){
    if (terra_geode(win_x + (pl.x >> FIX_SHIFT), pl.y >> FIX_SHIFT, win_z + (pl.z >> FIX_SHIFT), at) == trying - 1 && trying_phase < 9) guard_touch(at[0] - win_x, at[1], at[2] - win_z);
    if (trying_phase < 9) return;
    guard.x = pl.x - 7 * FIX_ONE;
    guard.z = pl.z;
  }
  if (guard.stage == GS_FIGHTS && guard.phase < trying_phase) guard.life = guard.least;
  /* It stands where one sees the most, and looks there. */
  pl.yaw = guard_angle(guard.x, guard.z) + 2048 << 4 & 65535;
  pl.pitch = 1500;
  if (guard.stage == GS_FIGHTS) guard_inside(&pl.x, &pl.z, guard.wide * 3 / 4);
}

void guard_phase(int phase){
  guard.phase = phase;
  guard.phase_time = 0;
}

static void its_tick(void){
  switch (guard.heart){
  case HEART_GREEN: root_tick(); break;
  case HEART_BLUE: wyrm_tick(); break;
  case HEART_WHITE: gale_tick(); break;
  case HEART_YELLOW: dynamo_tick(); break;
  case HEART_VIOLET: bells_tick(); break;
  case HEART_RED: kiln_tick(); break;
  case HEART_OPAL: prism_tick(); break;
  case HEART_BLACK: umbra_tick(); break;
  case ECLIPSE: eclipse_tick(); break;
  }
}

void guard_tick(void){
  light_tick();
  if (trying) try_tick();
  if (guard.stage == GS_NONE){
    door_tick();
    stone_stays();
    return;
  }
  guard.x = ((guard.X - win_x) << FIX_SHIFT) + FIX_HALF;
  guard.z = ((guard.Z - win_z) << FIX_SHIFT) + FIX_HALF;
  guard.time += 1;
  loose_tick();
  if (guard.stage == GS_WAKES){
    /* Somebody who has fought it a moment ago has seen it wake, and wants to go on. */
    int left = fought != guard.heart ? 1 : guard.heart == ECLIPSE ? 3 : 2;
    while (left > 0 && guard.stage == GS_WAKES){
      wakes();
      if (guard.stage == GS_WAKES) its_tick();
      left -= 1;
      if (left && guard.stage == GS_WAKES) guard.time += 1;
    }
    return;
  }
  if (guard.stage == GS_FALLS){
    falls();
    return;
  }
  /* Somebody who has got out, whichever way, has left the fight. */
  guard.away = inside() || pl.lost ? 0 : guard.away + 1;
  if (guard.away > AWAY_MOST){
    if (guard.heart == ECLIPSE) eclipse_loses(1);
    ends(1);
    return;
  }
  guard.phase_time += 1;
  guard.struck += 1;
  for (int i = 0; i < GUARD_PARTS; ++i) if (part_mob(i)) part_mob(i)->life = PART_LIFE;
  its_tick();
  if (g_ticks - asked > 2) guard.taken = 0;
  zones_tick();
  if (guard.heart != ECLIPSE) sand_hud_guard(guard.heart, guard.life, guard.most);
  if (guard.life > 0 || pl.lost) return;
  guard.stage = GS_FALLS;
  guard.time = 0;
  guard.from_x = guard.x;
  guard.from_z = guard.z;
  zones_clear();
  shots_clear();
  parts_clear();
  audio_music(MUSIC_NONE);
  fight_stop(14);
  guard_shake(60);
  audio_effect(SFX_COUNTER, 240);
  audio_effect(SFX_MOB_BURSTS, 240);
  if (guard.heart == ECLIPSE) end_begin();
}

void guard_shift(int dx, int dz){
  if (guard.stage == GS_NONE) return;
  dx <<= FIX_SHIFT;
  dz <<= FIX_SHIFT;
  guard.x -= dx;
  guard.z -= dz;
  guard.from_x -= dx;
  guard.from_z -= dz;
  for (int i = 0; i < ZONES; ++i){
    zones[i].x -= dx;
    zones[i].z -= dz;
  }
  switch (guard.heart){
  case HEART_GREEN: root_shift(dx, dz); break;
  case HEART_BLUE: wyrm_shift(dx, dz); break;
  case HEART_WHITE: gale_shift(dx, dz); break;
  case HEART_YELLOW: dynamo_shift(dx, dz); break;
  case HEART_VIOLET: bells_shift(dx, dz); break;
  case HEART_RED: kiln_shift(dx, dz); break;
  case HEART_OPAL: prism_shift(dx, dz); break;
  case HEART_BLACK: umbra_shift(dx, dz); break;
  case ECLIPSE: eclipse_shift(dx, dz); break;
  }
}

/* ---- the picture ---- */

/* A guardian stands in a light of its own, or it would have no other colour than its hall. */
int guard_hue = HUE_WHITE;
int guard_bright = 120;
void guard_model(struct Frame* f, int model, int pose, int x, int y, int z, int yaw, int flash){
  mob_model(f, model, pose, x, y, z, yaw & ANGLE_MASK, flash == 1 ? HUE_FLASH : guard_hue, flash ? 255 : guard_bright);
}

/* The sign of a blow on the floor (tools/models/sand_signs.py): where, and in four stages when. */
#define LAST_TICKS 7                 /* of a sign, in which it is white */
void sign_draw(struct Frame* f, int model, int pose, int x, int z, int yaw){
  if (f->models < DRAWN_MODELS - 8) mob_model(f, model, pose, x, guard.plane + 1200, z, yaw & ANGLE_MASK, HUE_OWN, 255);
}

#define LANE_PIECE 196608            /* three blocks */
static void zone_shows(struct Frame* f, struct Zone* z);
static void zone_draw(struct Frame* f, struct Zone* z){
  int plane = guard.plane;
  if (z->plane) guard.plane = guard.floor + z->plane;
  zone_shows(f, z);
  guard.plane = plane;
}

static void zone_shows(struct Frame* f, struct Zone* z){
  int comes = z->sign - z->time;
  if (comes < 0 || !z->shown) return;
  int stage = comes < LAST_TICKS ? 3 : z->time * 3 / fx_max(z->sign - LAST_TICKS, 1);
  if (z->shape == ZONE_DISC || z->shape == ZONE_RING){
    int r = z->shape == ZONE_DISC ? z->r : z->r0;
    if (r < 150000) sign_draw(f, MODEL_SIGN_DISC, POSE_SIGN_DISC_SMALL + stage, z->x, z->z, z->time * 5);
    else if (r < 225000) sign_draw(f, MODEL_SIGN_DISC, POSE_SIGN_DISC_LARGE + stage, z->x, z->z, z->time * 5);
    else sign_draw(f, MODEL_SIGN_FIELD, (r < 320000 ? POSE_SIGN_FIELD_FOUR : POSE_SIGN_FIELD_SIX) + stage, z->x, z->z, z->time * 5);
    return;
  }
  if (z->shape == ZONE_SWEEP || z->shape == ZONE_WALL || z->shape == ZONE_PIE) return;
  int c = fx_cos(z->yaw);
  int s = fx_sin(z->yaw);
  int pose = (z->half < 54000 ? POSE_SIGN_LANE_SLIM : z->half < 82000 ? POSE_SIGN_LANE_WIDE : POSE_SIGN_LANE_BROAD) + stage;
  /* It runs out from where the blow begins. */
  int reached = z->r0 + fx_mul(z->r - z->r0, fx_min(z->time * 6 << FIX_SHIFT, fx_max(z->sign, 1) << (FIX_SHIFT + 1)) / fx_max(z->sign, 1));
  for (int far = z->r0; far < fx_min(reached, z->r - LANE_PIECE / 4); far += LANE_PIECE){
    int mid = fx_min(far, fx_max(z->r - LANE_PIECE, z->r0)) + LANE_PIECE / 2;
    sign_draw(f, MODEL_SIGN_LANE, pose, z->x + fx_mul(c, mid), z->z + fx_mul(s, mid), z->yaw);
  }
}

void guard_draw(struct Frame* f){
  if (guard.stage == GS_NONE) return;
  for (int i = 0; i < ZONES; ++i) if (zones[i].shape) zone_draw(f, &zones[i]);
  switch (guard.heart){
  case HEART_GREEN: root_draw(f); break;
  case HEART_BLUE: wyrm_draw(f); break;
  case HEART_WHITE: gale_draw(f); break;
  case HEART_YELLOW: dynamo_draw(f); break;
  case HEART_VIOLET: bells_draw(f); break;
  case HEART_RED: kiln_draw(f); break;
  case HEART_OPAL: prism_draw(f); break;
  case HEART_BLACK: umbra_draw(f); break;
  case ECLIPSE: eclipse_draw(f); break;
  }
}

void guard_advice(struct Advice* a){
  a->go = 0;
  a->strike = 0;
  a->keys = 0;
  switch (guard.heart){
  case HEART_GREEN: root_advice(a); break;
  case HEART_BLUE: wyrm_advice(a); break;
  case HEART_WHITE: gale_advice(a); break;
  case HEART_YELLOW: dynamo_advice(a); break;
  case HEART_VIOLET: bells_advice(a); break;
  case HEART_RED: kiln_advice(a); break;
  case HEART_OPAL: prism_advice(a); break;
  case HEART_BLACK: umbra_advice(a); break;
  case ECLIPSE: eclipse_advice(a); break;
  }
}
