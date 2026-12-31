/* The player: walking, climbing, swimming, digging, building, and the lamp that is
 * their life (game.h). */
#include "game.h"
#include "body.h"
#include "air.h"
#include "sand.h"

struct Player pl;
int look_x;
int look_y;
int look_z;

/* Speeds in 16.16 blocks a tick. */
#define WALK 4915                    /* 4.5 blocks a second */
#define RUN 7646                     /* 7 */
#define FLY 9830                     /* 9 blocks a second (18 with Shift) */
/* In the sandbox one may choose. */
static int fly_speed(void){
  static short parts[4] = {4, 2, 8, 12};                               /* fourths of it, slowest to fastest from place 1 on */
  return sand_on ? FLY * parts[sb.wing & 3] / 4 : FLY;
}
#define SWIM 3277                    /* 3 */
#define SWIM_FAST 6007               /* with the diver's breath */
#define CLIMB 3277
#define SAFE 80                      /* ticks after a blow in which there is no other */
#define HOIST 36                     /* ticks that one can go on pulling oneself up */
#define RIDE_AIR 120                 /* ticks for which one keeps the pace of what one has jumped off */
#define PERCH 60                     /* ticks after climbing in which one does not walk off an edge */
#define SOFT_TIME 16                 /* and after the key for treading softly has been let go */
#define CAREFUL_LOW 13000            /* how much lower the eye is when one treads carefully */
#define STRUCK_REACH (6 << FIX_SHIFT)  /* from a struck crystal to the sun it belongs to */
#define ASKED_REACH (9 << FIX_SHIFT)
#define BROUGHT_REACH (4 << FIX_SHIFT) /* from a block put down to a sun that it may be meant for */
#define EDGE_LOOK -22000             /* sine of the angle, 16.16, from which on one looks down over an edge */
#define BURNT 240                    /* ticks after lava in which its light does not help */
#define GRIP 5200                    /* how near one has to be to hold on: 0.08 */
#define CATCH 10000                  /* and how much farther to the side when one falls past: 0.15 */
#define FEET 6000                    /* what is beside the feet is at least so high over their soles */
#define JUMP 6280                    /* carries 1.25 blocks up */
#define GRAVITY 240
#define FALL_MOST 32768              /* 30 a second */
#define GLIDE_FALL 2185              /* 2 a second */
#define AIM_MAX 15473                /* 85 degrees up or down */
#define PUT_PACE 11                  /* ticks from one block to the next */
#define SWING 14                     /* ticks of a stroke */
#define STEP_WAY 131072              /* a step is heard every two blocks */

/* Ticks to dig a block, by its kind (DIG_*) and the pick; 0: it does not go. */
static short dig_time[28] = {
  0, 0, 0, 0,                        /* none */
  30, 18, 12, 8,                     /* soft */
  44, 24, 15, 10,                    /* wood */
  0, 58, 30, 18,                     /* stone */
  0, 0, 44, 24,                      /* old */
  0, 0, 0, 70,                       /* hard */
  0, 0, 0, 0};                       /* shell */

/* ---- bodies ---- */

/* Whether a block stops a body. */
static int stops(int x, int y, int z){
  return g_blocks[world_get(x, y, z)].flags & BF_SOLID;
}

int body_fits(int x, int y, int z, int half, int height){
  int x1 = (x + half - 1) >> FIX_SHIFT;
  int y1 = (y + height - 1) >> FIX_SHIFT;
  int z1 = (z + half - 1) >> FIX_SHIFT;
  for (int by = y >> FIX_SHIFT; by <= y1; ++by){
    for (int bz = (z - half) >> FIX_SHIFT; bz <= z1; ++bz){
      for (int bx = (x - half) >> FIX_SHIFT; bx <= x1; ++bx) if (stops(bx, by, bz)) return 0;
    }
  }
  return !body_stops(x, y, z, half, height);
}

#define SEAL_AGAIN 50                /* ticks to the next answer */
static int seal_told;
static int tower;                    /* consecutive blocks placed underfoot */

/* A new arrival cannot still be climbing or building at the old place. */
void player_place(int x, int y, int z, int yaw){
  tower = 0;
  seal_told = g_ticks - SEAL_AGAIN;
  pl.climbing = 0;
  pl.x = x;
  pl.y = y;
  pl.z = z;
  pl.vx = 0;
  pl.vy = 0;
  pl.vz = 0;
  pl.yaw = yaw;
  pl.pitch = 0;
  pl.eye = EYE_HEIGHT;
  pl.dig = 0;
  pl.air = 0;
  pl.lost = 0;
  pl.burnt = 0;
  pl.hoist = 0;
  pl.perch = 0;
  pl.soft = 0;
  pl.on_body = -1;
  pl.ride_left = 0;
  pl.helm = -1;
  pl.steers = 0;
  pl.ground = 1;
  /* Marks may stand a hair inside a block. */
  while (!body_fits(pl.x, pl.y, pl.z, BODY_HALF, BODY_HEIGHT) && pl.y < (WORLD_H - 3) << FIX_SHIFT) pl.y = (pl.y & ~FIX_MASK) + FIX_ONE;
}

/* Is there something to climb in one row of blocks around a place? */
static int climb_row(int x, int y, int z, int half){
  for (int bz = (z - half) >> FIX_SHIFT; bz <= (z + half) >> FIX_SHIFT; ++bz){
    for (int bx = (x - half) >> FIX_SHIFT; bx <= (x + half) >> FIX_SHIFT; ++bx){
      int type = world_get(bx, y, bz);
      if (g_blocks[type].flags & BF_CLIMB) return 1;
      /* A seed is nothing to climb, but the foot of what has grown out of it is. */
      if (type == BLOCK_SEED && (g_blocks[world_get(bx, y + 1, bz)].flags & BF_CLIMB)) return 1;
    }
  }
  return 0;
}

/* Is there something to climb at one side of the player, or all round? */
static int climb_at(int x, int z, int half){
  int low = (pl.y + FEET) >> FIX_SHIFT;
  int high = (pl.y + FIX_ONE) >> FIX_SHIFT;
  return climb_row(x, low, z, half) || (high > low && climb_row(x, high, z, half)) || thing_climbed(x, pl.y, z);
}

/* The same on a ship, or on whatever else moves: its number + 1, or 0. */
static int climb_body(int x, int z, int half){ return body_climbed(x, pl.y + FEET, z, half, FIX_ONE - FEET); }

static int climbs_at(int x, int z, int half){ return climb_at(x, z, half) || climb_body(x, z, half); }

/* Is what one walks against there only a post: no more than POST blocks of something to climb,
 * with a lamp or a rag on it? Nobody means to climb that who goes along a way. */
#define POST 3
static int post_at(int x, int z, int half){
  int low = (pl.y + FEET) >> FIX_SHIFT;
  int posts = 0;
  if (thing_climbed(x, pl.y, z) || climb_body(x, z, half)) return 0;
  for (int bz = (z - half) >> FIX_SHIFT; bz <= (z + half) >> FIX_SHIFT; ++bz){
    for (int bx = (x - half) >> FIX_SHIFT; bx <= (x + half) >> FIX_SHIFT; ++bx){
      int foot = world_get(bx, low, bz);
      /* A growing shoot or a handhold starting at chest height
       * beside a capped post still gives a way up. */
      if (foot == BLOCK_ROOT) return 0;
      if (!(g_blocks[foot].flags & BF_CLIMB)){
        if (g_blocks[world_get(bx, low+1, bz)].flags & BF_CLIMB) return 0;
        continue;
      }
      int top = low + 1;
      while (top < low + POST && (g_blocks[world_get(bx, top, bz)].flags & BF_CLIMB)) ++top;
      int cap = g_blocks[world_get(bx, top, bz)].flags;
      if ((cap & BF_CLIMB) || !(cap & BF_SOLID)) return 0;
      posts += 1;
    }
  }
  return posts > 0;
}

/* On a single trunk or rope one would slide off at its side at the least slant. Whoever
 * climbs with nothing but the key for ahead is drawn to its middle along the axis across
 * it. `along` is where they are on that axis and `speed` how fast they go; the other
 * coordinate of the trunk is `there`, and across_z says that the axis is z. Returns the new
 * speed. */
