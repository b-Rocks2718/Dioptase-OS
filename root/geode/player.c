#include "game.h"

/*
 * The player: an upright box that walks, jumps, swims, or flies through the
 * block world, and the ray from its eye that picks the block to dig or
 * build on. Positions are 16.16 blocks; speeds are per tick (1/60 s).
 */

#define WALK_SPEED 4700             /* 4.3 blocks per second */
#define SPRINT_SPEED 6700           /* 6.1 */
#define FLY_SPEED 12000             /* 11 */
#define SWIM_SPEED 2600
#define FLOAT_SPEED 900             /* how fast an idle swimmer rises to the surface */
/* A swimmer rises until the water is this far up the body and no further:
 * three quarters of a block, which leaves the head well out and the feet
 * high enough to step onto a bank level with the water. */
#define FLOAT_LINE 49152
#define GRAVITY 580                 /* 32 blocks per second squared */
#define JUMP_SPEED 9600             /* reaches about 1.25 blocks */
#define FALL_LIMIT 58000            /* under a block per tick, so nothing is skipped */

int block_blocks_player(int type){
  return type != BLOCK_AIR && type != BLOCK_WATER && type != BLOCK_LAVA;
}

/* Whether the player's box with its feet at (x, y, z) overlaps a block that
 * stops it. */
