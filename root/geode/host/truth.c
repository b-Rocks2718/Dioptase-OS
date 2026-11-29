/*
 * A ray tracer for checking the renderer's projection. It follows one ray
 * per view pixel through the blocks in floating point, straight from the
 * definition of the camera (../geode.h, "View"), and shares nothing with the
 * column renderer but the world and the sine table: no bands, no fan, no ray
 * table. What it draws is the picture the renderer is meant to make, in the
 * face-identity colors of g_render_face_ids.
 *
 * The same rays say where on the view a direction shows (truth_direction)
 * and what the player's aim should pick there (truth_aim), for checking
 * ../player.c: for these the ray is through any point of the view, and it
 * stops at what the aim stops at.
 */
#include <math.h>

#include "../geode.h"

/* A ray from a camera through a point of its view, followed through the
 * blocks one block boundary at a time. Its parameter is 0 at the eye and
 * grows by 1 for each `dir` traveled. */
struct Ray {
  double dir[3];                    /* x, y, z; not of unit length */
  double forward;                   /* how far forward of the camera, level, `dir` goes */
  int block[3];                     /* the block the ray is in */
  double next[3];                   /* the parameter at the next boundary on each axis */
  double step[3];
  int toward[3];
};

/* Start the ray of `cam` through the point of its view `right` pixels right
 * of the view's middle and `above` pixels above it. */
static void ray_start(struct Ray* ray, struct Camera* cam, double right, double above){
  double sin_yaw = g_sin[cam->yaw & ANGLE_MASK] / 16384.0;
  double cos_yaw = g_sin[(cam->yaw + ANGLE_QUARTER) & ANGLE_MASK] / 16384.0;
  double sin_pitch = g_sin[cam->pitch & ANGLE_MASK] / 16384.0;
  double cos_pitch = g_sin[(cam->pitch + ANGLE_QUARTER) & ANGLE_MASK] / 16384.0;
  ray->forward = FOCAL * cos_pitch - above * sin_pitch;
  ray->dir[0] = cos_yaw * ray->forward - sin_yaw * right;
  ray->dir[1] = FOCAL * sin_pitch + above * cos_pitch;
  ray->dir[2] = sin_yaw * ray->forward + cos_yaw * right;
  double pos[3] = {cam->x / 65536.0, cam->y / 65536.0, cam->z / 65536.0};
  for (int a = 0; a < 3; ++a){
    ray->block[a] = (int)floor(pos[a]);
    ray->toward[a] = ray->dir[a] < 0 ? -1 : 1;
    if (fabs(ray->dir[a]) < 1e-12){
      ray->next[a] = 1e300;
      ray->step[a] = 1e300;
    } else {
      double edge = ray->dir[a] < 0 ? ray->block[a] : ray->block[a] + 1;
      ray->next[a] = (edge - pos[a]) / ray->dir[a];
      ray->step[a] = 1.0 / fabs(ray->dir[a]);
    }
  }
}

/* Take the ray into the next block along it. Returns the axis it crossed a
 * boundary on, and in `t` the parameter where it did. */
static int ray_cross(struct Ray* ray, double* t){
  double* next = ray->next;
  int axis = next[0] <= next[1] && next[0] <= next[2] ? 0 : (next[1] <= next[2] ? 1 : 2);
  *t = next[axis];
  next[axis] += ray->step[axis];
  ray->block[axis] += ray->toward[axis];
  return axis;
}

/* The direction of the ray of `cam` through the point of its view `right`
 * pixels right of the middle and `above` pixels above it: x, y, z, not of
 * unit length. */
void truth_direction(struct Camera* cam, double right, double above, double dir[3]){
  struct Ray ray;
  ray_start(&ray, cam, right, above);
  for (int a = 0; a < 3; ++a) dir[a] = ray.dir[a];
}

/* The block type, besides air, that traced rays pass through: BLOCK_AIR for
 * the ordinary view, BLOCK_WATER to trace what an eye under water sees
 * (render_set_dry). */
int g_truth_clear = BLOCK_AIR;

/* Which block face the ray through view pixel (col, row) of `cam` sees, as
 * its face-identity color; SKY_BIT if it sees none; 0 if the eye is inside a
 * block. */
static unsigned short trace(struct Camera* cam, int col, int row){
  struct Ray ray;
  ray_start(&ray, cam, col + 0.5 - VIEW_W / 2, VIEW_H / 2 - (row + 0.5));
  int* block = ray.block;
  if (block[1] >= 0 && block[1] < WORLD_H &&
      BLOCK_STOPS(VOX(block[0], block[1], block[2]), g_truth_clear)){
    return 0;
  }
  /* The forward distance at which the ray entered the column of blocks it
   * is in: the renderer shows nothing of columns entered past
   * VIEW_DISTANCE. */
  double entered = 0;
  for (;;){
    double t;
    int axis = ray_cross(&ray, &t);
    if (axis != 1) entered = t * ray.forward;
    if (block[0] < 0 || block[2] < 0 || block[0] >= WORLD_W || block[2] >= WORLD_W) return SKY_BIT;
    if (block[1] < 0) return SKY_BIT;
    if (block[1] >= WORLD_H){
      if (ray.toward[1] > 0) return SKY_BIT;
      continue;
    }
    if (entered >= VIEW_DISTANCE / 65536.0) return SKY_BIT;
    if (!BLOCK_STOPS(VOX(block[0], block[1], block[2]), g_truth_clear)) continue;
    int face = axis == 0 ? FACE_SIDE_X : (axis == 2 ? FACE_SIDE_Z : (ray.toward[1] < 0 ? FACE_TOP : FACE_BOTTOM));
    return (unsigned short)render_face_id(CELL(block[0], block[2]), block[1], face);
  }
}

/* What a player at the eye of `cam` picks by aiming through the point of
 * its view `right` pixels right of the middle and `above` pixels above it:
 * the first block along that ray that is not air, water, or lava (the aim
 * passes through those), if it is within `limit` blocks of the eye and
 * inside the world. Returns 0 if there is none. Otherwise 1, with the block
 * in `block`, the block the ray came into it from (where a new block would
 * go) in `from`, and how far along the ray it is in `distance`. */
int truth_aim(struct Camera* cam, double right, double above, double limit, int block[3], int from[3],
              double* distance){
  struct Ray ray;
  ray_start(&ray, cam, right, above);
  double length = sqrt(ray.dir[0] * ray.dir[0] + ray.dir[1] * ray.dir[1] + ray.dir[2] * ray.dir[2]);
  for (;;){
    double t;
    for (int a = 0; a < 3; ++a) from[a] = ray.block[a];
    ray_cross(&ray, &t);
    if (t * length > limit) return 0;
    if (ray.block[0] < 0 || ray.block[2] < 0 || ray.block[0] >= WORLD_W || ray.block[2] >= WORLD_W) return 0;
    if (ray.block[1] < 0) return 0;
    if (ray.block[1] >= WORLD_H) continue;          /* above the world's top: air */
    int type = VOX(ray.block[0], ray.block[1], ray.block[2]);
    if (type == BLOCK_AIR || type == BLOCK_WATER || type == BLOCK_LAVA) continue;
    for (int a = 0; a < 3; ++a) block[a] = ray.block[a];
    *distance = t * length;
    return 1;
  }
}

/* Draw the whole view of `cam` into `out`. */
void truth_render(struct Camera* cam, unsigned short out[VIEW_H][VIEW_W]){
  for (int row = 0; row < VIEW_H; ++row){
    for (int col = 0; col < VIEW_W; ++col) out[row][col] = trace(cam, col, row);
  }
}