#define CLING 1500                   /* 16.16 blocks a tick */
static int cling(int speed, int along, int there, int across_z){
  int y = (pl.y + FIX_HALF) >> FIX_SHIFT;
  int here = along >> FIX_SHIFT;
  int found = -1;
  for (int k = here - 1; k <= here + 1; ++k){
    if (!(g_blocks[across_z ? world_get(there, y, k) : world_get(k, y, there)].flags & BF_CLIMB)) continue;
    if (found >= 0) return speed;                                      /* a wall of it */
    found = k;
  }
  return found < 0 ? speed : fx_clamp(((found << FIX_SHIFT) + FIX_HALF - along) >> 3, -CLING, CLING);
}

/* Is there an edge that one must not go over before one's next step? The feet count for a
 * little less than the body, so that one stops before the last inch. A single step down is
 * no edge. */
#define EDGE_FEET 13660              /* BODY_HALF less a tenth of a block */
#define EDGE_BACK 8000
static int in_the_air(int x, int z){
  return body_fits(x, pl.y - FIX_HALF, z, EDGE_FEET, BODY_HEIGHT) && body_fits(x, pl.y - FIX_ONE - FIX_HALF, z, EDGE_FEET, BODY_HEIGHT);
}

static int edge_stops(int dx, int dz){
  if (!in_the_air(pl.x + dx, pl.z + dz)) return 0;
  if (!body_fits(pl.x, pl.y - FIX_HALF, pl.z, EDGE_FEET, BODY_HEIGHT)) return 1;
  /* Both heels may overhang a corner on landing. Neither one-axis
   * look back then finds the block. Keep the last actual point of
   * support, allowing steps inwards along either axis. */
  if (pl.soft && pl.ground && body_fits(pl.x + dx, pl.y - FIX_HALF, pl.z + dz, BODY_HALF, FIX_HALF)) return 1;
  /* Who treads softly and is beyond it already, with a heel still on it, does not go farther out. */
  return pl.soft && pl.ground && !in_the_air(pl.x - (dx > 0 ? EDGE_BACK : dx < 0 ? -EDGE_BACK : 0), pl.z - (dz > 0 ? EDGE_BACK : dz < 0 ? -EDGE_BACK : 0));
}

/* ---- railings ----
 *
 * A step of one block is taken in passing. A railing one block high would then hold nobody:
 * whoever brushes against it along a gallery goes over it, and down. So what railings are made
 * of (BF_RAIL) is no step where the floor ends behind it. A jump leads over it. */
#define RAIL_FALL 196608             /* three blocks down behind it there is nothing */

/* Is any of it beside the feet of somebody who stands at this place? */
static int railed(int x, int z){
  int y = (pl.y + FEET) >> FIX_SHIFT;
  int x1 = (x + BODY_HALF - 1) >> FIX_SHIFT;
  int z1 = (z + BODY_HALF - 1) >> FIX_SHIFT;
  for (int bz = (z - BODY_HALF) >> FIX_SHIFT; bz <= z1; ++bz){
    for (int bx = (x - BODY_HALF) >> FIX_SHIFT; bx <= x1; ++bx) if (g_blocks[world_get(bx, y, bz)].flags & BF_RAIL) return 1;
  }
  return body_railed(x, pl.y + FEET, z, BODY_HALF, 1);
}

/* Does a railing hold whoever moves so far along one axis? A post in it counts as well: it has
 * a length of railing on either side. */
static int railing(int dx, int dz){
  int x = pl.x + dx;
  int z = pl.z + dz;
  int along_x = dz ? FIX_ONE : 0;
  int along_z = dx ? FIX_ONE : 0;
  if (!railed(x, z) && !(railed(x - along_x, z - along_z) && railed(x + along_x, z + along_z))) return 0;
  int behind = FIX_ONE + 2 * BODY_HALF;
  if (dx) x = pl.x + (dx > 0 ? behind : -behind);
  if (dz) z = pl.z + (dz > 0 ? behind : -behind);
  return body_fits(x, pl.y - RAIL_FALL, z, EDGE_FEET, BODY_HEIGHT + RAIL_FALL);
}

#define CRACK_TIME 9                 /* ticks in the air */
#define CRACK_DEEP 14000             /* a fifth of a block */

/* Move along one level axis as far as nothing is in the way; on the ground, and at the
 * surface of water, a step of one block is taken in passing. Returns 1 if something was in the way. */
static int slide(int dx, int dz){
  if (dx == 0 && dz == 0) return 0;
  if (body_fits(pl.x + dx, pl.y, pl.z + dz, BODY_HALF, BODY_HEIGHT)){
    /* Whoever has just climbed up stands on the end of the root before walking on, and whoever
     * treads softly does not leave the edge. */
    if ((pl.perch || pl.soft) && !pl.climbing && edge_stops(dx, dz)){
      /* All the way, or the rest of the step would carry them over once the key is let go. */
      if (dx) pl.vx = 0;
      if (dz) pl.vz = 0;
      return 0;
    }
    pl.x += dx;
    pl.z += dz;
    return 0;
  }
  /* Over a gap of one block, between a ship and a quay for example, one walks: until the
   * other side one falls no more than a hand's breadth. */
  int crack = !pl.ground && !pl.wet && !pl.climbing && pl.air <= CRACK_TIME && pl.vy <= 0;
  if ((pl.ground || crack || pl.wet == 1 || pl.hoist > 0) && !railing(dx, dz)){             /* and out of the water */
    int up = (pl.y & ~FIX_MASK) + FIX_ONE;
    int body = body_stops(pl.x + dx, pl.y, pl.z + dz, BODY_HALF, BODY_HEIGHT) - 1;
    if (body >= 0) up = pl.y - ((pl.y - bodies[body].y) & FIX_MASK) + FIX_ONE;
    if ((!crack || up - pl.y <= CRACK_DEEP) && body_fits(pl.x, up, pl.z, BODY_HALF, BODY_HEIGHT) && body_fits(pl.x + dx, up, pl.z + dz, BODY_HALF, BODY_HEIGHT)){
      pl.eye -= up - pl.y;
      pl.y = up;
      pl.x += dx;
      pl.z += dz;
      pl.hoist = 0;
      return 0;
    }
    /* A pier one block over the water: one pulls oneself up on it. */
    up += FIX_ONE;
    if (pl.wet == 1 && body < 0 && body_fits(pl.x, up, pl.z, BODY_HALF, BODY_HEIGHT) && body_fits(pl.x + dx, up, pl.z + dz, BODY_HALF, BODY_HEIGHT)) pl.hoist = HOIST;
  }
  /* Right up to it. */
  if (dx > 0) pl.x = fx_max(pl.x, ((pl.x + BODY_HALF + dx) & ~FIX_MASK) - BODY_HALF - 1);
  if (dx < 0) pl.x = fx_min(pl.x, ((pl.x - BODY_HALF + dx) & ~FIX_MASK) + FIX_ONE + BODY_HALF);
  if (dz > 0) pl.z = fx_max(pl.z, ((pl.z + BODY_HALF + dz) & ~FIX_MASK) - BODY_HALF - 1);
  if (dz < 0) pl.z = fx_min(pl.z, ((pl.z - BODY_HALF + dz) & ~FIX_MASK) + FIX_ONE + BODY_HALF);
  return 1;
}

/* Move up or down. */
#define HARD_FALL 20000              /* so fast one is after falling a dozen blocks */
static void lift(int dy){
  pl.ground = 0;
  if (body_fits(pl.x, pl.y + dy, pl.z, BODY_HALF, BODY_HEIGHT)){
    pl.y += dy;
    return;
  }
  if (dy < 0){
    /* On to the block below. */
    int floor = ((pl.y + dy) & ~FIX_MASK) + FIX_ONE;
    int body = body_stops(pl.x, pl.y + dy, pl.z, BODY_HALF, BODY_HEIGHT) - 1;
    /* The blocks of a body lie at heights of their own. */
    if (body >= 0) floor = pl.y + dy - ((pl.y + dy - bodies[body].y) & FIX_MASK) + FIX_ONE;
    if (floor <= pl.y + 3000) pl.y = floor;
    if (pl.vy < -9000 && pl.air > 20){
      sound_at(SFX_LAND, pl.x, pl.y, pl.z, fx_min(-pl.vy >> 7, 220));
      /* The knees give; and whoever falls far feels the ground, though it does no harm. */
      pl.eye -= fx_min(-pl.vy - 9000, 26000);
      if (pl.vy < -HARD_FALL){
        g_quake = fx_max(g_quake, (-pl.vy - HARD_FALL >> 9) + 8);
        dust(pl.x >> FIX_SHIFT, (pl.y - FIX_HALF) >> FIX_SHIFT, pl.z >> FIX_SHIFT, world_get(pl.x >> FIX_SHIFT, (pl.y - FIX_HALF) >> FIX_SHIFT, pl.z >> FIX_SHIFT), 12);
      }
    }
    pl.ground = 1;
  } else {
    int roof = ((pl.y + BODY_HEIGHT + dy) & ~FIX_MASK) - BODY_HEIGHT;
    if (roof > pl.y) pl.y = roof;
  }
  pl.vy = 0;
}