static int blocked(int x, int y, int z){
  int x0 = (x - PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int x1 = (x + PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int z0 = (z - PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int z1 = (z + PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int y0 = y >> FIX_SHIFT;
  int y1 = (y + PLAYER_HEIGHT) >> FIX_SHIFT;
  for (int by = y0; by <= y1; ++by){
    for (int bz = z0; bz <= z1; ++bz){
      for (int bx = x0; bx <= x1; ++bx){
        if (block_blocks_player(world_get(bx, by, bz))) return 1;
      }
    }
  }
  return 0;
}

int player_overlaps(struct Player* p, int x, int y, int z){
  int x0 = (p->x - PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int x1 = (p->x + PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int z0 = (p->z - PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int z1 = (p->z + PLAYER_HALF_WIDTH) >> FIX_SHIFT;
  int y0 = p->y >> FIX_SHIFT;
  int y1 = (p->y + PLAYER_HEIGHT) >> FIX_SHIFT;
  return x >= x0 && x <= x1 && z >= z0 && z <= z1 && y >= y0 && y <= y1;
}

/* v moved a quarter of the way toward `target`. */
static int approach(int v, int target){
  return v + ((target - v) >> 2);
}

void player_tick(struct Player* p, struct Controls* c){
  int sin_yaw = g_sin[p->yaw & ANGLE_MASK] << SIN_TO_FIX;
  int cos_yaw = g_sin[(p->yaw + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX;
  int body = world_get(p->x >> FIX_SHIFT, (p->y + FIX_HALF) >> FIX_SHIFT, p->z >> FIX_SHIFT);
  int eye = world_get(p->x >> FIX_SHIFT, (p->y + EYE_HEIGHT) >> FIX_SHIFT, p->z >> FIX_SHIFT);
  p->in_water = body == BLOCK_WATER || body == BLOCK_LAVA;
  p->eye_in_water = eye == BLOCK_WATER || eye == BLOCK_LAVA;

  /* Horizontal: forward is (cos, sin), right is (-sin, cos). Diagonals are
   * scaled by about 0.7 so they are no faster. */
  int speed = p->flying ? FLY_SPEED : (p->in_water ? SWIM_SPEED : (c->sprint ? SPRINT_SPEED : WALK_SPEED));
  if (c->forward != 0 && c->strafe != 0) speed = (speed * 181) >> 8;
  int want_x = fx_mul(cos_yaw, speed) * c->forward - fx_mul(sin_yaw, speed) * c->strafe;
  int want_z = fx_mul(sin_yaw, speed) * c->forward + fx_mul(cos_yaw, speed) * c->strafe;
  p->vx = approach(p->vx, want_x);
  p->vz = approach(p->vz, want_z);

  /* Vertical. */
  if (p->flying){
    int want_y = c->jump ? FLY_SPEED : (c->sneak ? -FLY_SPEED : 0);
    p->vy = approach(p->vy, want_y);
  } else if (p->in_water){
    /* SHIFT dives. Otherwise the swimmer rises, faster with SPACE, until
     * the water is down to the float line, and stays there: without a place
     * to stop it would bob in and out of the water every few ticks, and left
     * to sink it would end up looking at the inside of the sea. */
    int line = world_get(p->x >> FIX_SHIFT, (p->y + FLOAT_LINE) >> FIX_SHIFT, p->z >> FIX_SHIFT);
    int deep = line == BLOCK_WATER || line == BLOCK_LAVA;
    int want_y = c->sneak ? -SWIM_SPEED : (deep ? (c->jump ? SWIM_SPEED : FLOAT_SPEED) : 0);
    /* The speed of a hop out of the water (below) is not a swimmer's, and is
     * left alone: slowed like one, it would not clear the bank. */
    if (p->vy <= SWIM_SPEED) p->vy = approach(p->vy, want_y);
  } else {
    p->vy -= GRAVITY;
    if (p->vy < -FALL_LIMIT) p->vy = -FALL_LIMIT;
    if (c->jump && p->on_ground) p->vy = JUMP_SPEED;
  }

  /* Move one axis at a time, stopping at whatever is in the way. */
  int was_on_ground = p->on_ground;
  int hit_wall = 0;
  if (!blocked(p->x + p->vx, p->y, p->z)){
    p->x += p->vx;
  } else {
    p->vx = 0;
    hit_wall = 1;
  }
  if (!blocked(p->x, p->y, p->z + p->vz)){
    p->z += p->vz;
  } else {
    p->vz = 0;
    hit_wall = 1;
  }
  p->on_ground = 0;
  if (!blocked(p->x, p->y + p->vy, p->z)){
    p->y += p->vy;
  } else {
    if (p->vy < 0){
      /* Land on top of the block below the feet. */
      p->on_ground = 1;
      int floor = ((p->y + p->vy) >> FIX_SHIFT) + 1;
      if (!blocked(p->x, floor << FIX_SHIFT, p->z)) p->y = floor << FIX_SHIFT;
    }
    p->vy = 0;
  }
  /* Walking into a one-block step hops onto it, and so does swimming into
   * one: a bank level with the water is that much above a swimmer's feet,
   * and nothing else gets a swimmer, who is not on the ground, out of the
   * sea. */
  int can_hop = p->in_water ? p->vy <= SWIM_SPEED : (was_on_ground && p->vy <= 0);
  if (hit_wall && can_hop && !p->flying && (c->forward != 0 || c->strafe != 0) &&
      !blocked(p->x + want_x * 4, p->y + FIX_ONE + 4096, p->z + want_z * 4)){
    p->vy = JUMP_SPEED;
  }
  if (p->y < FIX_ONE) p->y = FIX_ONE;
  if (p->y > FLY_CEILING){
    p->y = FLY_CEILING;
    if (p->vy > 0) p->vy = 0;
  }
}

void player_spawn(struct Player* p, int x, int z){
  int top = COL_TOP(g_cmap[CELL(x, z)]);
  p->x = (x << FIX_SHIFT) + FIX_HALF;
  p->z = (z << FIX_SHIFT) + FIX_HALF;
  p->y = top << FIX_SHIFT;
  p->vx = 0;
  p->vy = 0;
  p->vz = 0;
  p->on_ground = 0;
  p->in_water = 0;
  p->eye_in_water = 0;
}

/* The tilt of the view of a player aiming at `pitch`: the aim's own, as far
 * as the view tilts. */
static int view_pitch(int pitch){
  return pitch > PITCH_MAX ? PITCH_MAX : (pitch < -PITCH_MAX ? -PITCH_MAX : pitch);
}

void player_camera(struct Player* p, struct Camera* cam){
  cam->x = p->x;
  cam->y = p->y + EYE_HEIGHT;
  cam->z = p->z;
  cam->yaw = p->yaw & ANGLE_MASK;
  cam->pitch = view_pitch(p->pitch);
}

int player_aim_row(struct Player* p){
  /* The aim's ray has the camera's heading, so it shows on the line down
   * the view's middle, and it leaves the camera's line of sight by the angle
   * the aim is past the tilt: FOCAL * tan(angle) pixels above or below the
   * view's middle, which is the line between rows VIEW_H / 2 - 1 and
   * VIEW_H / 2. The row is the one that point is in. */
  int past = p->pitch - view_pitch(p->pitch);
  int angle = past < 0 ? -past : past;
  int sine = g_sin[angle];
  int cosine = g_sin[angle + ANGLE_QUARTER];
  if (past < 0) return VIEW_H / 2 + FOCAL * sine / cosine;
  /* Upward the point is that far above the line: round it up to a row. */
  return VIEW_H / 2 - (FOCAL * sine + cosine - 1) / cosine;
}

/* Distance along a ray, in the ray's own parameter (16.16), to its next
 * crossing of a block boundary on one axis: `pos` is the start coordinate,
 * `dir` the direction's component, `inv` the reciprocal of its magnitude. */
static int first_crossing(int pos, int dir, int inv){
  int frac = pos & FIX_MASK;
  return fx_mul(dir < 0 ? frac : FIX_ONE - frac, inv);
}

void player_aim(struct Player* p, struct Target* out){
  /* The aim's ray: the unit vector the yaw and the pitch point along, so its
   * parameter t is distance. It runs through the view's middle until the aim
   * passes the view's tilt, and through the crosshair's row after. */
  int ex = p->x;
  int ey = p->y + EYE_HEIGHT;
  int ez = p->z;
  int level = g_sin[(p->pitch + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX;
  int dx = fx_mul(g_sin[(p->yaw + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX, level);
  int dz = fx_mul(g_sin[p->yaw & ANGLE_MASK] << SIN_TO_FIX, level);
  int dy = g_sin[p->pitch & ANGLE_MASK] << SIN_TO_FIX;
  int ax = dx < 0 ? -dx : dx;
  int ay = dy < 0 ? -dy : dy;
  int az = dz < 0 ? -dz : dz;
  /* A component under 64 (a thousandth of the ray's length) is taken never
   * to cross a boundary on its axis: its reciprocal would not fit. Over the
   * reach that leaves the ray at most 0.005 of a block from where it should
   * be, so it matters only to an aim that close to a block's edge. */
  int inv_x = ax < 64 ? FX_RECIP_MAX : fx_recip(ax);
  int inv_y = ay < 64 ? FX_RECIP_MAX : fx_recip(ay);
  int inv_z = az < 64 ? FX_RECIP_MAX : fx_recip(az);
  int side_x = ax < 64 ? FX_RECIP_MAX : first_crossing(ex, dx, inv_x);
  int side_y = ay < 64 ? FX_RECIP_MAX : first_crossing(ey, dy, inv_y);
  int side_z = az < 64 ? FX_RECIP_MAX : first_crossing(ez, dz, inv_z);
  int bx = ex >> FIX_SHIFT;
  int by = ey >> FIX_SHIFT;
  int bz = ez >> FIX_SHIFT;
  int limit = REACH;
  out->hit = 0;
  out->place_x = bx;
  out->place_y = by;
  out->place_z = bz;
  for (int i = 0; i < 24; ++i){
    int t;
    int px = bx;
    int py = by;
    int pz = bz;
    if (side_x <= side_y && side_x <= side_z){
      t = side_x;
      side_x += inv_x;
      bx += dx < 0 ? -1 : 1;
    } else if (side_y <= side_z){
      t = side_y;
      side_y += inv_y;
      by += dy < 0 ? -1 : 1;
    } else {
      t = side_z;
      side_z += inv_z;
      bz += dz < 0 ? -1 : 1;
    }
    if (t > limit) return;
    if (by < 0) return;
    /* Above the world's top there is only air (world_get): a player up
     * there aims down through it at whatever is within reach below. */
    int type = world_get(bx, by, bz);
    if (type != BLOCK_AIR && type != BLOCK_WATER && type != BLOCK_LAVA){
      if (bx < 0 || bz < 0 || bx >= WORLD_W || bz >= WORLD_W) return;
      out->hit = 1;
      out->x = bx;
      out->y = by;
      out->z = bz;
      out->place_x = px;
      out->place_y = py;
      out->place_z = pz;
      return;
    }
  }
}