/* A ship or a whale that moves can run into somebody who stands, swims or hangs in its way.
 * It takes them along by the shortest way out of it; without that they would be held fast
 * until it leaves. Squeezed against a wall they stay where they are. Whoever is aboard is
 * touched by its walls when it turns, and is only moved off them, never through them. */
#define PUSHED_MOST 98304            /* a block and a half */
#define NUDGED_MOST 40000            /* a wall is a block thick, and so far one's other side is from this one */
static void push_out(void){
  int which = body_stops(pl.x, pl.y, pl.z, BODY_HALF, BODY_HEIGHT) - 1;
  if (which < 0) return;
  int most = pl.ride_left > 0 && pl.ride == which ? NUDGED_MOST : PUSHED_MOST;
  for (int far = 1024; far <= most; far += far < 8192 ? 1024 : 8192){
    /* Along the axes, and out of a corner. */
    for (int k = 9; k >= 0; --k){
      int x = pl.x + (k < 6 ? dir_x[k] * far : k & 1 ? far : -far);
      int y = pl.y + (k < 6 ? dir_y[k] * far : 0);
      int z = pl.z + (k < 6 ? dir_z[k] * far : k & 2 ? far : -far);
      if (!body_fits(x, y, z, BODY_HALF, BODY_HEIGHT)) continue;
      pl.x = x;
      pl.y = y;
      pl.z = z;
      return;
    }
  }
}

/* ---- rays ---- */

int ray_x;
int ray_y;
int ray_z;
int ray_face;
int ray_dist;

int ray_cast(int x, int y, int z, int dx, int dy, int dz, int far, int water){
  int pos[3];
  int dir[3];
  int next[3];
  int delta[3];
  int at[3];
  int axis = 0;
  pos[0] = x;
  pos[1] = y;
  pos[2] = z;
  dir[0] = dx;
  dir[1] = dy;
  dir[2] = dz;
  for (int i = 0; i < 3; ++i){
    int size = fx_abs(dir[i]);
    at[i] = pos[i] >> FIX_SHIFT;
    delta[i] = size < 64 ? FX_RECIP_MAX : fx_recip(size);
    int part = dir[i] < 0 ? pos[i] & FIX_MASK : FIX_ONE - (pos[i] & FIX_MASK);
    next[i] = size < 64 ? FX_RECIP_MAX : fx_mul(part, delta[i]);
  }
  for (;;){
    axis = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
    int d = next[axis];
    if (d >= far << FIX_SHIFT) return 0;
    at[axis] += dir[axis] < 0 ? -1 : 1;
    next[axis] += delta[axis];
    int type = world_get(at[0], at[1], at[2]);
    if (type == BLOCK_AIR || (!water && (g_blocks[type].flags & BF_LIQUID))) continue;
    ray_x = at[0];
    ray_y = at[1];
    ray_z = at[2];
    /* The side that the ray comes to looks back along it. */
    ray_face = axis == 0 ? (dir[0] < 0 ? 0 : 1) : axis == 2 ? (dir[2] < 0 ? 2 : 3) : (dir[1] < 0 ? 4 : 5);
    ray_dist = d;
    return 1;
  }
}

/* ---- the belt ---- */

int belt_add(int type, int count){
  for (int i = 0; i < BELT; ++i){
    if (st.kind[i] == type && st.count[i] + count <= STACK_MAX){
      st.count[i] = (unsigned char)(st.count[i] + count);
      return 1;
    }
  }
  for (int i = 0; i < BELT; ++i){
    if (st.count[i] == 0){
      st.kind[i] = (unsigned char)type;
      st.count[i] = (unsigned char)count;
      return 1;
    }
  }
  /* No room. What does something is worth more than what lies about everywhere: the
   * smallest heap of that goes. */
  if (type < BLOCK_SEED){
    hud_fell(BELT, type);
    return 0;
  }
  int least = -1;
  for (int i = 0; i < BELT; ++i) if (st.kind[i] < BLOCK_SEED && (least < 0 || st.count[i] < st.count[least])) least = i;
  if (least < 0) return 0;
  hud_fell(least, st.kind[least]);
  st.kind[least] = (unsigned char)type;
  st.count[least] = (unsigned char)count;
  return 1;
}

int belt_has(int type){
  int n = 0;
  for (int i = 0; i < BELT; ++i) if (st.kind[i] == type) n += st.count[i];
  return n;
}

/* ---- sounds of materials ---- */

/* What a block sounds like: 0 soft, 1 wood, 2 stone, 3 old stone, 4 crystal, 5 metal,
 * 6 sand, 7 snow, in the order of audio.h. */
static int voice_of(int type){
  if (sand_on) return hand_voice(type);
  if (type >= BLOCK_CRYSTAL_GREEN && type <= BLOCK_STAR_OUT) return 4;
  if (type == BLOCK_GLASS || type == BLOCK_ICE || type == BLOCK_NIGHTGLASS) return 4;
  if (type >= BLOCK_IRON && type <= BLOCK_GRATING) return 5;
  if (type == BLOCK_SAND || type == BLOCK_GRAVEL || type == BLOCK_SEABED || type == BLOCK_ASH) return 6;
  if (type == BLOCK_SNOW || type == BLOCK_SNOWY_GRASS) return 7;
  int dig = g_blocks[type].dig;
  return dig == DIG_WOOD || type == BLOCK_ROOT ? 1 : dig == DIG_STONE ? 2 : dig == DIG_OLD || dig == DIG_HARD || dig == DIG_SHELL ? 3 : 0;
}

static short step_sounds[8] = {SFX_STEP_SOIL, SFX_STEP_WOOD, SFX_STEP_STONE, SFX_STEP_STONE, SFX_STEP_STONE, SFX_STEP_METAL, SFX_STEP_SAND, SFX_STEP_SNOW};

/* A step on what is under the feet. */
static void step_sound(void){
  int type = world_get(pl.x >> FIX_SHIFT, (pl.y - 4000) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  if (type == BLOCK_AIR) return;
  int sound = step_sounds[voice_of(type)];
  if (sand_on){
    if (hand_steps(type)) audio_effect(hand_steps(type) == 1 ? SFX_STEP_GRASS : SFX_STEP_LEAVES, 60);
    else audio_effect(sound, 60);
    return;
  }
  if (type == BLOCK_GRASS || type == BLOCK_MEADOW || type == BLOCK_MOSS || type == BLOCK_WINDGRASS) sound = SFX_STEP_GRASS;
  if (type == BLOCK_LEAVES || type == BLOCK_PINE || type == BLOCK_FERN || type == BLOCK_HUMUS) sound = SFX_STEP_LEAVES;
  if (type == BLOCK_FELT || type == BLOCK_ASH) return;
  audio_effect(sound, 60);
}

/* ---- digging and building ---- */

void dust(int x, int y, int z, int type, int count){
  int tile = g_blocks[type].tile[1];
  for (int i = 0; i < count; ++i){
    int texel = g_textures[tile * 256 + fx_random(&g_seed, 256)];
    int colour = texel ? g_palette[texel] : 0x333;
    spark((x << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), (y << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), (z << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE),
          fx_random(&g_seed, 2400) - 1200, fx_random(&g_seed, 3000), fx_random(&g_seed, 2400) - 1200, colour, 24 + fx_random(&g_seed, 20), 0);
  }
}

/* What the player looks at. */
/* Over an edge there is nothing to aim at but the side of the block under one's own feet,
 * which one cannot see. */
static void aim_at_edge(void){
  if (!pl.ground || pl.on_body >= 0 || look_y > EDGE_LOOK || !st.count[st.slot]) return;
  int y = (pl.y - 4000) >> FIX_SHIFT;
  int most = -1;
  /* The block that carries most of the feet, also when one leans out over its corner. */
  for (int k = 0; k < 4; ++k){
    int x = (pl.x + (k & 1 ? BODY_HALF : -BODY_HALF)) >> FIX_SHIFT;
    int z = (pl.z + (k & 2 ? BODY_HALF : -BODY_HALF)) >> FIX_SHIFT;
    if (!(g_blocks[world_get(x, y, z)].flags & BF_SOLID)) continue;
    int wide = fx_min(pl.x + BODY_HALF, (x + 1) << FIX_SHIFT) - fx_max(pl.x - BODY_HALF, x << FIX_SHIFT);
    int deep = fx_min(pl.z + BODY_HALF, (z + 1) << FIX_SHIFT) - fx_max(pl.z - BODY_HALF, z << FIX_SHIFT);
    int on = (wide >> 8) * (deep >> 8);
    if (on <= most) continue;
    most = on;
    pl.aim_x = x;
    pl.aim_y = y;
    pl.aim_z = z;
  }
  if (most < 0) return;
  /* In front of it. When there is one already and one looks aslant, then beside it: so a
   * bridge can go aslant, too. */
  int along_x = fx_abs(look_x) > fx_abs(look_z);
  int to_x = look_x < 0 ? 1 : 0;
  int to_z = look_z < 0 ? 3 : 2;
  int d = along_x ? to_x : to_z;
  if (world_get(pl.aim_x + dir_x[d], y, pl.aim_z + dir_z[d]) != BLOCK_AIR){
    if (fx_min(fx_abs(look_x), fx_abs(look_z)) * 3 < fx_max(fx_abs(look_x), fx_abs(look_z))) return;
    d = along_x ? to_z : to_x;
    if (world_get(pl.aim_x + dir_x[d], y, pl.aim_z + dir_z[d]) != BLOCK_AIR) return;
  }
  pl.edge = 1;
  pl.aim_face = d;
}

/* Compute the player's look vector and cast against world blocks and physics bodies to set pl.aim and edge-placement targets. */
void player_aim(void){
  int cos_pitch = fx_cos(pl.pitch >> 4);
  look_x = fx_mul(fx_cos(pl.yaw >> 4), cos_pitch);
  look_z = fx_mul(fx_sin(pl.yaw >> 4), cos_pitch);
  look_y = fx_sin(pl.pitch >> 4);
  pl.aim = 0;
  pl.edge = 0;
  pl.aim_body = -1;
  int hit = ray_cast(pl.x, pl.y + pl.eye, pl.z, look_x, look_y, look_z, REACH, 0);
  int body = body_ray(pl.x, pl.y + pl.eye, pl.z, look_x, look_y, look_z, hit ? ray_dist : REACH << FIX_SHIFT);
  if (body >= 0){
    pl.aim = dig_time[g_blocks[BODY_AT(&bodies[body], body_ray_x, body_ray_y, body_ray_z)].dig * 4 + st.pick] ? 1 : 2;
    pl.aim_body = body;
    pl.aim_x = body_ray_x;
    pl.aim_y = body_ray_y;
    pl.aim_z = body_ray_z;
    pl.aim_face = body_ray_face;
    pl.aim_near = body_ray_dist;
    return;
  }
  if (!hit){
    aim_at_edge();
    return;
  }
  int type = world_get(ray_x, ray_y, ray_z);
  pl.aim = (st.free && ray_y > 0) || dig_time[g_blocks[type].dig * 4 + st.pick] ? 1 : 2;
  pl.aim_x = ray_x;
  pl.aim_y = ray_y;
  pl.aim_z = ray_z;
  pl.aim_face = ray_face;
  pl.aim_near = ray_dist;
}

/* ---- what is shut ----
 *
 * An old seal is a door that opens for no pick but the last, or by itself. Struck or asked, the
 * whole of it answers: from where it was touched light runs over all its blocks, and it rings.
 * Whoever carries the last pick sees the seals glitter that are near. */
#define SEAL_MOST 40                 /* blocks */
#define SEAL_PACE 7                  /* ticks from one block to the next */
#define SEAL_LIGHT 0xAEF
#define LAST_PICK 3
static void seal_answers(int x, int y, int z, int face){
  static int seal[SEAL_MOST];
  int count = 1;
  if ((unsigned)(g_ticks - seal_told) < SEAL_AGAIN) return;
  seal_told = g_ticks;
  seal[0] = x | z << 8 | y << 16;
  int out_x = FIX_HALF + dir_x[face] * 36000;
  int out_y = FIX_HALF + dir_y[face] * 36000;
  int out_z = FIX_HALF + dir_z[face] * 36000;
  for (int i = 0; i < count; ++i){
    int cx = seal[i] & 255;
    int cz = (seal[i] >> 8) & 255;
    int cy = seal[i] >> 16;
    int way = fx_abs(cx - x) + fx_abs(cy - y) + fx_abs(cz - z);
    spark_fly((x << FIX_SHIFT) + out_x, (y << FIX_SHIFT) + out_y, (z << FIX_SHIFT) + out_z, (cx << FIX_SHIFT) + out_x, (cy << FIX_SHIFT) + out_y, (cz << FIX_SHIFT) + out_z, SEAL_LIGHT, 12 + way * SEAL_PACE);
    for (int d = 0; d < 6 && count < SEAL_MOST; ++d){
      int nx = cx + dir_x[d];
      int ny = cy + dir_y[d];
      int nz = cz + dir_z[d];
      if (world_get(nx, ny, nz) != BLOCK_OLD_SEAL) continue;
      int next = nx | nz << 8 | ny << 16;
      int known = 0;
      for (int j = 0; j < count && !known; ++j) known = seal[j] == next;
      if (!known) seal[count++] = next;
    }
  }
  sound_at(SFX_BELL_0, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 170);
}

#define GLITTERS 12                  /* places looked at in a tick */
static void seals_glitter(void){
  if (st.pick < LAST_PICK || st.free || g_ticks % 3) return;
  for (int i = 0; i < GLITTERS; ++i){
    int x = (pl.x >> FIX_SHIFT) + fx_random(&g_seed, 19) - 9;
    int y = (pl.y >> FIX_SHIFT) + fx_random(&g_seed, 13) - 5;
    int z = (pl.z >> FIX_SHIFT) + fx_random(&g_seed, 19) - 9;
    if (world_get(x, y, z) != BLOCK_OLD_SEAL) continue;
    int d = fx_random(&g_seed, 6);
    if (world_get(x + dir_x[d], y + dir_y[d], z + dir_z[d]) == BLOCK_AIR)
      spark_trace((x << FIX_SHIFT) + FIX_HALF + dir_x[d] * 36000, (y << FIX_SHIFT) + FIX_HALF + dir_y[d] * 36000, (z << FIX_SHIFT) + FIX_HALF + dir_z[d] * 36000, SEAL_LIGHT, 22);
  }
}

/* The pick goes on, or stops. */
static void digging(struct Input* in){
  if (!(in->held & IN_DIG) || !pl.aim){
    pl.dig = 0;
    if (pl.swing) pl.swing = (pl.swing + 1) % SWING;
    if ((in->held & IN_DIG) && !pl.swing) pl.swing = 1;
    return;
  }
  pl.swing = (pl.swing + 1) % SWING;
  int type = pl.aim_body >= 0 ? BODY_AT(&bodies[pl.aim_body], pl.aim_x, pl.aim_y, pl.aim_z) : world_get(pl.aim_x, pl.aim_y, pl.aim_z);
  int wx = pl.aim_x;                 /* where that is in the world */
  int wy = pl.aim_y;
  int wz = pl.aim_z;
  if (pl.aim_body >= 0){
    body_out(&bodies[pl.aim_body], (pl.aim_x << FIX_SHIFT) + FIX_HALF, (pl.aim_y << FIX_SHIFT) + FIX_HALF, (pl.aim_z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
    wx >>= FIX_SHIFT;
    wy >>= FIX_SHIFT;
    wz >>= FIX_SHIFT;
  }
  int voice = voice_of(type);
  int time = st.free ? (pl.aim_y > 0 || pl.aim_body >= 0 ? 4 : 0) : dig_time[g_blocks[type].dig * 4 + st.pick];
  int crystal = type >= BLOCK_CRYSTAL_GREEN && type <= BLOCK_CRYSTAL_BLACK;
  int guarded = crystal && sun_guards(wx << FIX_SHIFT, wy << FIX_SHIFT, wz << FIX_SHIFT);
  if (pl.swing == 6){
    audio_effect(time ? SFX_DIG_SOFT + voice : SFX_DIG_OLD_STONE, time ? 110 : 60);
    noise(wx << FIX_SHIFT, wy << FIX_SHIFT, wz << FIX_SHIFT, time ? 120 : 200);
    if (!guarded) dust(wx, wy, wz, type, 2);
    if (type == BLOCK_STAR || crystal) sun_ask(wx << FIX_SHIFT, wy << FIX_SHIFT, wz << FIX_SHIFT, STRUCK_REACH);
  }
  if (guarded) time = 0;
  if (time == 0){
    pl.dig = 0;
    if (type == BLOCK_OLD_SEAL && pl.aim_body < 0) seal_answers(wx, wy, wz, pl.aim_face);
    return;
  }
  if (pl.dig_x != pl.aim_x || pl.dig_y != pl.aim_y || pl.dig_z != pl.aim_z) pl.dig = 0;
  pl.dig_x = pl.aim_x;
  pl.dig_y = pl.aim_y;
  pl.dig_z = pl.aim_z;
  pl.dig += DIG_DONE / time + 1;
  if (pl.dig < DIG_DONE) return;
  pl.dig = 0;
  int gives = g_blocks[type].gives;
  if (pl.aim_body >= 0) body_put(pl.aim_body, pl.aim_x, pl.aim_y, pl.aim_z, BLOCK_AIR, -1);
  else {
    set_block(pl.aim_x, pl.aim_y, pl.aim_z, BLOCK_AIR);
    body_check(pl.aim_x, pl.aim_y, pl.aim_z);
  }
  audio_effect(SFX_BREAK_SOFT + voice, 140);
  dust(wx, wy, wz, type, 9);
  if (gives && !st.free) belt_add(gives, 1);
}

/* The earth in a dead stump takes a pod that is put on it or close beside it, and whatever
 * side one has aimed at, out of the earth it grows upwards. Moves the place there; returns
 * the direction in which it is to grow. */
#define SOCKET_FIRST 81              /* the signals that mark where something is missing (thing.c) */
#define SOCKET_LAST 89
static int socket(int* x, int* y, int* z, int dir){
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_SIGNAL || m->p[0] < SOCKET_FIRST || m->p[0] > SOCKET_LAST) continue;
    int mx = m->x >> FIX_SHIFT;
    int my = m->y >> FIX_SHIFT;
    int mz = m->z >> FIX_SHIFT;
    if (fx_abs(*x - mx) > 2 || fx_abs(*y - my) > 1 || fx_abs(*z - mz) > 2 || world_get(mx, my, mz) != BLOCK_AIR || world_get(mx, my - 1, mz) != BLOCK_LOAM) continue;
    *x = mx;
    *y = my;
    *z = mz;
    return DIR_UP;
  }
  return dir;
}

/* Whoever holds a seed sees before planting it which way it is going to shoot: from the place
 * where it would sit small lights run on in that direction. */
#define SHOWN 4                      /* blocks */
void player_draw(struct Frame* f){
  if (!st.count[st.slot] || st.kind[st.slot] != BLOCK_SEED || !pl.aim || pl.aim_body >= 0 || pl.lost) return;
  int x = pl.aim_x + dir_x[pl.aim_face];
  int y = pl.aim_y + dir_y[pl.aim_face];
  int z = pl.aim_z + dir_z[pl.aim_face];
  int dir = socket(&x, &y, &z, pl.aim_face);
  int there = world_get(x, y, z);
  if (there != BLOCK_AIR && !(g_blocks[there].flags & BF_LIQUID)) return;
  int run = (g_ticks & 31) << (FIX_SHIFT - 5);
  for (int k = 0; k < SHOWN && f->spots < SPOTS_MAX; ++k){
    int far = (k << FIX_SHIFT) + run;
    struct Spot* s = &f->spot[f->spots++];
    s->x = (x << FIX_SHIFT) + FIX_HALF + dir_x[dir] * far;
    s->y = (y << FIX_SHIFT) + FIX_HALF + dir_y[dir] * far;
    s->z = (z << FIX_SHIFT) + FIX_HALF + dir_z[dir] * far;
    s->size = (short)(10 - k);
    s->colour = 0x6EB;
    s->glow = (short)(7 - k);
    s->over = 0;
  }
}

/* Jumping and putting one block after another under oneself is the first thing that many
 * try. It gets one out of every pit and up to most ledges; for more there are seeds, springs
 * and what else a world has to offer. Returns 1 for a block that is too many. */
#define TOWER 16
static int tower_x;                  /* the uppermost */
static int tower_y;
static int tower_z;

void player_shift(int dx, int dz){
  pl.x -= dx << FIX_SHIFT;
  pl.z -= dz << FIX_SHIFT;
  pl.dig_x -= dx;
  pl.dig_z -= dz;
  if (pl.aim_body < 0){
    pl.aim_x -= dx;
    pl.aim_z -= dz;
  }
  tower_x -= dx;
  tower_z -= dz;
}

static int tower_grows(int x, int y, int z){
  int high = tower && x == tower_x && z == tower_z && y == tower_y + 1 ? tower + 1 : 1;
  if (high > TOWER) return 1;
  tower = high;
  tower_x = x;
  tower_y = y;
  tower_z = z;
  return 0;
}

/* Put the chosen block before the one that is aimed at. */
static void building(struct Input* in){
  if (pl.wait > 0) pl.wait -= 1;
  if (pl.refused > 0) pl.refused -= 1;
  if (!(in->held & IN_PUT)) return;
  if (pl.wait > 0 && !(in->pressed & IN_PUT)) return;
  int type = st.count[st.slot] ? st.kind[st.slot] : 0;
  if (!type || (!pl.aim && !pl.edge)) return;
  int x = pl.aim_x + dir_x[pl.aim_face];
  int y = pl.aim_y + dir_y[pl.aim_face];
  int z = pl.aim_z + dir_z[pl.aim_face];
  if (pl.aim_body >= 0){
    /* On to a body. Would the block be where the player is? */
    int wx;
    int wy;
    int wz;
    body_out(&bodies[pl.aim_body], (x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
    if (fx_abs(wx - pl.x) < FIX_HALF + BODY_HALF && fx_abs(wz - pl.z) < FIX_HALF + BODY_HALF && wy < pl.y + BODY_HEIGHT && wy + FIX_ONE > pl.y + 200) return;
    if (!body_put(pl.aim_body, x, y, z, type, pl.aim_face)) return;
    if (!st.free){
      st.count[st.slot] -= 1;
      if (st.count[st.slot] == 0) st.kind[st.slot] = 0;
    }
    pl.wait = PUT_PACE;
    audio_effect(SFX_PLACE_SOFT + voice_of(type), 120);
    return;
  }
  int dir = type == BLOCK_SEED ? socket(&x, &y, &z, pl.aim_face) : pl.aim_face;
  int there = world_get(x, y, z);
  if (y >= WORLD_H - 2 || (there != BLOCK_AIR && !(g_blocks[there].flags & BF_LIQUID))) return;
  /* Not into oneself. Under oneself in the air a few get a hold one over the other; the next
   * falls to dust, for all to see, and is back on the belt. */
  int bx = x << FIX_SHIFT;
  int by = y << FIX_SHIFT;
  int bz = z << FIX_SHIFT;
  if (pl.x + BODY_HALF > bx && pl.x - BODY_HALF < bx + FIX_ONE && pl.z + BODY_HALF > bz && pl.z - BODY_HALF < bz + FIX_ONE){
    if (pl.y + BODY_HEIGHT > by && pl.y < by + FIX_ONE){
      if (in->pressed & IN_PUT) pl.refused = 20;
      return;
    }
    if (by < pl.y && !pl.ground && !pl.wet && !pl.climbing && !pl.flying && !st.free && tower_grows(x, y, z)){
      /* The whole pillar trembles, so that one sees that it is that which is too high. */
      pl.refused = 40;
      pl.wait = PUT_PACE;
      dust(x, y, z, type, 16);
      for (int k = 1; k <= TOWER; ++k) dust(x, y - k, z, world_get(x, y - k, z), 5);
      g_quake = fx_max(g_quake, 8);
      audio_effect(SFX_BREAK_OLD_STONE, 130);
      return;
    }
  }
  circuit_look(pl.aim_face);
  if (type == BLOCK_SEED) sim_seed(x, y, z, dir);
  else set_block(x, y, z, there == BLOCK_LAVA && g_blocks[type].dig >= DIG_STONE ? BLOCK_SLAG : type);
  circuit_look(4);
  if (!st.free){
    st.count[st.slot] -= 1;
    if (st.count[st.slot] == 0) st.kind[st.slot] = 0;
  }
  pl.wait = PUT_PACE;
  audio_effect(SFX_PLACE_SOFT + voice_of(type), 120);
  noise(bx, by, bz, 70);
  /* Whoever brings something to a sun that sleeps is told where it is wanted. */
  sun_ask(bx, by, bz, BROUGHT_REACH);
}

/* ---- the lamp ---- */

void player_hurt(int radius, int from_x, int from_z, int strong){
  if (sand_on){
    /* A point for every block that a lamp would have lost. */
    sand_hurt((radius + FIX_ONE - 1) >> FIX_SHIFT, from_x, from_z, strong);
    return;
  }
  if (pl.lost || st.free) return;
  if (strong){
    if (pl.safe) return;
    pl.safe = SAFE;
  }
  pl.lamp = fx_max(pl.lamp - radius, 0);
  pl.hurt = 1;
  if (strong){
    int dx = pl.x - from_x;
    int dz = pl.z - from_z;
    int far = fx_max(fx_near_hypot(dx, dz), 256);
    pl.vx += fx_mul(fx_div(dx, far), strong);
    pl.vz += fx_mul(fx_div(dz, far), strong);
    pl.vy = fx_max(pl.vy, strong >> 1);
    pl.ground = 0;
    audio_moment(MOMENT_HURT, 0);
  }
}

int motes_found(void){
  int n = 0;
  for (int w = 0; w < WORLD_COUNT; ++w) for (unsigned left = st.worlds[w].motes; left; left &= left - 1) n += 1;
  return n;
}

int lamp_full(void){ return (st.gifts & GIFT_WARMTH ? LAMP_WARM : LAMP_FULL) + (motes_found() >> 3) * LAMP_MORE; }

/* It comes back in light and fades under water. */
static void lamp_tick(void){
  int full = lamp_full();
  if (pl.hurt && ++pl.hurt > 40) pl.hurt = 0;
  if (pl.safe > 0) pl.safe -= 1;
  if (pl.burnt > 0) pl.burnt -= 1;
  int bright = light_here(pl.x >> FIX_SHIFT, (pl.y + FIX_ONE) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  if (pl.wet == 2 && !(st.gifts & GIFT_BREATH) && bright < 130){
    pl.lamp -= pl.lamp > FIX_ONE * 3 ? 246 : 110;                      /* 9 blocks of radius in 40 seconds */
  } else if (pl.lamp < full){
    /* In the light in five seconds; with the blanket anywhere in a minute. */
    if (bright >= 70 && !pl.burnt){
      pl.lamp = fx_min(pl.lamp + 2600, full);
      /* One sees where it comes from. */
      int at[3];
      if (g_ticks % 9 == 0 && pl.lamp < full - (full >> 4) && light_nearest(-1, pl.x >> FIX_SHIFT, (pl.y + FIX_ONE) >> FIX_SHIFT, pl.z >> FIX_SHIFT, 11, at))
        spark_fly((at[0] << FIX_SHIFT) + FIX_HALF, (at[1] << FIX_SHIFT) + FIX_HALF, (at[2] << FIX_SHIFT) + FIX_HALF, pl.x + look_x - (look_z >> 2), pl.y + FIX_ONE, pl.z + look_z + (look_x >> 2), 0x8DF, 26);
    }
    else if (st.gifts & GIFT_BLANKET) pl.lamp = fx_min(pl.lamp + 220, full);
  }
  if (pl.lamp < FIX_ONE / 2){
    pl.lamp = 0;
    pl.lost = 1;
    st.deaths += 1;
    audio_moment(MOMENT_LAMP_OUT, 0);
  }
}

/* ---- a tick ---- */

#define SPLASH_PAUSE 100             /* ticks */
static int splashed;                 /* when it has last been heard; the clock may have begun anew since */

/* A seed that something has grown out of stays where it is when it is touched. */
static int has_grown(int x, int y, int z){
  for (int d = 0; d < 6; ++d) if (world_get(x + dir_x[d], y + dir_y[d], z + dir_z[d]) == BLOCK_ROOT) return 1;
  return 0;
}

int player_touches(void){
  if (!pl.aim || pl.aim_body >= 0) return 0;
  int type = world_get(pl.aim_x, pl.aim_y, pl.aim_z);
  /* A hard target can still answer a touch with the first pick. */
  if (type == BLOCK_OLD_SEAL || heart_of(pl.aim_x, pl.aim_y, pl.aim_z)) return 1;
  if (pl.aim != 1) return 0;
  return (type == BLOCK_SEED && !has_grown(pl.aim_x, pl.aim_y, pl.aim_z)) || type == BLOCK_HELM || circuit_touched(pl.aim_x, pl.aim_y, pl.aim_z);
}

int player_move(struct Input* in){
  int eye_block = world_get(pl.x >> FIX_SHIFT, (pl.y + pl.eye) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  int waist = world_get(pl.x >> FIX_SHIFT, (pl.y + 50000) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  int was = pl.wet;
  pl.wet = !(g_blocks[waist].flags & BF_LIQUID) ? 0 : g_blocks[eye_block].flags & BF_LIQUID ? 2 : 1;
  /* Swimming along the surface one is in and out of it all the time: that is heard now
   * and then, a fall from high up always. */
  if (pl.wet && !was && pl.vy < -4000 && (pl.vy < -12000 || (unsigned)(g_ticks - splashed) > SPLASH_PAUSE)){
    sound_at(SFX_DIVE_IN, pl.x, pl.y, pl.z, 160);
    splashed = g_ticks;
  }
  if (was == 2 && pl.wet < 2 && (unsigned)(g_ticks - splashed) > SPLASH_PAUSE){
    audio_effect(SFX_SURFACE, 90);
    splashed = g_ticks;
  }
  pl.yaw = (pl.yaw + in->turn) & 65535;
  pl.pitch = fx_clamp(pl.pitch + in->look, -AIM_MAX, AIM_MAX);
  if (pl.lost){
    /* Darkness; the game puts the player back (game.c). */
    pl.lost += 1;
    pl.vx = 0;
    pl.vz = 0;
    return 0;
  }

  /* At a helm the keys move the ship: for whoever is aboard, also when the deck has just
   * dropped away under their feet. */
  pl.helm = body_helm_near(pl.x, pl.y, pl.z);
  if (pl.helm >= 0 && pl.on_body != pl.helm && (pl.ride_left <= 0 || pl.ride != pl.helm)) pl.helm = -1;
  if (pl.helm < 0) pl.steers = 0;
  else if (in->pressed & IN_USE){
    pl.steers ^= 1;
    in->pressed &= ~IN_USE;                                            /* and for nothing else */
  }
  if (pl.steers){
    int ahead = ((in->held & IN_FORWARD) != 0) - ((in->held & IN_BACK) != 0);
    int aside = ((in->held & IN_RIGHT) != 0) - ((in->held & IN_LEFT) != 0);
    int up = ((in->held & IN_JUMP) != 0) - ((in->held & IN_DOWN) != 0);
    int c = fx_cos(pl.yaw >> 4);
    int s = fx_sin(pl.yaw >> 4);
    body_steer(pl.helm, (c * ahead - s * aside) >> 4, up * 3300, (s * ahead + c * aside) >> 4);
    in->held &= ~(IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT | IN_JUMP | IN_DOWN);
    in->pressed &= ~IN_JUMP;
  }

  /* Flying: F, or Space pressed twice quickly (within 16 ticks). */
  static int last_jump_tick;
  if (st.free && (!sand_on || sand_flies())){
    if (in->pressed & IN_FLY) pl.flying ^= 1;
    else if (in->pressed & IN_JUMP){
      if (g_ticks - last_jump_tick <= 16){
        pl.flying ^= 1;
        last_jump_tick = -100;
      } else {
        last_jump_tick = g_ticks;
      }
    }
  } else {
    pl.flying = 0;
  }

  /* Where the keys want to go, in the player's own frame, then in the world's. */
  int ahead = ((in->held & IN_FORWARD) != 0) - ((in->held & IN_BACK) != 0);
  int aside = ((in->held & IN_RIGHT) != 0) - ((in->held & IN_LEFT) != 0);
  int speed = pl.flying ? (in->held & IN_RUN ? fly_speed() * 2 : fly_speed()) : (in->held & IN_RUN ? RUN : WALK);
  if (pl.wet && !pl.flying) speed = st.gifts & GIFT_BREATH ? SWIM_FAST : SWIM;
  /* With the key for "down" one treads carefully, and does not walk off an edge. */
  int careful = pl.ground && !pl.wet && !pl.flying && !pl.climbing && (in->held & IN_DOWN);
  if (careful) speed = WALK / 2;
  int c = fx_cos(pl.yaw >> 4);
  int s = fx_sin(pl.yaw >> 4);
  if (ahead && aside) speed = speed * 181 >> 8;
  int wish_x = fx_mul(c * ahead - s * aside, speed);
  int wish_z = fx_mul(s * ahead + c * aside, speed);
  /* A rope that hangs free holds whoever walks into it: one does not sail through. */
  int rope = world_get(pl.x >> FIX_SHIFT, (pl.y + FIX_ONE) >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  if (ahead > 0 && !pl.wet && !pl.flying && !(in->held & IN_JUMP) && (g_blocks[rope].flags & BF_CLIMB) && !(g_blocks[rope].flags & BF_SOLID)){
    wish_x >>= 2;
    wish_z >>= 2;
    pl.vx -= pl.vx >> 3;
    pl.vz -= pl.vz >> 3;
  }
  int grip = pl.ground || pl.wet || pl.flying ? 3 : 5;                 /* in the air one turns less quickly */
  pl.vx += (wish_x - pl.vx) >> grip;
  pl.vz += (wish_z - pl.vz) >> grip;
  if (!ahead && !aside && (pl.ground || pl.flying) && fx_abs(pl.vx) + fx_abs(pl.vz) < 200){
    pl.vx = 0;
    pl.vz = 0;
  }

  /* What one holds on to is before one, or where one pushes. In the air one holds on
   * without any key, and stays there. */
  int grip_x = ahead || aside ? wish_x : c;
  int grip_z = ahead || aside ? wish_z : s;
  int least = ahead || aside ? 0 : 22000;
  if (pl.climbing && ahead > 0) pl.perch = PERCH;
  else if (pl.perch) pl.perch = (ahead > 0 || !pl.ground) && !(in->pressed & IN_JUMP) ? pl.perch - 1 : 0;
  /* So it is for whoever treads softly or comes down on something narrow with that key held,
   * and until they have come to rest after they have let it go. */
  if ((in->held & IN_DOWN) && !pl.wet && !pl.flying && !pl.climbing) pl.soft = SOFT_TIME;
  else if (pl.soft) pl.soft = in->pressed & IN_JUMP ? 0 : pl.soft - 1;
  /* Whoever hangs there without a key may look round. */
  int hangs = pl.climbing && !ahead && !aside && climbs_at(pl.x, pl.z, BODY_HALF + GRIP);
  if (hangs){
    /* And whoever has let go of the keys, but not of the rope, stops there. */
    pl.vx /= 2;
    pl.vz /= 2;
  }
  /* Whoever falls past something and wants on to it gets a hold a hand's breadth sooner. */
  int half = !pl.ground && !pl.climbing && ahead > 0 && pl.vy < 0 ? BODY_HALF + CATCH : BODY_HALF;
  int to_x = grip_x > least ? GRIP : grip_x < -least ? -GRIP : 0;
  int to_z = grip_z > least ? GRIP : grip_z < -least ? -GRIP : 0;
  /* On the ground one climbs what one walks towards, not what one brushes against in passing. */
  if (pl.ground && !pl.climbing && fx_abs(grip_x) > 2 * fx_abs(grip_z)) to_z = 0;
  if (pl.ground && !pl.climbing && fx_abs(grip_z) > 2 * fx_abs(grip_x)) to_x = 0;
  pl.climbing = !pl.wet && !pl.flying && (hangs || climbs_at(pl.x + to_x, pl.z + to_z, half)) && (ahead || aside || !pl.ground);
  if (pl.climbing && pl.ground && post_at(pl.x + to_x, pl.z + to_z, half)) pl.climbing = 0;
  /* Nobody climbs over a railing of ropes by walking against it, unless a ladder begins there. */
  if (pl.climbing && pl.ground && (railing(to_x, 0) || railing(0, to_z)) &&
      !climb_row(pl.x + to_x, (pl.y + FIX_ONE) >> FIX_SHIFT, pl.z + to_z, half) &&
      !body_climbed(pl.x + to_x, pl.y + FIX_ONE, pl.z + to_z, half, 1)) pl.climbing = 0;
  /* Is what one holds on to before one's eyes? */
  int before = pl.climbing && climbs_at(pl.x + (c > 22000 ? GRIP : c < -22000 ? -GRIP : 0), pl.z + (s > 22000 ? GRIP : s < -22000 ? -GRIP : 0), BODY_HALF);
  /* Whoever holds on to a ship goes along with it. */
  int held = pl.climbing && !climb_at(pl.x, pl.z, BODY_HALF + GRIP) ? climb_body(pl.x, pl.z, BODY_HALF + GRIP) - 1 : -1;
  if (pl.climbing && ahead > 0 && !aside && !pl.ground){
    int reach = BODY_HALF + GRIP;
    if (fx_abs(wish_x) > fx_abs(wish_z)) pl.vz = cling(pl.vz, pl.z, (pl.x + (wish_x > 0 ? reach : -reach)) >> FIX_SHIFT, 1);
    else pl.vx = cling(pl.vx, pl.x, (pl.z + (wish_z > 0 ? reach : -reach)) >> FIX_SHIFT, 0);
  }
  pl.glide = 0;                                                        /* only the air holds the kite open */
  if (pl.flying){
    int fly_v = in->held & IN_RUN ? fly_speed() * 2 : fly_speed();
    int wish_y = in->held & IN_JUMP ? fly_v : in->held & IN_DOWN ? -fly_v : 0;
    pl.vy += (wish_y - pl.vy) >> 2;
    if (!wish_y && fx_abs(pl.vy) < 200) pl.vy = 0;
    pl.air = 0;
  } else if (pl.wet){
    int up = in->held & IN_JUMP ? speed : in->held & IN_DOWN ? -speed : 0;
    /* Under water one goes where one looks. */
    if (pl.wet == 2 && ahead) up += fx_mul(look_y, speed) * ahead;
    if (pl.wet == 1 && up > 0 && !(g_blocks[world_get(pl.x >> FIX_SHIFT, (pl.y + 80000) >> FIX_SHIFT, pl.z >> FIX_SHIFT)].flags & BF_LIQUID)) up = fx_min(up, 1200);
    if (!up) up = -300;
    if (waist == BLOCK_FALL || eye_block == BLOCK_FALL) up = in->held & (IN_JUMP | IN_FORWARD) ? CLIMB + 1300 : -2200;
    pl.vy += (up - pl.vy) >> 3;
    pl.air = 0;
    if (g_ticks % 34 == 0 && (ahead || aside || up > 600)) audio_effect(SFX_SWIM, 40);
  } else if (pl.climbing && !((in->pressed & IN_JUMP) && (pl.ground || ahead < 0 || !before))){
    /* The key for jumping leads up as well as long as one looks at what one climbs. */
    pl.vy = ahead > 0 || (in->held & IN_JUMP) ? CLIMB : in->held & IN_DOWN ? -CLIMB : 0;
    if (pl.vy > 0 && thing_climbed(pl.x, pl.y, pl.z) == 2) pl.vy = 0;
    pl.air = 0;
  } else {
    if ((in->pressed & IN_JUMP) && (pl.ground || pl.air < 6 || pl.climbing)){
      /* Off what one hangs on, but not off a root that one only stands before. */
      int off = pl.climbing && !pl.ground;
      pl.vy = JUMP;
      pl.ground = 0;
      pl.air = 10;
      if (off){
        /* Away from it: backwards, or where one looks when it is behind one. */
        pl.vx += before ? -fx_mul(c, WALK) : fx_mul(c, RUN);
        pl.vz += before ? -fx_mul(s, WALK) : fx_mul(s, RUN);
      }
      audio_effect(SFX_JUMP, 40);
    }
    /* Whoever lets go early does not jump as high. */
    if (pl.vy > 2600 && !(in->held & IN_JUMP) && pl.air < 60) pl.vy -= 400;
    pl.vy = fx_max(pl.vy - GRAVITY, -FALL_MOST);
    pl.glide = (st.gifts & GIFT_KITE) && (in->held & IN_JUMP) && ((pl.air > 24 && pl.vy < 0) || (sand_on && guard_winds()));
    if (pl.glide) pl.vy = fx_max(pl.vy, -GLIDE_FALL);
  }

  /* Whoever stands on a body goes where it goes, and whoever jumps on it, or falls into a
   * hole of it, keeps its pace in the air. */
  pl.on_body = body_under(pl.x, pl.y, pl.z, BODY_HALF);
  if (pl.on_body >= 0 || held >= 0){
    pl.ride = pl.on_body >= 0 ? pl.on_body : held;
    pl.ride_left = RIDE_AIR;
    if (pl.on_body >= 0 && pl.ground) bodies[pl.ride].deck = pl.y - bodies[pl.ride].y;
  } else if (pl.ride_left > 0){
    pl.ride_left -= 1;
    if (pl.ground || pl.wet || pl.flying || pl.glide || pl.climbing || !body_air(pl.ride, pl.x, pl.y, pl.z, 3 << FIX_SHIFT)) pl.ride_left = 0;
  }
  if (pl.ride_left > 0){
    int x = pl.x;
    int y = pl.y;
    int z = pl.z;
    int yaw = pl.yaw;
    body_carry(pl.ride, &x, &y, &z, &yaw);
    if (held < 0 && (pl.on_body < 0 || pl.vy > 0)) y = pl.y;
    if (body_fits(x, y + 64, z, BODY_HALF, BODY_HEIGHT)){
      pl.x = x;
      pl.y = y;
      pl.z = z;
      pl.yaw = yaw;
    } else if (y > pl.y && body_fits(pl.x, y + 64, pl.z, BODY_HALF, BODY_HEIGHT)) pl.y = y;
  }
  /* Wind of fans, steam, and what is too hot to stand in. */
  int push_x = 0;
  int push_y = 0;
  int push_z = 0;
  circuit_wind(pl.x, pl.y + FIX_ONE, pl.z, &push_x, &push_y, &push_z);
  realm_wind(pl.x, pl.y + FIX_ONE, pl.z, &push_x, &push_y, &push_z);
  pl.vx += push_x;
  pl.vz += push_z;
  /* It carries off whoever jumps into it, and pushes nobody over an edge who only stands there. */
  if ((push_x || push_z) && pl.ground && !ahead && !aside && !pl.soft) pl.soft = 1;
  if (push_y > 0 && pl.vy < 6500) pl.vy += push_y;
  int steam = steam_lift(pl.x, pl.y + 20000, pl.z);
  if (steam){
    pl.vy += (steam - pl.vy) >> 2;
    pl.air = 30;
    pl.ground = 0;
  }
  if (world_get(pl.x >> FIX_SHIFT, (pl.y + 9000) >> FIX_SHIFT, pl.z >> FIX_SHIFT) == BLOCK_LAVA && !pl.hurt && !(sand_on && power(HEART_RED))){
    player_hurt(FIX_ONE * 4, pl.x + pl.vx * 4, pl.z + pl.vz * 4, 11000);
    pl.vy = 9000;
    pl.burnt = BURNT;
  }

  push_out();
  int before_x = pl.x;
  int before_z = pl.z;
  int on_ground = pl.ground;
  /* The second collision sees the result of the first on both compilers. */
  int bump = slide(pl.vx, 0);
  bump |= slide(0, pl.vz);
  if (bump && pl.wet == 1 && (in->held & (IN_FORWARD | IN_JUMP))) pl.vy = fx_max(pl.vy, 5200);                 /* out of the water */
  if (pl.hoist > 0){
    pl.hoist -= 1;
    if (bump && (in->held & (IN_FORWARD | IN_JUMP))) pl.vy = fx_max(pl.vy, 4600);
    else pl.hoist = 0;
  }
  lift(pl.vy);
  /* Down a step of one block without flying off it. */
  if (on_ground && !pl.ground && !pl.wet && pl.on_body < 0 && pl.vy <= 0 && pl.vy > -800){
    int floor = ((pl.y + 1024) & ~FIX_MASK) - FIX_ONE;
    if (body_fits(pl.x, floor, pl.z, BODY_HALF, BODY_HEIGHT) && !body_fits(pl.x, floor - 64, pl.z, BODY_HALF, BODY_HEIGHT)){
      pl.eye += pl.y - floor;
      pl.y = floor;
      pl.ground = 1;
      pl.vy = 0;
    }
  }
  pl.air = pl.ground ? 0 : pl.air + 1;
  if (pl.ground){
    pl.stride += fx_near_hypot(pl.x - before_x, pl.z - before_z);
    if (pl.stride > STEP_WAY){
      pl.stride = 0;
      /* Who treads carefully is not heard. */
      if (!careful){
        step_sound();
        noise(pl.x, pl.y, pl.z, in->held & IN_RUN ? 60 : 30);
      }
    }
  }
  /* The eye follows steps. */
  int off = EYE_HEIGHT - (careful ? CAREFUL_LOW : 0) - pl.eye;
  pl.eye += off > 0 ? fx_min(off, fx_max(off >> 3, 700)) : fx_max(off, fx_min(off >> 3, -700));
  return 1;
}

void player_tick(struct Input* in){
  if (!player_move(in)) return;
  player_aim();
  if (in->slot) st.slot = in->slot - 1;
  if (in->scroll) st.slot = ((st.slot + in->scroll) % BELT + BELT) % BELT;
  if ((in->pressed & IN_DIG) && things_struck()) pl.swing = 1;
  digging(in);
  building(in);
  seals_glitter();
  if (in->pressed & IN_USE){
    if (pl.aim && circuit_toggle(pl.aim_x, pl.aim_y, pl.aim_z)) pl.swing = 1;
    else if (pl.aim && pl.aim_body < 0 && world_get(pl.aim_x, pl.aim_y, pl.aim_z) == BLOCK_HELM){
      body_ask(pl.aim_x, pl.aim_y, pl.aim_z);
      hands_reach = 1;
    }
    else if (pl.aim == 1 && pl.aim_body < 0 && world_get(pl.aim_x, pl.aim_y, pl.aim_z) == BLOCK_SEED && !has_grown(pl.aim_x, pl.aim_y, pl.aim_z)){
      /* A pod one can simply take: nobody thinks of a pick when they see one in a pot. */
      set_block(pl.aim_x, pl.aim_y, pl.aim_z, BLOCK_AIR);
      dust(pl.aim_x, pl.aim_y, pl.aim_z, BLOCK_SEED, 7);
      audio_effect(SFX_BREAK_SOFT, 130);
      if (!st.free) belt_add(BLOCK_SEED, 1);
      hands_reach = 1;
    }
    else if (thing_near){
      hands_reach = 1;
      thing_use(thing_near);
    }
    else if (pl.aim && pl.aim_body < 0 && world_get(pl.aim_x, pl.aim_y, pl.aim_z) == BLOCK_OLD_SEAL) seal_answers(pl.aim_x, pl.aim_y, pl.aim_z, pl.aim_face);
    /* A heart is large, and touched wherever one touches it. */
    else if (pl.aim && pl.aim_body < 0 && heart_of(pl.aim_x, pl.aim_y, pl.aim_z)){
      hands_reach = 1;
      realm_heart();
    } else {
      sun_ask(pl.x, pl.y + FIX_ONE, pl.z, ASKED_REACH);
      world_call();
    }
  }
  lamp_tick();
}
