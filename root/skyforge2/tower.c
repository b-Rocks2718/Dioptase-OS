/* THE STRIDER: a six-legged walker with a fortress on its back, whose
 * jointed legs stand on the real ground by fixed-point two-bone reach.
 *
 * Outside a fight it marches its round through the mirror pools and up to
 * the southern canal, leaves real craters under every foot and plows through
 * dams. Bombing it or blocking its way three times begins a fight, and
 * mission 8 begins with one, in three stages:
 *   Stage 1: a trench in its path with water led into it; it sinks up to
 *            the knees, tilts, and exposes its soft hind part. Its knees
 *            can be shot as well.
 *   Stage 2: it steers round dry trenches it can see, so the trench must be
 *            filled with water to hide in the mirror; attacks come quicker.
 *   Stage 3: it leaves its fortress behind and runs west to a half-buried
 *            larger shell; if its mouth has been opened, it moves in and
 *            is at peace. */
#include "tower.h"
#include "mission.h"
#include "race.h"
#include "giant.h"
#include "land_load.h"
#include "figures.h"
#include "figure_format.h"
#include "spark.h"
#include "ribbon.h"
#include "lump.h"
#include "stamp.h"
#include "blast.h"

/* ---- Dimensions and tuning ---- */

#define LEG_COUNT 6
#define LEG_A_U (55 * 16)            /* upper leg length in 1/16 m (55 m) */
#define LEG_B_U (60 * 16)            /* lower leg length in 1/16 m (60 m) */
#define LEG_MIN_U (18 * 16)
#define LEG_MAX_U (113 * 16)         /* just under 115 m so every knee bends cleanly */

#define WALK_SPEED PER_BEAT(1600)    /* 16 m/s cruising stride across the Flats */
#define CHASE_SPEED PER_BEAT(2400)   /* 24 m/s marching during the 90 m/s war fight */
#define FLEE_SPEED PER_BEAT(3600)    /* 36 m/s frightened scuttle west in stage 3 */
#define BODY_CLEAR M(19)             /* base origin above average foot ground */
#define SOFT_CLEAR M(12)             /* lighter clearance without the 110 m cylinder */
#define TRIP_SINK M(14)              /* knee-deep sink when trapped in a water trench */
#define STEP_BEATS 18                /* 0.3 s per walking foot swing */
#define FLEE_STEP_BEATS 12           /* quicker scramble in stage 3 */
#define STEP_LIFT M(22)              /* arc height while a leg steps forward */
#define STRIDE_TRIG M(34)            /* distance behind rest before a foot lifts */
#define STRIDE_LEAD M(24)            /* overshoot ahead of rest when planting */

#define WARN_SMASH_BEATS 48          /* 0.80 s seen and heard before claw slam */
#define WARN_SWEEP_BEATS 48          /* 0.80 s seen and heard before claw sweep */
#define WARN_THROW_BEATS 52          /* 0.87 s scoop and aim before mud throw */
#define TRIP_OPEN_BEATS 480          /* 8.0 s open window while stuck in trench */
#define WAVE_SPEED PER_BEAT(24000)   /* 240 m/s expanding shock-wave ring */
#define WAVE_REACH M(500)
#define WAVE_SAFE_H M(28)            /* climb clearly above the shock-wave wall */
#define BALL_SPEED PER_BEAT(21000)   /* 210 m/s hurled mud clumps */
#define BALL_GRAV PER_BEAT(24)
#define BALLS_MAX 3                  /* primary mud boulder plus two flanking clods */

/* Western half-buried larger cylinder (stays above stages 0..4 tide). */
#define SHELL_X M(2060)
#define SHELL_Y M(2640)
#define SHELL_MOUTH_X M(2104)        /* eastern open mouth sand drift to dig out */
#define SHELL_MOUTH_Y M(2640)

/* Fight and roaming acts. */
#define ACT_PATROL 0
#define ACT_CHASE 1
#define ACT_WARN_SMASH 2
#define ACT_SMASH 3
#define ACT_WARN_SWEEP 4
#define ACT_SWEEP 5
#define ACT_WARN_THROW 6
#define ACT_THROW 7
#define ACT_TRIPPED 8
#define ACT_RECOVER 9
#define ACT_FLEE 10
#define ACT_MOVE_IN 11
#define ACT_SETTLED 12

/* Orthonormal 3D frame in world coordinates (2.14 axes, 16.16 origin). */
struct Basis {
  int x;
  int y;
  int z;
  short ahead[3];
  short right[3];
  short up[3];
};

/* One of the six jointed walking legs. */
struct Leg {
  int fx;                            /* current foot position, 16.16 m */
  int fy;
  int fz;
  int sx;                            /* swing start */
  int sy;
  int sz;
  int tx;                            /* swing target */
  int ty;
  int tz;
  int step;                          /* 0 planted, 1..step_beats swinging */
  int delay;                         /* beats before lift, staggers each tripod */
  int sunk;                          /* 1 if this foot planted in a water trench */
};

/* Tower-wide locomotion, fight, and animation state, reset in tower_open. */
struct Tower {
  int ready;
  int x;                             /* body origin in world, 16.16 m */
  int y;
  int z;
  int yaw;                           /* heading, 65536 to the turn */
  int pitch;                         /* body pitch from slope and recoil */
  int roll;                          /* body roll from slope and walking weight */
  int vx;                            /* horizontal velocity, 16.16 m/beat */
  int vy;
  int act;                           /* ACT_* */
  int abeat;                         /* beats spent in current act */
  int route;                         /* current patrol waypoint index */
  int high_tide;                     /* 1 when sea pushes patrol north along the Wall */
  int blocks;                        /* number of times the player has obstructed its way */
  int block_cool;                    /* beats before another obstruction counts */
  int atk_cool;                      /* beats before next telegraphed attack */
  int atk_seq;                       /* cycles attack selection so patterns stay varied */
  int trip_cool;                     /* beats after recovery before another trip */
  int claw_r_yaw;                    /* right claw local offsets relative to front */
  int claw_r_pitch;
  int claw_r_roll;
  int claw_r_jaw;                    /* lower jaw open amount, 0 shut .. 256 wide */
  int claw_l_yaw;                    /* left claw local offsets */
  int claw_l_pitch;
  int drawn_beat;                    /* guard against drawing twice in one frame */
  int beat_tick;                     /* guard against ticking twice in one beat */
  int soft_mode;                     /* 1 when showing soft hind part (tripped or stage 3) */
  int soft_shift;                    /* forward slip out of cylinder, 16.16 m */
  int shell_left;                    /* 1 when the old tower cylinder stays behind */
  int old_x;                         /* abandoned tower cylinder position and pose */
  int old_y;
  int old_z;
  int old_yaw;
  int old_pitch;
  int old_roll;
  int shell_init_h;                  /* initial average ground height at new cylinder mouth (1/32 m) */
  int shell_dug;                     /* 0..100 progress excavating the new cylinder */
  int settled_in_shell;              /* 1 if it moved peacefully into the cleared western cylinder */
  int wave_on;                       /* expanding shock-wave ring from claw smash */
  int wave_x;
  int wave_y;
  int wave_z;
  int wave_r;
  int wave_hit;                      /* 1 if this wave already hit our plane */
  int sweep_hit;                     /* 1 if this sweep already hit our plane */
  int ball_held;                     /* 1 while scooped mud mass sits in raised claw */
  int aim_x;                         /* locked throw aim captured midway through telegraph */
  int aim_y;
  int aim_z;
  int aim_vx;
  int aim_vy;
  int aim_vz;
  int ball_on[BALLS_MAX];            /* flying mud projectiles */
  int ball_x[BALLS_MAX];
  int ball_y[BALLS_MAX];
  int ball_z[BALLS_MAX];
  int ball_vx[BALLS_MAX];
  int ball_vy[BALLS_MAX];
  int ball_vz[BALLS_MAX];
  int ball_age[BALLS_MAX];
  struct Leg leg[LEG_COUNT];
};

static struct Tower tw;

/* Low-tide patrol: a wide loop across the wet mirrors and up to the southern canal.
 * Stays well west of the eastern creek (x <= 4800) so that corridor remains clear. */
#define LOW_POINTS 8
static short low_route[LOW_POINTS][2] = {
  {3600, 1880},
  {4350, 1940},
  {4800, 2340},
  {4460, 2800},
  {3960, 2790},
  {3520, 2360},
  {2780, 2140},
  {2960, 1780},
};

/* High-tide patrol (stage 3+): along the Wall and upper flats above the rising sea. */
#define HIGH_POINTS 6
static short high_route[HIGH_POINTS][2] = {
  {2600, 2660},
  {3450, 2780},
  {4300, 2840},
  {5000, 2750},
  {4580, 2550},
  {3500, 2550},
};

/* Rest foot offsets in tower model space (ahead, left in metres): L1..L3, R1..R3. */
static short leg_rest[LEG_COUNT][2] = {
  { 46,  72},
  {  8,  78},
  {-36,  72},
  { 46, -72},
  {  8, -78},
  {-36, -72},
};

/* Outward bend hint per leg in tower model space (2.14, ahead and left). */
static short leg_out[LEG_COUNT][2] = {
  { 4915,  15564},
  {    0,  16384},
  {-4915,  15564},
  { 4915, -15564},
  {    0, -16384},
  {-4915, -15564},
};

/* Alternating tripod membership (0 = L1,R2,L3; 1 = R1,L2,R3) and stagger delay. */
static unsigned char leg_tripod[LEG_COUNT] = {0, 1, 0, 1, 0, 1};
static unsigned char leg_stagger[LEG_COUNT] = {0, 0, 4, 2, 2, 4};

/* Socket tags on tower_front / tower_soft matching indices 0..5. */
static unsigned char leg_tag[LEG_COUNT] = {
  TOWER_FRONT_TAG_LEG_L1,
  TOWER_FRONT_TAG_LEG_L2,
  TOWER_FRONT_TAG_LEG_L3,
  TOWER_FRONT_TAG_LEG_R1,
  TOWER_FRONT_TAG_LEG_R2,
  TOWER_FRONT_TAG_LEG_R3,
};

/* ---- Fixed-point 3D frame and two-bone IK math ---- */

/* A frame at a place, from heading, pitch (up) and roll. */
static void basis_ypr(struct Basis* b, int x, int y, int z, int yaw, int pitch, int roll){
  int cy = fx_cos(yaw), sy = fx_sin(yaw);
  int cp = fx_cos(pitch), sp = fx_sin(pitch);
  int cr = fx_cos(roll), sr = fx_sin(roll);
  int r[3], u[3];
  b->x = x;
  b->y = y;
  b->z = z;
  b->ahead[0] = (short)(cy * cp >> 14);
  b->ahead[1] = (short)(sy * cp >> 14);
  b->ahead[2] = (short)sp;
  r[0] = sy;
  r[1] = -cy;
  r[2] = 0;
  u[0] = -(cy * sp >> 14);
  u[1] = -(sy * sp >> 14);
  u[2] = cp;
  for (int i = 0; i < 3; ++i){
    b->right[i] = (short)((r[i] * cr - u[i] * sr) >> 14);
    b->up[i] = (short)((u[i] * cr + r[i] * sr) >> 14);
  }
}

/* A place of the model (ahead, left, up; 16.16 m) in the world. */
static void basis_point(struct Basis* b, int mx, int my, int mz, int* out){
  out[0] = b->x + BYDIR(mx, b->ahead[0]) - BYDIR(my, b->right[0]) + BYDIR(mz, b->up[0]);
  out[1] = b->y + BYDIR(mx, b->ahead[1]) - BYDIR(my, b->right[1]) + BYDIR(mz, b->up[1]);
  out[2] = b->z + BYDIR(mx, b->ahead[2]) - BYDIR(my, b->right[2]) + BYDIR(mz, b->up[2]);
}

/* The same for a direction, 2.14. */
static void basis_dir(struct Basis* b, int dx, int dy, int dz, short* out){
  for (int i = 0; i < 3; ++i)
    out[i] = (short)((b->ahead[i] * dx - b->right[i] * dy + b->up[i] * dz) >> 14);
}

/* A frame at a place in the world, turned against its parent by these angles. */
static void basis_child(struct Basis* parent, int wx, int wy, int wz, int yaw, int pitch, int roll, struct Basis* out){
  struct Basis loc;
  basis_ypr(&loc, 0, 0, 0, yaw, pitch, roll);
  out->x = wx;
  out->y = wy;
  out->z = wz;
  basis_dir(parent, loc.ahead[0], loc.ahead[1], loc.ahead[2], out->ahead);
  basis_dir(parent, loc.right[0], loc.right[1], loc.right[2], out->right);
  basis_dir(parent, loc.up[0], loc.up[1], loc.up[2], out->up);
}

/* Turns a figure as the frame is turned; its place stays. */
static void basis_apply(struct FigureDraw* d, struct Basis* b){
  for (int i = 0; i < 3; ++i){
    d->ahead[i] = b->ahead[i];
    d->right[i] = b->right[i];
    d->up[i] = b->up[i];
  }
}

/* To length one, 2.14; ahead if there is no direction. */
static void norm_dir(int vx, int vy, int vz, short* out){
  int len = (int)fx_isqrt((unsigned)(vx * vx + vy * vy + vz * vz));
  if (len < 1){
    out[0] = DIR_ONE;
    out[1] = 0;
    out[2] = 0;
    return;
  }
  out[0] = (short)(vx * DIR_ONE / len);
  out[1] = (short)(vy * DIR_ONE / len);
  out[2] = (short)(vz * DIR_ONE / len);
}

/* Turns a figure so that it points from a to b; the hint is roughly where its up is. */
static void orient_bone(struct FigureDraw* d, int* a, int* b, short* hint){
  int vx = (b[0] - a[0]) >> 12;
  int vy = (b[1] - a[1]) >> 12;
  int vz = (b[2] - a[2]) >> 12;
  short ahead[3], right[3], up[3];
  norm_dir(vx, vy, vz, ahead);
  int rx = (ahead[1] * hint[2] - ahead[2] * hint[1]) >> 14;
  int ry = (ahead[2] * hint[0] - ahead[0] * hint[2]) >> 14;
  int rz = (ahead[0] * hint[1] - ahead[1] * hint[0]) >> 14;
  if (rx * rx + ry * ry + rz * rz < 64){
    rx = -ahead[1];
    ry = ahead[0];
    rz = 0;
  }
  norm_dir(rx, ry, rz, right);
  up[0] = (short)((right[1] * ahead[2] - right[2] * ahead[1]) >> 14);
  up[1] = (short)((right[2] * ahead[0] - right[0] * ahead[2]) >> 14);
  up[2] = (short)((right[0] * ahead[1] - right[1] * ahead[0]) >> 14);
  for (int i = 0; i < 3; ++i){
    d->ahead[i] = ahead[i];
    d->right[i] = right[i];
    d->up[i] = up[i];
  }
}

/* Two-bone IK in fixed point (1/16 m units): knee bends outwards and up. */
static void solve_leg(int* hip, int* foot, short* out_dir, int* knee, short* bend_out){
  int vx = (foot[0] - hip[0]) >> 12;
  int vy = (foot[1] - hip[1]) >> 12;
  int vz = (foot[2] - hip[2]) >> 12;
  int d2 = vx * vx + vy * vy + vz * vz;
  int d = (int)fx_isqrt((unsigned)d2);
  if (d < LEG_MIN_U){
    vx = out_dir[0] >> 5;
    vy = out_dir[1] >> 5;
    vz = -256;
    d2 = vx * vx + vy * vy + vz * vz;
    d = (int)fx_isqrt((unsigned)d2);
  }
  int clamped = fx_clamp(d, LEG_MIN_U, LEG_MAX_U);
  int ux = vx * DIR_ONE / d;
  int uy = vy * DIR_ONE / d;
  int uz = vz * DIR_ONE / d;
  int bx = out_dir[0] / 3;
  int by = out_dir[1] / 3;
  int bz = DIR_ONE;
  int dot = (bx * ux + by * uy + bz * uz) >> 14;
  int px = bx - (dot * ux >> 14);
  int py = by - (dot * uy >> 14);
  int pz = bz - (dot * uz >> 14);
  short p[3];
  norm_dir(px, py, pz, p);
  int a = (clamped * clamped + LEG_A_U * LEG_A_U - LEG_B_U * LEG_B_U) / (2 * clamped);
  int h2 = LEG_A_U * LEG_A_U - a * a;
  int h = h2 > 0 ? (int)fx_isqrt((unsigned)h2) : 0;
  knee[0] = hip[0] + (((a * ux + h * p[0]) >> 14) << 12);
  knee[1] = hip[1] + (((a * uy + h * p[1]) >> 14) << 12);
  knee[2] = hip[2] + (((a * uz + h * p[2]) >> 14) << 12);
  bend_out[0] = p[0];
  bend_out[1] = p[1];
  bend_out[2] = p[2];
}

/* ---- Strider frames and world positions ---- */

static void tower_bases(struct Basis* body, struct Basis* front){
  basis_ypr(body, tw.x, tw.y, tw.z, tw.yaw, tw.pitch, tw.roll);
  if (tw.shell_left){
    basis_ypr(front, tw.x, tw.y, tw.z, tw.yaw, tw.pitch, tw.roll);
    return;
  }
  int at[3], dir[3], pos[3];
  figure_spot(FIG_TOWER, 0, TOWER_TAG_FRONT, at, dir);
  basis_point(body, FROM_UNITS(at[0]) + tw.soft_shift, FROM_UNITS(at[1]), FROM_UNITS(at[2]), pos);
  *front = *body;
  front->x = pos[0];
  front->y = pos[1];
  front->z = pos[2];
}

/* World position of the huge right claw tip (for sparks, smash impact, and throws). */
static void claw_r_tip_world(int* out){
  struct Basis body, front, clawb;
  int at[3], dir[3], pos[3];
  tower_bases(&body, &front);
  int fig = tw.soft_mode || tw.shell_left ? FIG_TOWER_SOFT : FIG_TOWER_FRONT;
  figure_spot(fig, 0, TOWER_FRONT_TAG_CLAW_R, at, dir);
  basis_point(&front, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), pos);
  basis_child(&front, pos[0], pos[1], pos[2], tw.claw_r_yaw, tw.claw_r_pitch, tw.claw_r_roll, &clawb);
  figure_spot(FIG_TOWER_CLAW_R, 0, TOWER_CLAW_R_TAG_TIP, at, dir);
  basis_point(&clawb, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), out);
}

/* World position of the soft rose hind part (exposed between tilted tower and ground). */
void tower_soft_where(int* x, int* y, int* z){
  struct Basis body, front;
  int pos[3];
  tower_bases(&body, &front);
  basis_point(&front, -M(20), -M(6), M(9), pos);
  if (x) *x = pos[0];
  if (y) *y = pos[1];
  if (z) *z = pos[2];
}

/* World position of a front leg knee joint (side 0 = L1, 1 = R1), shootable in Stage 1. */
void tower_leg_joint_where(int side, int* x, int* y, int* z){
  struct Basis body, front;
  int at[3], dir[3], hip[3], foot[3], knee[3];
  short out_dir[3], bend[3];
  int k = side ? 3 : 0;
  tower_bases(&body, &front);
  int fig = tw.soft_mode || tw.shell_left ? FIG_TOWER_SOFT : FIG_TOWER_FRONT;
  figure_spot(fig, 0, leg_tag[k], at, dir);
  basis_point(&front, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), hip);
  foot[0] = tw.leg[k].fx;
  foot[1] = tw.leg[k].fy;
  foot[2] = tw.leg[k].fz;
  basis_dir(&body, leg_out[k][0], leg_out[k][1], 0, out_dir);
  solve_leg(hip, foot, out_dir, knee, bend);
  if (x) *x = knee[0];
  if (y) *y = knee[1];
  if (z) *z = knee[2];
}

/* World position of the giant right claw's shoulder joint (vulnerable during Stage 2 attacks). */
void tower_claw_joint_where(int* x, int* y, int* z){
  struct Basis body, front;
  int at[3], dir[3], pos[3];
  tower_bases(&body, &front);
  int fig = tw.soft_mode || tw.shell_left ? FIG_TOWER_SOFT : FIG_TOWER_FRONT;
  figure_spot(fig, 0, TOWER_FRONT_TAG_CLAW_R, at, dir);
  basis_point(&front, FROM_UNITS(at[0]) + M(12), FROM_UNITS(at[1]) - M(4), FROM_UNITS(at[2]) + M(4), pos);
  if (x) *x = pos[0];
  if (y) *y = pos[1];
  if (z) *z = pos[2];
}

int tower_guarded;

/* The cannons stand where the lamps of its wall are, a little out from it. */
void tower_gun_where(int i, int* out){
  struct Basis body;
  int at[3], dir[3];
  basis_ypr(&body, tw.x, tw.y, tw.z, tw.yaw, tw.pitch, tw.roll);
  figure_spot(FIG_TOWER, 0, TOWER_TAG_LAMP_1 + i, at, dir);
  int x = FROM_UNITS(at[0]), y = FROM_UNITS(at[1]);
  basis_point(&body, x + x / 6, y + y / 6, FROM_UNITS(at[2]), out);
}

/* The roof of the cylinder, also of the one that has been left behind. */
static void tower_top_world(int* out){
  struct Basis body;
  if (tw.shell_left)
    basis_ypr(&body, tw.old_x, tw.old_y, tw.old_z, tw.old_yaw, tw.old_pitch, tw.old_roll);
  else
    basis_ypr(&body, tw.x, tw.y, tw.z, tw.yaw, tw.pitch, tw.roll);
  int at[3], dir[3];
  figure_spot(FIG_TOWER, 0, TOWER_TAG_TOP, at, dir);
  basis_point(&body, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), out);
}

/* Where a foot would stand at rest, `lead` ahead of that, on the ground. */
static void ideal_foot(int k, int lead, int* out){
  int cy = fx_cos(tw.yaw), sy = fx_sin(tw.yaw);
  int scale = tw.shell_left ? 3 : 4; /* tighter stance when running without the tower */
  int mx = M(leg_rest[k][0]) * scale / 4 + lead;
  int my = M(leg_rest[k][1]) * scale / 4;
  out[0] = tw.x + BYDIR(mx, cy) - BYDIR(my, sy);
  out[1] = tw.y + BYDIR(mx, sy) + BYDIR(my, cy);
  out[2] = land_ground(out[0], out[1]);
}

/* ---- Trench detection, water hiding, and new-shell excavation ---- */

/* Classify a ground point (16.16 m):
 *   0 = ordinary flat or shallow ground
 *   1 = dry cut trench (depressed >= 2.2 m below opposing banks, little water)
 *   2 = water-filled trench (depressed >= 2.0 m with >= 1.25 m of standing/flowing water) */
static int trench_kind(int x, int y){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT;
  int at = land_at(cx, cy);
  int g = g_ground[at];
  int w = g_water[at];
  /* Compare against opposing banks 24 m and 36 m away along E-W, N-S, and both diagonals. */
  int drop = 0;
  static signed char dirs[4][2] = {{6, 0}, {0, 6}, {5, 5}, {5, -5}};
  for (int d = 0; d < 4; ++d){
    for (int sc = 1; sc <= 2; ++sc){
      int dx = dirs[d][0] * (sc == 1 ? 1 : 3) / (sc == 1 ? 1 : 2);
      int dy = dirs[d][1] * (sc == 1 ? 1 : 3) / (sc == 1 ? 1 : 2);
      int a = g_ground[land_at(cx - dx, cy - dy)];
      int b = g_ground[land_at(cx + dx, cy + dy)];
      int bank = a < b ? a : b;      /* both sides must rise above the bed */
      if (bank - g > drop) drop = bank - g;
    }
  }
  if (drop < 44) return 0;           /* less than 1.38 m below banks: not a trench */
  if (w >= 20) return 2;             /* >= 0.62 m water in a real trough: traps the Strider */
  return drop >= 56 ? 1 : 0;         /* dry trench (>= 1.75 m deep): visible in stage 2 */
}

/* Measure average height (1/32 m) of cuttable sand directly choking the western cylinder mouth. */
static int shell_mouth_height(void){
  int cx = SHELL_MOUTH_X >> CELL_SHIFT, cy = SHELL_MOUTH_Y >> CELL_SHIFT;
  int sum = 0, n = 0;
  for (int j = -3; j <= 3; ++j) for (int i = -3; i <= 3; ++i){
    if (i * i + j * j > 10) continue;
    int at = land_at(cx + i, cy + j);
    if (!(g_covers[g_cover[at]].ways & CUTS)) continue;
    sum += g_ground[at];
    ++n;
  }
  return n ? sum / n : 0;
}

/* Update excavation progress for the half-buried western cylinder; 1 when dug clear.
 * Checks both relative cut depth and absolute mouth height (plateau is 235 m, drift tops 246 m)
 * so progress survives a mission checkpoint respawn when the land is already half-dug. */
static int shell_cleared(void){
  int now = shell_mouth_height();
  int lowered = tw.shell_init_h - now;
  int target_h = HEIGHT(241);
  int abs_prog = now <= target_h ? 100 : fx_clamp((HEIGHT(246) - now) * 100 / (HEIGHT(246) - target_h), 0, 100);
  int rel_prog = fx_clamp(lowered * 100 / 64, 0, 100);
  tw.shell_dug = fx_max(abs_prog, rel_prog);
  return lowered >= 64 || now <= target_h;
}

/* ---- Terrain interaction: footprints and breaking through dams ---- */

static void foot_stamp(int x, int y){
  int cover = land_cover(x, y);
  int at = land_at(x >> CELL_SHIFT, y >> CELL_SHIFT);
  int wet = g_water[at] > 32;
  if (!tw.shell_left && (g_covers[cover].ways & CUTS)) forge_bowl(x, y, 8, 3);
  int z = land_surface(x, y);
  if (wet) spark_burst(x, y, z + CM(50), PER_BEAT(1400), 14, 42, 130, 0xFFE, SPARK_SPRAY);
  else spark_burst(x, y, z + M(1), PER_BEAT(1100), 10, 48, 420, 0x8AC, SPARK_PUFF);
  int far = us_far(x, y);
  if (far < 650){
    audio_effect(SFX_GIANT_STEP, (tw.shell_left ? 140 : 220) - far / 4);
    if (far < 240 && !tw.shell_left) me.shake = fx_max(me.shake, (240 - far) / 4);
  }
}

/* Plow through dams directly ahead; returns 1 if a tall dam was smashed. */
static int plow_ahead(void){
  int ax = tw.x + BYDIR(M(44), fx_cos(tw.yaw));
  int ay = tw.y + BYDIR(M(44), fx_sin(tw.yaw));
  int base_h = FIX_TO_HEIGHT(tw.z - BODY_CLEAR);
  int cx = ax >> CELL_SHIFT, cy = ay >> CELL_SHIFT;
  int cut_cells = 0, tall = 0;
  for (int j = -8; j <= 8; ++j) for (int i = -8; i <= 8; ++i){
    if (i * i + j * j > 64) continue;
    int gx = cx + i, gy = cy + j;
    if ((unsigned)gx > LAND_LAST || (unsigned)gy > LAND_LAST) continue;
    int at = LAND_AT(gx, gy);
    if (!(g_covers[g_cover[at]].ways & CUTS)) continue;
    int cap = base_h + HEIGHT(3) + (i * i + j * j) * 2;
    if (g_ground[at] > cap + HEIGHT(4)){
      if (g_ground[at] > base_h + HEIGHT(10)) ++tall;
      g_ground[at] = (unsigned short)(g_ground[at] - fx_min(g_ground[at] - cap, HEIGHT(4)));
      g_cover[at] = COVER_DAMP;
      stamp_gone(at);
      ++cut_cells;
    }
  }
  if (!cut_cells) return 0;
  int x0 = fx_clamp(cx - 9, 0, LAND_LAST), y0 = fx_clamp(cy - 9, 0, LAND_LAST);
  int x1 = fx_clamp(cx + 9, 0, LAND_LAST), y1 = fx_clamp(cy + 9, 0, LAND_LAST);
  land_changed(x0, y0, x1, y1);
  sand_wake(x0, y0, x1, y1);
  water_wake(x0, y0, x1, y1);
  int z = land_surface(ax, ay);
  spark_burst(ax, ay, z + M(4), PER_BEAT(1600), 12, 65, 1100, 0x9BD, SPARK_PUFF);
  int far = us_far(ax, ay);
  if (far < 700) audio_effect(tall > 6 ? SFX_WALL_BREAK : SFX_GIANT_SCRAPE, 210 - far / 4);
  return tall > 6;
}

/* ---- Leg tripod gait update ---- */

static void legs_reset(void){
  for (int k = 0; k < LEG_COUNT; ++k){
    int p[3];
    ideal_foot(k, 0, p);
    tw.leg[k].fx = tw.leg[k].sx = tw.leg[k].tx = p[0];
    tw.leg[k].fy = tw.leg[k].sy = tw.leg[k].ty = p[1];
    tw.leg[k].fz = tw.leg[k].sz = tw.leg[k].tz = p[2];
    tw.leg[k].step = 0;
    tw.leg[k].delay = 0;
    tw.leg[k].sunk = 0;
  }
}

/* Whether a foot of these three is in the air or about to be. */
static int tripod_busy(int group){
  for (int k = 0; k < LEG_COUNT; ++k)
    if (leg_tripod[k] == group && (tw.leg[k].step || tw.leg[k].delay)) return 1;
  return 0;
}

/* Lifts and plants the feet, three at a time, and lets the body follow them: its height is their mean, pitch and roll
 * their differences. */
static void legs_beat(int step_beats, int lead_m, int extra_z, int extra_pitch, int extra_roll){
  int avg_z = 0, front_z = 0, rear_z = 0, left_z = 0, right_z = 0;
  int sway = 0;
  for (int k = 0; k < LEG_COUNT; ++k){
    struct Leg* l = &tw.leg[k];
    int ideal[3];
    ideal_foot(k, 0, ideal);
    if (l->delay){
      --l->delay;
      if (!l->delay){
        int goal[3];
        ideal_foot(k, lead_m, goal);
        l->sx = l->fx;
        l->sy = l->fy;
        l->sz = l->fz;
        l->tx = goal[0];
        l->ty = goal[1];
        l->tz = land_ground(goal[0], goal[1]);
        l->step = 1;
      }
    } else if (l->step){
      ++l->step;
      int t = fx_min(l->step * 256 / step_beats, 256);
      int u = t * t * (768 - 2 * t) >> 16;
      int arc = t * (256 - t) >> 6;
      l->fx = l->sx + ((l->tx - l->sx) >> 8) * u;
      l->fy = l->sy + ((l->ty - l->sy) >> 8) * u;
      int base = l->sz + ((l->tz - l->sz) >> 8) * u;
      int floor = land_ground(l->fx, l->fy);
      l->fz = fx_max(base + ((STEP_LIFT >> 8) * arc), floor);
      if (l->step >= step_beats){
        l->step = 0;
        l->fx = l->tx;
        l->fy = l->ty;
        l->fz = land_ground(l->tx, l->ty);
        l->sunk = trench_kind(l->fx, l->fy) == 2;
        foot_stamp(l->fx, l->fy);
      }
    } else {
      l->fz = land_ground(l->fx, l->fy);
      l->sunk = trench_kind(l->fx, l->fy) == 2;
      int drift = fx_hypot(l->fx - ideal[0], l->fy - ideal[1]);
      if (drift > STRIDE_TRIG && !tripod_busy(leg_tripod[k] ^ 1))
        l->delay = 1 + leg_stagger[k];
    }
    int gz = land_ground(l->fx, l->fy);
    avg_z += gz / LEG_COUNT;
    if (k == 0 || k == 3) front_z += gz / 2;
    if (k == 2 || k == 5) rear_z += gz / 2;
    if (k < 3) left_z += gz / 3;
    else right_z += gz / 3;
    if (l->step) sway += k < 3 ? 1 : -1;
  }
  int bob = fx_sin(g_ticks * (tw.shell_left ? 4200 : 2600)) * 6;
  int clear = tw.shell_left ? SOFT_CLEAR : BODY_CLEAR;
  int goal_z = avg_z + clear + extra_z + bob;
  tw.z += (goal_z - tw.z) >> 3;
  int goal_pitch = fx_clamp((front_z - rear_z) / 1400 + extra_pitch, -DEGREES(30), DEGREES(32));
  int goal_roll = fx_clamp((left_z - right_z) / 1800 + sway * DEGREES(2) + extra_roll, -DEGREES(26), DEGREES(26));
  tw.pitch += (goal_pitch - tw.pitch) >> 3;
  tw.roll += (goal_roll - tw.roll) >> 3;
}

/* ---- Fight helpers: hazards (shock wave ring, hurled mud ball) and acts ---- */

static void set_act(int act){
  tw.act = act;
  tw.abeat = 0;
  if (g_giant.who == GIANT_TOWER) giant_act(act);
}

/* Update the respawn door to a safe perch overlooking the Strider's current position. */
static void update_door(void){
  int dx = tw.x + BYDIR(M(260), fx_cos(tw.yaw + ANGLE_QUARTER));
  int dy = tw.y + BYDIR(M(260), fx_sin(tw.yaw + ANGLE_QUARTER));
  dx = fx_clamp(dx, M(400), M(7600));
  dy = fx_clamp(dy, M(1400), M(2900));
  g_giant.door[0] = dx;
  g_giant.door[1] = dy;
  g_giant.door[2] = M(75);
  g_giant.door[3] = fx_atan2(tw.y - dy, tw.x - dx);
}

/* True if a bank between (x0, y0) and (x1, y1) shields our plane from a ground wave. */
static int wall_between(int x0, int y0, int x1, int y1){
  int z0 = land_ground(x0, y0);
  int z1 = land_ground(x1, y1);
  int ref = z0 > z1 ? z0 : z1;
  for (int k = 1; k <= 3; ++k){
    int mx = x0 + ((x1 - x0) >> 2) * k;
    int my = y0 + ((y1 - y0) >> 2) * k;
    if (land_ground(mx, my) > ref + M(6)) return 1;
  }
  return 0;
}

/* What its blows leave behind: the ring that runs over the ground, and flying mud. */
static void hazards_beat(void){
  /* Expanding ring of shock waves from a Great Claw Smash. */
  if (tw.wave_on){
    tw.wave_r += WAVE_SPEED;
    if (tw.wave_r > WAVE_REACH) tw.wave_on = 0;
    else {
      if (g_ticks % 2 == 0){
        for (int k = 0; k < 6; ++k){
          int ang = (g_ticks * 2900 + k * 10922) & ANGLE_MASK;
          int px = tw.wave_x + BYDIR(tw.wave_r, fx_cos(ang));
          int py = tw.wave_y + BYDIR(tw.wave_r, fx_sin(ang));
          int pz = land_surface(px, py) + M(4);
          spark_new(px, py, pz, BYDIR(PER_BEAT(900), fx_cos(ang)), BYDIR(PER_BEAT(900), fx_sin(ang)),
                    PER_BEAT(500), 28, 700, 0x9CE, SPARK_PUFF);
        }
      }
      if (!tw.wave_hit && !me.falling){
        int d = fx_hypot(me.bird.x - tw.wave_x, me.bird.y - tw.wave_y);
        if (fx_abs(d - tw.wave_r) < M(16) && me.bird.above <= WAVE_SAFE_H &&
            !wall_between(tw.wave_x, tw.wave_y, me.bird.x, me.bird.y)){
          if (me_hurt(tw.wave_x, tw.wave_y, tw.wave_z)) tw.wave_hit = 1;
        }
      }
    }
  }
  /* Hurled mud clumps flying along ballistic arcs. */
  for (int i = 0; i < BALLS_MAX; ++i){
    if (!tw.ball_on[i]) continue;
    ++tw.ball_age[i];
    tw.ball_vz[i] -= BALL_GRAV;
    tw.ball_x[i] += tw.ball_vx[i];
    tw.ball_y[i] += tw.ball_vy[i];
    tw.ball_z[i] += tw.ball_vz[i];
    if (tw.ball_age[i] % 2 == 0)
      spark_new(tw.ball_x[i], tw.ball_y[i], tw.ball_z[i], spark_about(5000), spark_about(5000), 2000, 28, 650, 0x69B, SPARK_PUFF);
    if (!me.falling && us_near(tw.ball_x[i], tw.ball_y[i], tw.ball_z[i]) < 26){
      me_hurt(tw.ball_x[i], tw.ball_y[i], tw.ball_z[i]);
      spark_burst(tw.ball_x[i], tw.ball_y[i], tw.ball_z[i], PER_BEAT(2400), 24, 50, 120, 0x8BD, SPARK_SPRAY);
      audio_effect(SFX_DROP_WATER, 220);
      tw.ball_on[i] = 0;
    } else if (tw.ball_z[i] <= land_surface(tw.ball_x[i], tw.ball_y[i]) || tw.ball_age[i] > 240){
      int z = land_surface(tw.ball_x[i], tw.ball_y[i]);
      if (i == 0 && !tw.shell_left) forge_lump(tw.ball_x[i], tw.ball_y[i], 6000, BALL_SPEED);
      spark_burst(tw.ball_x[i], tw.ball_y[i], z + M(2), PER_BEAT(2000), 18, 50, 130, 0x9CE, SPARK_SPRAY);
      if (i == 0 && us_far(tw.ball_x[i], tw.ball_y[i]) < 500) audio_effect(SFX_DROP_SAND, 190);
      tw.ball_on[i] = 0;
    }
  }
}

/* Check whether the Strider is stepping into a water-filled trench right now. */
static int stepped_in_water_trench(void){
  if (tw.trip_cool || tw.shell_left || tower_guarded) return 0;
  int sunk = 0;
  for (int k = 0; k < LEG_COUNT; ++k) if (tw.leg[k].sunk) ++sunk;
  if (sunk >= 2) return 1;
  int ax = tw.x + BYDIR(M(30), fx_cos(tw.yaw));
  int ay = tw.y + BYDIR(M(30), fx_sin(tw.yaw));
  if (trench_kind(tw.x, tw.y) == 2 || (sunk >= 1 && trench_kind(ax, ay) == 2)) return 1;
  return 0;
}

/* Trigger the knee-deep trip into a water trench, exposing the soft hind part. */
static void start_trip(void){
  set_act(ACT_TRIPPED);
  g_giant.open = TRIP_OPEN_BEATS;
  tw.soft_mode = 1;
  tw.ball_held = 0;
  me.shake = fx_max(me.shake, 180);
  audio_effect(SFX_DROP_WATER, 240);
  audio_effect(SFX_GIANT_SCRAPE, 230);
  /* Violet shield short-circuit arcs when water drops the Strider's shields! */
  spark_burst(tw.x, tw.y, tw.z + M(8), PER_BEAT(2200), 30, 60, 160, 0xF5E, SPARK_LIGHT);
  spark_burst(tw.x, tw.y, tw.z + M(4), PER_BEAT(1400), 18, 80, 900, 0x8AC, SPARK_PUFF);
}

/* A bomb that hits it before the fight has begun begins it. */
static void peaceful_lump_check(void){
  if (g_giant.who == GIANT_TOWER || (st.giants >> GIANT_TOWER & 1)) return;
  for (int i = 0; i < LUMPS; ++i){
    struct Lump* l = &g_lump[i];
    if (!l->load) continue;
    if (lump_near(l, tw.x, tw.y, tw.z + M(42), 62)){
      spark_burst(l->x, l->y, l->z, PER_BEAT(2000), 24, 50, 90, 0x8EF, SPARK_LIGHT);
      audio_effect(SFX_DROP_SHELL, 240);
      l->load = 0;
      giant_wake(GIANT_TOWER);
      return;
    }
  }
}

/* ---- Patrol navigation (peaceful) ---- */

static void patrol_beat(void){
  tw.high_tide = st.stage >= 3;
  int count = tw.high_tide ? HIGH_POINTS : LOW_POINTS;
  if (tw.route >= count) tw.route = 0;
  int wx = M(tw.high_tide ? high_route[tw.route][0] : low_route[tw.route][0]);
  int wy = M(tw.high_tide ? high_route[tw.route][1] : low_route[tw.route][1]);
  if (fx_hypot(wx - tw.x, wy - tw.y) < M(110)){
    tw.route = (tw.route + 1) % count;
    wx = M(tw.high_tide ? high_route[tw.route][0] : low_route[tw.route][0]);
    wy = M(tw.high_tide ? high_route[tw.route][1] : low_route[tw.route][1]);
  }
  int want = fx_atan2(wy - tw.y, wx - tw.x);
  int turn = fx_turn(tw.yaw, want);
  tw.yaw = (tw.yaw + fx_clamp(turn, -DEGREES(1) / 2, DEGREES(1) / 2)) & ANGLE_MASK;
  int spd = fx_abs(turn) > DEGREES(25) ? WALK_SPEED * 2 / 3 : WALK_SPEED;
  tw.vx = BYDIR(spd, fx_cos(tw.yaw));
  tw.vy = BYDIR(spd, fx_sin(tw.yaw));
  tw.x += tw.vx;
  tw.y += tw.vy;
  tw.claw_r_yaw = (fx_sin(g_ticks * 420) >> 5) - DEGREES(8);
  tw.claw_r_pitch = (fx_cos(g_ticks * 420) >> 5) - DEGREES(6);
  tw.claw_r_roll = 0;
  tw.claw_r_jaw = 40 + (fx_sin(g_ticks * 300) >> 9);
  tw.claw_l_yaw = (fx_sin(g_ticks * 480 + 20000) >> 5) + DEGREES(10);
  tw.claw_l_pitch = -DEGREES(8);
  tw.soft_mode = 0;
  tw.soft_shift = 0;
  if (g_ticks % 6 == 0 && plow_ahead()){
    if (!tw.block_cool){
      ++tw.blocks;
      tw.block_cool = 180;
      if (tw.blocks >= 3 && us_far(tw.x, tw.y) < 900) giant_wake(GIANT_TOWER);
    }
  }
  if (tw.block_cool) --tw.block_cool;
  legs_beat(STEP_BEATS, STRIDE_LEAD, 0, 0, 0);
  /* Stepping into a player-dug water trench while patrolling also provokes and trips it. */
  if (g_giant.who == NONE && !(st.giants >> GIANT_TOWER & 1) && us_far(tw.x, tw.y) < 750 && stepped_in_water_trench()){
    giant_wake(GIANT_TOWER);
    if (g_giant.who == GIANT_TOWER) start_trip();
  }
  peaceful_lump_check();
}

/* ---- Active fight state machine (Stages 1, 2, 3) ---- */

static void choose_attack(int far){
  int pick;
  if (tw.shell_left){
    /* Stage 3: panicked close sweep or mud throw. */
    pick = far < 150 ? ACT_WARN_SWEEP : ACT_WARN_THROW;
  } else if (far < 145 && me.bird.above < M(58)){
    pick = (tw.atk_seq & 1) ? ACT_WARN_SWEEP : ACT_WARN_SMASH;
  } else if (far < 420){
    pick = (tw.atk_seq % 3 == 0) ? ACT_WARN_THROW : ACT_WARN_SMASH;
  } else {
    pick = ACT_WARN_THROW;
  }
  ++tw.atk_seq;
  set_act(pick);
  audio_effect(SFX_WARN_TOWER, 255);
}

/* True while the giant right claw joint is exposed in Stage 2 (during attack wind-up, strike, recovery, or trip). */
static int joint_is_open(void){
  if (g_giant.who != GIANT_TOWER || g_giant.stage != 1 || tw.shell_left) return 0;
  return tw.act == ACT_TRIPPED || tw.act == ACT_WARN_SMASH || tw.act == ACT_SMASH ||
         tw.act == ACT_WARN_SWEEP || tw.act == ACT_SWEEP || tw.act == ACT_WARN_THROW || tw.act == ACT_THROW;
}

/* Advance stage or recover after any damage tick (from a bomb lump or from guns/missiles via giant_spot). */
static void on_tower_hit(void){
  fx_burst(BLAST_MEDIUM | BLAST_THORN, tw.x, tw.y, tw.z + M(18), 0, 0, 0);
  if (g_giant.stage == 0){
    if (g_giant.hits <= 0){
      giant_stage(1, 2);
      audio_effect(SFX_WARN_TOWER, 255);
    }
    set_act(ACT_RECOVER);
  } else if (g_giant.stage == 1){
    if (g_giant.hits <= 0){
      /* Stage 2 beaten: abandon the Thorn fortress carapace and scuttle west! */
      giant_stage(2, 2);
      tw.old_x = tw.x;
      tw.old_y = tw.y;
      tw.old_z = land_ground(tw.x, tw.y) + M(6);
      tw.old_yaw = tw.yaw;
      tw.old_pitch = DEGREES(20);
      tw.old_roll = DEGREES(12);
      tw.shell_left = 1;
      tw.soft_mode = 1;
      tw.soft_shift = 0;
      tw.atk_cool = 90;
      tw.wave_on = 0;
      tw.ball_held = 0;
      fx_burst(BLAST_LARGE | BLAST_THORN, tw.x, tw.y, tw.z + M(26), 0, 0, 0);
      spark_burst(tw.x, tw.y, tw.z + M(18), PER_BEAT(2400), 34, 70, 900, 0xD5F, SPARK_PUFF);
      audio_effect(SFX_WALL_BREAK, 255);
      set_act(ACT_FLEE);
    } else if (tw.act == ACT_TRIPPED){
      set_act(ACT_RECOVER);
    } else {
      tw.atk_cool = 58;
      tw.ball_held = 0;
      set_act(ACT_CHASE);
    }
  } else if (g_giant.over){
    fx_burst(BLAST_LARGE | BLAST_THORN, tw.x, tw.y, tw.z + M(14), 0, 0, 0);
    set_act(ACT_SETTLED);
  }
}

/* Publish targetable weak spots to giant_spot() so guns, missiles, and bombs all register cleanly.
 * Never open two spots at once so weapon damage never splits across separate counters. */
static void publish_spots(void){
  if (g_giant.who != GIANT_TOWER || g_giant.over) return;
  if (tw.act == ACT_MOVE_IN || tw.act == ACT_SETTLED) return;
  int hits_before = g_giant.hits;
  int sx, sy, sz;
  tower_soft_where(&sx, &sy, &sz);
  if (tower_guarded) return;
  int hit = 0, hx = sx, hy = sy, hz = sz;
  if (g_giant.stage == 0){
    int soft_open = g_giant.open > 0 && tw.act == ACT_TRIPPED && !g_giant.flash;
    int kx, ky, kz;
    tower_leg_joint_where(g_giant.hits & 1, &kx, &ky, &kz);
    int leg_open = !soft_open && tw.act != ACT_RECOVER && !g_giant.flash;
    if (leg_open && g_giant.open < 8) g_giant.open = 8;
    if (giant_spot(0, sx, sy, sz, 34, soft_open)) hit = 1;
    if (giant_spot(1, kx, ky, kz, 22, leg_open)){ hit = 1; hx = kx; hy = ky; hz = kz; }
  } else if (g_giant.stage == 1){
    int jx, jy, jz;
    tower_claw_joint_where(&jx, &jy, &jz);
    int soft_open = g_giant.open > 0 && tw.act == ACT_TRIPPED && !g_giant.flash;
    int j_open = !soft_open && joint_is_open() && !g_giant.flash;
    if (j_open && g_giant.open < 8) g_giant.open = 8;
    if (giant_spot(0, sx, sy, sz, 34, soft_open)) hit = 1;
    if (giant_spot(1, jx, jy, jz, 26, j_open)){ hit = 1; hx = jx; hy = jy; hz = jz; }
  } else {
    int open2 = !g_giant.flash;
    if (open2 && g_giant.open < 8) g_giant.open = 8;
    if (giant_spot(0, sx, sy, sz, 32, open2)) hit = 1;
  }
  if (hit){
    if (g_giant.open < 8) g_giant.open = 8;
    giant_hit(hx, hy, hz);
  }
  if (g_giant.hits < hits_before || g_giant.over) on_tower_hit();
}

/* One beat of the fight: warnings, blows, a trip into water, and in the last stage its run to the other shell. */
static void fight_beat(void){
  ++tw.abeat;
  if (tw.trip_cool) --tw.trip_cool;
  if (tw.atk_cool) --tw.atk_cool;
  int far = us_far(tw.x, tw.y);
  int to_bird = fx_atan2(me.bird.y - tw.y, me.bird.x - tw.x);

  /* Stage 3: scuttling west toward the half-buried larger cylinder. */
  if (tw.act == ACT_FLEE){
    tw.soft_mode = 1;
    tw.soft_shift = 0;
    int dist_shell = fx_hypot(SHELL_MOUTH_X - tw.x, SHELL_MOUTH_Y - tw.y);
    int gx, gy;
    if (dist_shell > M(120)){
      gx = SHELL_MOUTH_X;
      gy = SHELL_MOUTH_Y;
    } else {
      /* Circle eagerly around the buried cylinder's eastern mouth, pawing at the sand. */
      int orb = (g_ticks * 190) & ANGLE_MASK;
      gx = SHELL_MOUTH_X + BYDIR(M(75), fx_cos(orb));
      gy = SHELL_MOUTH_Y + BYDIR(M(75), fx_sin(orb));
      if (g_ticks % 28 == 0){
        spark_burst(SHELL_MOUTH_X + spark_about(M(18)), SHELL_MOUTH_Y + spark_about(M(18)),
                    land_surface(SHELL_MOUTH_X, SHELL_MOUTH_Y) + M(3), PER_BEAT(1200), 10, 48, 520, 0x9CE, SPARK_PUFF);
        if (far < 500) audio_effect(SFX_GIANT_SCRAPE, 160);
      }
    }
    int want = fx_atan2(gy - tw.y, gx - tw.x);
    int turn = fx_turn(tw.yaw, want);
    tw.yaw = (tw.yaw + fx_clamp(turn, -DEGREES(2), DEGREES(2))) & ANGLE_MASK;
    tw.vx = BYDIR(FLEE_SPEED, fx_cos(tw.yaw));
    tw.vy = BYDIR(FLEE_SPEED, fx_sin(tw.yaw));
    tw.x += tw.vx;
    tw.y += tw.vy;
    tw.claw_r_yaw = -DEGREES(12) + (fx_sin(g_ticks * 900) >> 5);
    tw.claw_r_pitch = -DEGREES(10);
    tw.claw_r_roll = 0;
    tw.claw_r_jaw = 120;
    tw.claw_l_yaw = DEGREES(14);
    tw.claw_l_pitch = -DEGREES(10);
    legs_beat(FLEE_STEP_BEATS, M(20), 0, 0, 0);
    if (g_ticks % 10 == 0 && dist_shell < M(240) && shell_cleared()){
      set_act(ACT_MOVE_IN);
      audio_effect(SFX_GIANT_CALM, 255);
      audio_effect(SFX_CHEER, 220);
      return;
    }
    /* Panicked defensive blow if the player gets close while the shell is still blocked. */
    if (!tw.atk_cool && far < 360 && !shell_cleared()){
      choose_attack(far);
      tw.atk_cool = dist_shell > M(180) ? 140 : 95;
      return;
    }
    return;
  }

  /* Moving into the cleared western shell: the fight is over. */
  if (tw.act == ACT_MOVE_IN){
    int dist = fx_hypot(SHELL_X - tw.x, SHELL_Y - tw.y);
    if (dist > M(14) && tw.abeat < 180){
      int want = fx_atan2(SHELL_Y - tw.y, SHELL_X - tw.x);
      tw.yaw = (tw.yaw + fx_clamp(fx_turn(tw.yaw, want), -DEGREES(3), DEGREES(3))) & ANGLE_MASK;
      tw.x += BYDIR(FLEE_SPEED, fx_cos(tw.yaw));
      tw.y += BYDIR(FLEE_SPEED, fx_sin(tw.yaw));
      legs_beat(FLEE_STEP_BEATS, M(16), 0, 0, 0);
    } else {
      /* Turn east to peek out of the newly dug shell. */
      tw.x = SHELL_X;
      tw.y = SHELL_Y;
      tw.yaw = (tw.yaw + fx_clamp(fx_turn(tw.yaw, 0), -DEGREES(4), DEGREES(4))) & ANGLE_MASK;
      tw.soft_mode = 0;
      legs_beat(STEP_BEATS, 0, 0, 0, 0);
      if (tw.abeat >= 60 && !(st.giants >> GIANT_TOWER & 1)){
        tw.settled_in_shell = 1;
        g_giant.hits = 1;
        g_giant.open = 30;
        giant_hit(tw.x, tw.y, tw.z + M(14));
        spark_burst(tw.x + M(30), tw.y, tw.z + M(14), PER_BEAT(2400), 40, 80, 140, 0x7EF, SPARK_LIGHT);
        set_act(ACT_SETTLED);
      }
    }
    return;
  }

  /* Settled in its new home after the fight. */
  if (tw.act == ACT_SETTLED){
    tw.claw_r_yaw = -DEGREES(8) + (fx_sin(g_ticks * 300) >> 5);
    tw.claw_r_pitch = -DEGREES(6);
    tw.claw_r_roll = 0;
    tw.claw_r_jaw = 30;
    legs_beat(STEP_BEATS, 0, 0, 0, 0);
    return;
  }

  /* ---- Stages 1 and 2 combat acts ---- */

  if (tw.act == ACT_CHASE){
    tw.soft_mode = 0;
    tw.soft_shift += (0 - tw.soft_shift) >> 2;
    int want = to_bird;
    /* Stage 2: detects DRY trenches 75 m ahead and steers smoothly around them;
     * water-filled trenches mirror the sky like wet sand and fool it! */
    if (g_giant.stage >= 1){
      int fx1 = tw.x + BYDIR(M(76), fx_cos(tw.yaw));
      int fy1 = tw.y + BYDIR(M(76), fx_sin(tw.yaw));
      int fx2 = tw.x + BYDIR(M(48), fx_cos(tw.yaw));
      int fy2 = tw.y + BYDIR(M(48), fx_sin(tw.yaw));
      if (trench_kind(fx1, fy1) == 1 || trench_kind(fx2, fy2) == 1){
        int lx = tw.x + BYDIR(M(76), fx_cos(tw.yaw + DEGREES(42)));
        int ly = tw.y + BYDIR(M(76), fx_sin(tw.yaw + DEGREES(42)));
        want = (tw.yaw + (trench_kind(lx, ly) == 1 ? -DEGREES(55) : DEGREES(55))) & ANGLE_MASK;
      }
    }
    /* Keep inside the low mirror Flats near the pools (and out of the eastern creek). */
    int max_y = M(2140);
    if (tw.x > M(4800)) want = DEGREES(180);
    else if (tw.x < M(2550)) want = 0;
    else if (tw.y > max_y) want = -DEGREES(90);
    else if (tw.y < M(1680)) want = DEGREES(90);

    int turn = fx_turn(tw.yaw, want);
    int rate = g_giant.stage >= 1 ? DEGREES(1) * 4 / 5 : DEGREES(1) * 3 / 5;
    tw.yaw = (tw.yaw + fx_clamp(turn, -rate, rate)) & ANGLE_MASK;
    int spd = far < 85 ? CHASE_SPEED / 2 : CHASE_SPEED;
    tw.vx = BYDIR(spd, fx_cos(tw.yaw));
    tw.vy = BYDIR(spd, fx_sin(tw.yaw));
    tw.x += tw.vx;
    tw.y += tw.vy;
    tw.claw_r_yaw += (-DEGREES(8) - tw.claw_r_yaw) >> 3;
    tw.claw_r_pitch += (-DEGREES(4) - tw.claw_r_pitch) >> 3;
    tw.claw_r_roll += (0 - tw.claw_r_roll) >> 3;
    tw.claw_r_jaw += (70 - tw.claw_r_jaw) >> 3;
    tw.claw_l_yaw += (DEGREES(12) - tw.claw_l_yaw) >> 3;
    tw.claw_l_pitch += (-DEGREES(6) - tw.claw_l_pitch) >> 3;
    if (g_ticks % 6 == 0) plow_ahead();
    legs_beat(STEP_BEATS, STRIDE_LEAD, 0, 0, 0);
    if (stepped_in_water_trench()){
      start_trip();
      return;
    }
    /* As long as the cannons speak its claws are quiet. */
    if (!tw.atk_cool && far < 560 && !tower_guarded){
      choose_attack(far);
      return;
    }
    return;
  }

  /* Telegraph 1: raise giant right claw high overhead while still striding heavily forward. */
  if (tw.act == ACT_WARN_SMASH){
    int k = fx_min(tw.abeat * 256 / WARN_SMASH_BEATS, 256);
    tw.yaw = (tw.yaw + fx_clamp(fx_turn(tw.yaw, to_bird), -DEGREES(2), DEGREES(2))) & ANGLE_MASK;
    tw.x += BYDIR(CHASE_SPEED / 2, fx_cos(tw.yaw));
    tw.y += BYDIR(CHASE_SPEED / 2, fx_sin(tw.yaw));
    tw.claw_r_yaw = (-DEGREES(8) * (256 - k) + DEGREES(8) * k) >> 8;
    tw.claw_r_pitch = (-DEGREES(4) * (256 - k) + DEGREES(62) * k) >> 8;
    tw.claw_r_roll = 0;
    tw.claw_r_jaw = 40 + (k * 200 >> 8);
    if (tw.abeat % 3 == 0){
      int tip[3];
      claw_r_tip_world(tip);
      spark_new(tip[0] + spark_about(M(6)), tip[1] + spark_about(M(6)), tip[2] + spark_about(M(4)),
                spark_about(6000), spark_about(6000), PER_BEAT(800), 22, 160, 0x5EF, SPARK_LIGHT);
    }
    legs_beat(STEP_BEATS, STRIDE_LEAD / 2, 0, DEGREES(10) * k >> 8, 0);
    if (!tw.shell_left && stepped_in_water_trench()){
      start_trip();
      return;
    }
    if (tw.abeat >= WARN_SMASH_BEATS) set_act(ACT_SMASH);
    return;
  }

  /* Strike 1: slam right claw down and send an expanding ring of shock waves. */
  if (tw.act == ACT_SMASH){
    if (tw.abeat <= 10){
      int k = tw.abeat * 256 / 10;
      tw.claw_r_pitch = (DEGREES(62) * (256 - k) + (-DEGREES(34)) * k) >> 8;
      tw.claw_r_jaw = 20;
      legs_beat(STEP_BEATS, 0, 0, -DEGREES(8) * k >> 8, 0);
      if (tw.abeat == 10){
        int tip[3];
        claw_r_tip_world(tip);
        int gz = land_surface(tip[0], tip[1]);
        forge_bowl(tip[0], tip[1], 16, 4);
        spark_burst(tip[0], tip[1], gz + M(2), PER_BEAT(2600), 34, 65, 1100, 0x9CE, SPARK_PUFF);
        audio_effect(SFX_DROP_SHELL, 255);
        audio_effect(SFX_WALL_BREAK, 220);
        me.shake = fx_max(me.shake, far < 260 ? 220 : 100);
        tw.wave_on = 1;
        tw.wave_x = tip[0];
        tw.wave_y = tip[1];
        tw.wave_z = gz;
        tw.wave_r = M(32);
        tw.wave_hit = 0;
      }
    } else {
      tw.claw_r_pitch += (-DEGREES(6) - tw.claw_r_pitch) >> 3;
      legs_beat(STEP_BEATS, 0, 0, 0, 0);
    }
    if (tw.abeat >= 76){
      tw.atk_cool = g_giant.stage >= 1 ? 34 : 44;
      set_act(tw.shell_left ? ACT_FLEE : ACT_CHASE);
    }
    return;
  }

  /* Telegraph 2: draw giant right claw far back to the side before sweeping.
   * Stops tracking halfway through so a player who reacts cleanly can flank or climb clear. */
  if (tw.act == ACT_WARN_SWEEP){
    int k = fx_min(tw.abeat * 256 / WARN_SWEEP_BEATS, 256);
    if (tw.abeat < 26)
      tw.yaw = (tw.yaw + fx_clamp(fx_turn(tw.yaw, to_bird), -DEGREES(3), DEGREES(3))) & ANGLE_MASK;
    tw.claw_r_yaw = (-DEGREES(8) * (256 - k) + (-DEGREES(76)) * k) >> 8;
    tw.claw_r_pitch = DEGREES(10) * k >> 8;
    tw.claw_r_roll = DEGREES(20) * k >> 8;
    tw.claw_r_jaw = 200;
    if (tw.abeat % 3 == 0){
      int tip[3];
      claw_r_tip_world(tip);
      spark_new(tip[0] + spark_about(M(6)), tip[1] + spark_about(M(6)), tip[2],
                spark_about(5000), spark_about(5000), PER_BEAT(600), 22, 160, 0x3AF, SPARK_LIGHT);
    }
    legs_beat(STEP_BEATS, 0, 0, 0, -DEGREES(8) * k >> 8);
    if (tw.abeat >= WARN_SWEEP_BEATS){
      tw.sweep_hit = 0;
      set_act(ACT_SWEEP);
      audio_effect(SFX_GIANT_SCRAPE, 240);
    }
    return;
  }

  /* Strike 2: whip the 60 m claw across the entire front arc. */
  if (tw.act == ACT_SWEEP){
    if (tw.abeat <= 20){
      int k = tw.abeat * 256 / 20;
      tw.claw_r_yaw = (-DEGREES(76) * (256 - k) + DEGREES(64) * k) >> 8;
      tw.claw_r_pitch = DEGREES(6);
      tw.claw_r_jaw = 20;
      int tip[3];
      claw_r_tip_world(tip);
      if (tw.abeat % 2 == 0)
        spark_new(tip[0], tip[1], tip[2], spark_about(6000), spark_about(6000), PER_BEAT(400), 26, 720, 0x9CE, SPARK_PUFF);
      /* Check swept-arc collision with plane (matches actual 60 m claw height). */
      if (!tw.sweep_hit && !me.falling && far < 114 && me.bird.z < tw.z + M(38)){
        int rel = fx_turn(tw.yaw, to_bird);
        int arm_a = tw.claw_r_yaw;
        if (fx_abs(rel - arm_a) < DEGREES(34)){
          if (me_hurt(tip[0], tip[1], tip[2])) tw.sweep_hit = 1;
        }
      }
      legs_beat(STEP_BEATS, 0, 0, 0, DEGREES(8) * k >> 8);
    } else {
      tw.claw_r_yaw += (-DEGREES(8) - tw.claw_r_yaw) >> 3;
      tw.claw_r_roll += (0 - tw.claw_r_roll) >> 3;
      legs_beat(STEP_BEATS, 0, 0, 0, 0);
    }
    if (tw.abeat >= 60){
      tw.atk_cool = g_giant.stage >= 1 ? 34 : 44;
      set_act(tw.shell_left ? ACT_FLEE : ACT_CHASE);
    }
    return;
  }

  /* Telegraph 3: dip claw to scoop wet sand, rear back, and lock aim midway through
   * the telegraph so a plane that banks or climbs after seeing the warning dodges cleanly. */
  if (tw.act == ACT_WARN_THROW){
    if (tw.abeat < 28)
      tw.yaw = (tw.yaw + fx_clamp(fx_turn(tw.yaw, to_bird), -DEGREES(3), DEGREES(3))) & ANGLE_MASK;
    if (tw.abeat <= 20){
      int k = tw.abeat * 256 / 20;
      tw.claw_r_yaw = -DEGREES(6);
      tw.claw_r_pitch = (-DEGREES(6) * (256 - k) + (-DEGREES(32)) * k) >> 8;
      tw.claw_r_jaw = 220;
      if (tw.abeat == 18){
        int tip[3];
        claw_r_tip_world(tip);
        tw.ball_held = 1;
        spark_burst(tip[0], tip[1], land_surface(tip[0], tip[1]) + M(2), PER_BEAT(1500), 16, 40, 120, 0xFFE, SPARK_SPRAY);
        audio_effect(SFX_DROP_WATER, 180);
      }
    } else {
      int k = fx_min((tw.abeat - 20) * 256 / (WARN_THROW_BEATS - 20), 256);
      tw.claw_r_pitch = (-DEGREES(32) * (256 - k) + DEGREES(38) * k) >> 8;
      tw.claw_r_jaw = 140;
      if (tw.abeat == 46){
        /* Lock onto plane's course 6 beats before release: threatens un-dodging flight
         * while breaking laterally or rolling after launch clears it cleanly. */
        tw.aim_x = me.bird.x;
        tw.aim_y = me.bird.y;
        tw.aim_z = me.bird.z;
        tw.aim_vx = BYDIR(me.bird.speed, me.bird.nose_x);
        tw.aim_vy = BYDIR(me.bird.speed, me.bird.nose_y);
        tw.aim_vz = BYDIR(me.bird.speed, me.bird.nose_z);
      }
      if (tw.abeat % 3 == 0){
        int tip[3];
        claw_r_tip_world(tip);
        spark_new(tip[0], tip[1], tip[2], spark_about(4000), spark_about(4000), PER_BEAT(400), 20, 140, 0x5EF, SPARK_LIGHT);
      }
    }
    /* Keep advancing slowly while scooping/aiming so the Strider never stalls out. */
    if (tw.shell_left){
      int west = fx_atan2(SHELL_MOUTH_Y - tw.y, SHELL_MOUTH_X - tw.x);
      tw.x += BYDIR(FLEE_SPEED / 2, fx_cos(west));
      tw.y += BYDIR(FLEE_SPEED / 2, fx_sin(west));
    } else {
      tw.x += BYDIR(CHASE_SPEED / 2, fx_cos(tw.yaw));
      tw.y += BYDIR(CHASE_SPEED / 2, fx_sin(tw.yaw));
    }
    legs_beat(STEP_BEATS, STRIDE_LEAD / 2, 0, 0, 0);
    if (!tw.shell_left && stepped_in_water_trench()){
      tw.ball_held = 0;
      start_trip();
      return;
    }
    if (tw.abeat >= WARN_THROW_BEATS){
      int tip[3];
      claw_r_tip_world(tip);
      tw.ball_held = 0;
      int since_lock = WARN_THROW_BEATS - 46;
      int px = tw.aim_x + tw.aim_vx * since_lock;
      int py = tw.aim_y + tw.aim_vy * since_lock;
      int pz = fx_max(tw.aim_z + tw.aim_vz * since_lock, land_surface(px, py) + M(6));
      int dx0 = (px - tip[0]) >> 8, dy0 = (py - tip[1]) >> 8, dz0 = (pz - tip[2]) >> 8;
      int d0 = fx_max(fx_hypot3(dx0, dy0, dz0), 1);
      int base_fl = fx_clamp(d0 / (BALL_SPEED >> 8), 8, 60);
      static signed char spread[BALLS_MAX] = {0, -6, 6};
      for (int i = 0; i < BALLS_MAX; ++i){
        int fl = fx_clamp(base_fl + spread[i], 6, 95);
        int gx = px + tw.aim_vx * fl;
        int gy = py + tw.aim_vy * fl;
        int gz = fx_max(pz + tw.aim_vz * fl, land_surface(gx, gy) + M(4));
        int dx = (gx - tip[0]) >> 8, dy = (gy - tip[1]) >> 8, dz = (gz - tip[2]) >> 8;
        int d = fx_max(fx_hypot3(dx, dy, dz), 1);
        tw.ball_on[i] = 1;
        tw.ball_age[i] = 0;
        tw.ball_x[i] = tip[0];
        tw.ball_y[i] = tip[1];
        tw.ball_z[i] = tip[2];
        tw.ball_vx[i] = fx_muldiv(dx, BALL_SPEED, d);
        tw.ball_vy[i] = fx_muldiv(dy, BALL_SPEED, d);
        tw.ball_vz[i] = fx_muldiv(dz, BALL_SPEED, d) + BALL_GRAV * base_fl / 2;
      }
      audio_effect(SFX_DROP_FALL, 230);
      set_act(ACT_THROW);
    }
    return;
  }

  /* Follow-through after mud throw. */
  if (tw.act == ACT_THROW){
    tw.claw_r_pitch += (-DEGREES(6) - tw.claw_r_pitch) >> 3;
    tw.claw_r_jaw += (50 - tw.claw_r_jaw) >> 3;
    legs_beat(STEP_BEATS, 0, 0, 0, 0);
    if (tw.abeat >= 52){
      tw.atk_cool = g_giant.stage >= 1 ? 36 : 46;
      set_act(tw.shell_left ? ACT_FLEE : ACT_CHASE);
    }
    return;
  }

  /* OPEN MOMENT: sunk knee-deep in a water trench, cylinder tilted, soft hind part exposed! */
  if (tw.act == ACT_TRIPPED){
    tw.soft_mode = 1;
    tw.soft_shift += (M(22) - tw.soft_shift) >> 3;
    tw.claw_r_yaw = -DEGREES(26) + (fx_sin(g_ticks * 1200) >> 5);
    tw.claw_r_pitch = -DEGREES(24);
    tw.claw_r_roll = DEGREES(14);
    tw.claw_r_jaw = 180;
    tw.claw_l_yaw = DEGREES(30);
    tw.claw_l_pitch = -DEGREES(20);
    legs_beat(STEP_BEATS, 0, -TRIP_SINK, DEGREES(14), DEGREES(20));
    /* Bright golden-white target cue sparks rising off the exposed soft rose hind part. */
    if (tw.abeat % 4 == 0 && g_giant.open > 0){
      int sx, sy, sz;
      tower_soft_where(&sx, &sy, &sz);
      spark_new(sx + spark_about(M(10)), sy + spark_about(M(10)), sz + M(4),
                spark_about(4000), spark_about(4000), PER_BEAT(900), 34, 170, 0x6EF, SPARK_FLOAT);
    }
    if (tw.abeat >= TRIP_OPEN_BEATS || !g_giant.open){
      set_act(ACT_RECOVER);
      audio_effect(SFX_GIANT_SCRAPE, 210);
    }
    return;
  }

  /* Pulling out of the trench, shoving sand back into the pit under its feet. */
  if (tw.act == ACT_RECOVER){
    tw.soft_shift += (0 - tw.soft_shift) >> 2;
    if (tw.abeat > 20) tw.soft_mode = 0;
    tw.claw_r_yaw += (-DEGREES(8) - tw.claw_r_yaw) >> 3;
    tw.claw_r_pitch += (-DEGREES(6) - tw.claw_r_pitch) >> 3;
    tw.claw_r_roll += (0 - tw.claw_r_roll) >> 3;
    tw.x += BYDIR(CHASE_SPEED, fx_cos(tw.yaw));
    tw.y += BYDIR(CHASE_SPEED, fx_sin(tw.yaw));
    legs_beat(STEP_BEATS, STRIDE_LEAD, 0, 0, 0);
    if (tw.abeat >= 90){
      tw.trip_cool = g_giant.stage >= 1 ? 480 : 420;
      tw.atk_cool = 24;
      set_act(ACT_CHASE);
    }
    return;
  }
}

/* ---- Public lifecycle and query API ---- */

void tower_open(void){
  int i = thing_find(THING_GIANT, GIANT_TOWER);
  tw.ready = 1;
  tw.x = i != NONE ? g_things[i].x : M(3600);
  tw.y = i != NONE ? g_things[i].y : M(1880);
  tw.z = land_ground(tw.x, tw.y) + BODY_CLEAR;
  tw.yaw = i != NONE ? g_things[i].yaw : DEGREES(10);
  tw.pitch = 0;
  tw.roll = 0;
  tw.vx = tw.vy = 0;
  tw.act = (st.giants >> GIANT_TOWER & 1) ? ACT_SETTLED : ACT_PATROL;
  tw.abeat = 0;
  tw.route = 1;
  tw.high_tide = 0;
  tw.blocks = 0;
  tw.block_cool = 0;
  tw.atk_cool = 90;
  tw.atk_seq = 0;
  tw.trip_cool = 0;
  tw.claw_r_yaw = -DEGREES(8);
  tw.claw_r_pitch = -DEGREES(6);
  tw.claw_r_roll = 0;
  tw.claw_r_jaw = 40;
  tw.claw_l_yaw = DEGREES(10);
  tw.claw_l_pitch = -DEGREES(8);
  tw.drawn_beat = -1;
  tw.beat_tick = -1;
  tw.soft_mode = 0;
  tw.soft_shift = 0;
  tw.shell_left = (st.giants >> GIANT_TOWER & 1) ? 1 : 0;
  tw.old_x = tw.x;
  tw.old_y = tw.y;
  tw.old_z = tw.z;
  tw.old_yaw = tw.yaw;
  tw.old_pitch = DEGREES(18);
  tw.old_roll = DEGREES(10);
  tw.shell_init_h = shell_mouth_height();
  tw.shell_dug = 0;
  tw.settled_in_shell = (st.giants >> GIANT_TOWER & 1) ? 1 : 0;
  tw.wave_on = 0;
  tw.ball_held = 0;
  for (int k = 0; k < BALLS_MAX; ++k) tw.ball_on[k] = 0;
  if (tw.act == ACT_SETTLED){
    tw.x = SHELL_X;
    tw.y = SHELL_Y;
    tw.z = land_ground(tw.x, tw.y) + SOFT_CLEAR;
    tw.yaw = 0;
  }
  legs_reset();
}

void tower_place(int x, int y, int yaw){
  if (!tw.ready) tower_open();
  tw.x = x;
  tw.y = y;
  tw.z = land_ground(x, y) + (tw.shell_left ? SOFT_CLEAR : BODY_CLEAR);
  tw.yaw = yaw & ANGLE_MASK;
  tw.pitch = 0;
  tw.roll = 0;
  tw.vx = tw.vy = 0;
  legs_reset();
  if (g_giant.who == GIANT_TOWER){
    g_giant.x = tw.x;
    g_giant.y = tw.y;
    g_giant.z = tw.z;
    g_giant.yaw = tw.yaw;
    update_door();
  }
}

void tower_set_stage(int stage){
  if (!tw.ready) tower_open();
  stage = fx_clamp(stage, 0, 2);
  tw.wave_on = 0;
  tw.ball_held = 0;
  for (int k = 0; k < BALLS_MAX; ++k) tw.ball_on[k] = 0;
  tw.atk_cool = 60;
  tw.trip_cool = 0;
  tw.settled_in_shell = 0;
  if (stage >= 2){
    giant_stage(2, 2);
    tw.old_x = M(3580);
    tw.old_y = M(2240);
    tw.old_z = land_ground(tw.old_x, tw.old_y) + M(6);
    tw.old_yaw = DEGREES(90);
    tw.old_pitch = DEGREES(20);
    tw.old_roll = DEGREES(12);
    tw.shell_left = 1;
    tw.soft_mode = 1;
    tw.soft_shift = 0;
    set_act(ACT_FLEE);
  } else {
    giant_stage(stage, 2);
    tw.shell_left = 0;
    tw.soft_mode = 0;
    tw.soft_shift = 0;
    set_act(ACT_CHASE);
  }
  legs_reset();
}

int tower_settled(void){ return tw.settled_in_shell; }

/* In a mission that has not called it, or during a race, it is not there at all. */
void tower_world_beat(void){
  if ((mission.number && g_giant.who != GIANT_TOWER) || race_active()){
    audio_hum(HUM_TOWER_CREAK, 0);
    return;
  }
  if (!tw.ready) tower_open();
  if (tw.beat_tick == g_ticks) return;
  tw.beat_tick = g_ticks;
  hazards_beat();
  if (g_giant.who == GIANT_TOWER){
    fight_beat();
    publish_spots();
    g_giant.x = tw.x;
    g_giant.y = tw.y;
    g_giant.z = tw.z;
    g_giant.yaw = tw.yaw;
    if (g_ticks % 30 == 0) update_door();
  } else if (tw.act == ACT_SETTLED){
    legs_beat(STEP_BEATS, 0, 0, 0, 0);
  } else {
    /* If the player flew away and the fight went to sleep, return to peaceful patrol. */
    if (tw.act != ACT_PATROL){
      tw.act = ACT_PATROL;
      tw.soft_mode = 0;
      tw.soft_shift = 0;
      tw.shell_left = 0;
      tw.ball_held = 0;
    }
    patrol_beat();
  }
  int far = us_far(tw.x, tw.y);
  audio_hum(HUM_TOWER_CREAK, far < 650 && tw.act != ACT_SETTLED ? 220 - far * 220 / 650 : 0);
}

void tower_where(int* x, int* y, int* z, int* yaw){
  if (x) *x = tw.x;
  if (y) *y = tw.y;
  if (z) *z = tw.z;
  if (yaw) *yaw = tw.yaw;
}

int tower_state(int* stage, int* open, int* warn_kind, int* warn_left){
  if (stage) *stage = g_giant.who == GIANT_TOWER ? g_giant.stage : (st.giants >> GIANT_TOWER & 1 ? 3 : 0);
  if (open) *open = g_giant.who == GIANT_TOWER ? g_giant.open : 0;
  int wk = TOWER_WARN_NONE, wl = 0;
  if (tw.act == ACT_WARN_SMASH){ wk = TOWER_WARN_SMASH; wl = fx_max(0, WARN_SMASH_BEATS - tw.abeat + 10); }
  else if (tw.act == ACT_SMASH && tw.abeat < 12){ wk = TOWER_WARN_SMASH; wl = fx_max(1, 12 - tw.abeat); }
  else if (tw.act == ACT_WARN_SWEEP){ wk = TOWER_WARN_SWEEP; wl = fx_max(0, WARN_SWEEP_BEATS - tw.abeat); }
  else if (tw.act == ACT_SWEEP && tw.abeat < 22){ wk = TOWER_WARN_SWEEP; wl = fx_max(1, 22 - tw.abeat); }
  else if (tw.act == ACT_WARN_THROW){ wk = TOWER_WARN_THROW; wl = fx_max(0, WARN_THROW_BEATS - tw.abeat); }
  else if (tw.wave_on){ wk = TOWER_HAZARD_WAVE; wl = 1; }
  else if (tw.ball_on[0] || tw.ball_on[1] || tw.ball_on[2]){ wk = TOWER_HAZARD_BALL; wl = 1; }
  if (warn_kind) *warn_kind = wk;
  if (warn_left) *warn_left = wl;
  if (st.giants >> GIANT_TOWER & 1) return 2;
  return g_giant.who == GIANT_TOWER ? 1 : 0;
}

int tower_threat_where(int* x, int* y, int* z, int* radius){
  if (tw.wave_on){
    if (x) *x = tw.wave_x;
    if (y) *y = tw.wave_y;
    if (z) *z = tw.wave_z;
    if (radius) *radius = tw.wave_r;
    return TOWER_HAZARD_WAVE;
  }
  int best_i = -1, best_d = 1 << 30;
  for (int i = 0; i < BALLS_MAX; ++i){
    if (!tw.ball_on[i]) continue;
    int d = us_near(tw.ball_x[i], tw.ball_y[i], tw.ball_z[i]);
    if (d < best_d){ best_d = d; best_i = i; }
  }
  if (best_i >= 0){
    if (x) *x = tw.ball_x[best_i];
    if (y) *y = tw.ball_y[best_i];
    if (z) *z = tw.ball_z[best_i];
    if (radius) *radius = M(24);
    return TOWER_HAZARD_BALL;
  }
  return TOWER_WARN_NONE;
}

void tower_shell_pos(int* x, int* y){
  if (x) *x = SHELL_X;
  if (y) *y = SHELL_Y;
}

/* ---- Giant callbacks ---- */

void tower_wake(void){
  if (!tw.ready) tower_open();
  g_giant.x = tw.x;
  g_giant.y = tw.y;
  g_giant.z = tw.z;
  g_giant.yaw = tw.yaw;
  tw.blocks = 0;
  tw.atk_cool = 72;
  tw.trip_cool = 0;
  tw.wave_on = 0;
  for (int k = 0; k < BALLS_MAX; ++k) tw.ball_on[k] = 0;
  tw.ball_held = 0;
  if (g_giant.stage >= 2){
    /* Restarting stage 3 after a fall: keep the abandoned cylinder and flee state. */
    giant_stage(2, 2);
    tw.shell_left = 1;
    tw.soft_mode = 1;
    set_act(ACT_FLEE);
  } else {
    giant_stage(g_giant.stage, 2);
    tw.shell_left = 0;
    tw.soft_mode = 0;
    tw.soft_shift = 0;
    set_act(ACT_CHASE);
  }
  update_door();
}

/* The beat of the great one that is fought. The land asks for tower_world_beat as well; only the first of the two
 * counts. */
void tower_beat(void){
  tower_world_beat();
}

/* A bomb on it. 1 if it has hit something of it, soft or hard. */
int tower_hit(struct Lump* l){
  if (tower_guarded) return 0;
  /* Hit on the exposed soft rose hind part while tripped or fleeing! */
  if (g_giant.open > 0 && (tw.act == ACT_TRIPPED || (tw.shell_left && tw.act != ACT_MOVE_IN && tw.act != ACT_SETTLED))){
    int sx, sy, sz;
    tower_soft_where(&sx, &sy, &sz);
    int hfar = fx_hypot(l->x - sx, l->y - sy) >> 16;
    if (lump_near(l, sx, sy, sz, 52) || (hfar < 48 && l->z <= sz + M(18))){
      int hits_before = g_giant.hits;
      giant_hit(l->x, l->y, l->z);
      if (g_giant.hits < hits_before || g_giant.over) on_tower_hit();
      return 1;
    }
    /* Do not let the tilted cylinder swallow lumps descending onto the exposed back. */
    if (!tw.shell_left && l->z > sz && (fx_hypot(l->x - sx, l->y - sy) >> 16) < 62) return 0;
  }
  /* Stage 2: direct bomb on the raised glowing claw joint also counts as a hit! */
  if (joint_is_open()){
    int jx, jy, jz;
    tower_claw_joint_where(&jx, &jy, &jz);
    if (lump_near(l, jx, jy, jz, 38)){
      if (g_giant.open < 8) g_giant.open = 8;
      int hits_before = g_giant.hits;
      giant_hit(l->x, l->y, l->z);
      if (g_giant.hits < hits_before || g_giant.over) on_tower_hit();
      return 1;
    }
  }
  /* Hitting the hard armoured tower shell bounces off with metallic sparks. */
  if (!tw.shell_left && lump_near(l, tw.x, tw.y, tw.z + M(42), 56)){
    spark_burst(l->x, l->y, l->z, PER_BEAT(1800), 18, 40, 80, 0x8EF, SPARK_LIGHT);
    audio_effect(SFX_DROP_SHELL, 220);
    return 1;
  }
  return 0;
}

/* ---- Drawing: cylinder town, carrier front/soft, claws, six IK legs, hazards, moving people ---- */

static void draw_hazards(struct Frame* f){
  /* Expanding ring of shock waves from a Great Claw Smash. */
  if (tw.wave_on){
    int a[3], b[3];
    for (int k = 0; k <= 24; ++k){
      int ang = (k * ANGLE_TURN / 24) & ANGLE_MASK;
      b[0] = tw.wave_x + BYDIR(tw.wave_r, fx_cos(ang));
      b[1] = tw.wave_y + BYDIR(tw.wave_r, fx_sin(ang));
      b[2] = land_surface(b[0], b[1]) + M(5);
      if (k){
        struct Stroke* s = stroke_add(f, a, b, 420, 420, k & 1 ? 0x9DF : 0x6BF, STROKE_COVERS);
        s->thin = 3;
      }
      a[0] = b[0];
      a[1] = b[1];
      a[2] = b[2];
    }
  }
  /* Wet-sand ball held in the raised claw during throw telegraph. */
  if (tw.ball_held){
    int tip[3];
    claw_r_tip_world(tip);
    glow_add(f, tip[0], tip[1], tip[2] + M(3), 1800, 0x68A, GLOW_PUFF);
    glow_add(f, tip[0], tip[1], tip[2] + M(3), 900, 0x5EF, GLOW_ROUND);
  }
  /* Flying mud ball projectiles. */
  for (int i = 0; i < BALLS_MAX; ++i){
    if (!tw.ball_on[i]) continue;
    for (int k = 0; k < 4; ++k)
      glow_add(f, tw.ball_x[i] + (fx_sin(k * 16384 + tw.ball_age[i] * 900) >> 5),
               tw.ball_y[i] + (fx_cos(k * 16384 + tw.ball_age[i] * 700) >> 5),
               tw.ball_z[i], 1600, k & 1 ? 0x579 : 0x79B, GLOW_PUFF);
    glow_add(f, tw.ball_x[i], tw.ball_y[i], tw.ball_z[i], 1100, 0x7DF, GLOW_ROUND);
  }
  /* Beacon glow on the exposed core while shields are shorted out in water. */
  if (g_giant.who == GIANT_TOWER && g_giant.open > 0 && tw.act == ACT_TRIPPED){
    int sx, sy, sz;
    tower_soft_where(&sx, &sy, &sz);
    int pulse = 1100 + (fx_sin(g_beats * 1800) >> 5);
    glow_add(f, sx, sy, sz + M(4), pulse, 0xF7F, GLOW_ROUND);
  }
  /* Stage 1: glowing knee joint target cue when upright. */
  if (g_giant.who == GIANT_TOWER && g_giant.stage == 0 && tw.act != ACT_TRIPPED && tw.act != ACT_RECOVER){
    int kx, ky, kz;
    tower_leg_joint_where(g_giant.hits & 1, &kx, &ky, &kz);
    int pulse = 850 + (fx_sin(g_beats * 2200) >> 5);
    glow_add(f, kx, ky, kz, pulse, 0xE6F, GLOW_ROUND);
  }
  /* Stage 2: bright warning beacon on the exposed right claw joint while raised. */
  if (joint_is_open() && tw.act != ACT_TRIPPED){
    int jx, jy, jz;
    tower_claw_joint_where(&jx, &jy, &jz);
    int pulse = 950 + (fx_sin(g_beats * 2400) >> 5);
    glow_add(f, jx, jy, jz, pulse, 0xF5F, GLOW_ROUND);
  }
  /* After victory, townspeople carry lanterns and timber from the old tower to the new cylinder. */
  if (tw.act == ACT_SETTLED){
    for (int k = 0; k < 10; ++k){
      int phase = (g_beats * 3 + k * 256) & 2047;
      int t = phase < 1024 ? phase : 2048 - phase;
      int px = tw.old_x + ((SHELL_X - tw.old_x) >> 10) * t;
      int py = tw.old_y + ((SHELL_Y - tw.old_y) >> 10) * t;
      int pz = land_surface(px, py) + M(2);
      glow_add(f, px, py, pz, 360, k & 1 ? 0x37F : 0xEEE, GLOW_GRAIN);
    }
  }
}

/* All of it, once a picture, whoever asks first. */
void tower_draw(struct Frame* f){
  if ((mission.number && g_giant.who != GIANT_TOWER) || race_active()) return;
  if (!tw.ready || tw.drawn_beat == g_beats) return;
  tw.drawn_beat = g_beats;
  draw_hazards(f);
  int far;
  int seen_body = in_sight(f, tw.x, tw.y, tw.z + M(50), M(160), &far) && far < M(2600);
  int old_far = M(2000);
  int seen_old = tw.shell_left && in_sight(f, tw.old_x, tw.old_y, tw.old_z + M(50), M(150), &old_far) && old_far < M(2600);
  if (!seen_body && !seen_old) return;

  struct Basis body, front;
  tower_bases(&body, &front);
  int lamps = g_time > 3 * 256 + 128 || g_giant.who == GIANT_TOWER ? 31 : 0;
  int flash = g_giant.who == GIANT_TOWER && g_giant.flash > 0 && (g_giant.flash >> 1 & 1);

  /* 1. The 110 m tilted town cylinder (carried, or leaning where abandoned). */
  if (!tw.shell_left && seen_body){
    struct FigureDraw* d = figure_add(f, FIG_TOWER, figure_wave(FIG_TOWER, TOWER_STAND, g_beats / 12), tw.x, tw.y, tw.z);
    basis_apply(d, &body);
    d->lamps = (unsigned)lamps;
    d->shine = 90;
    d->casts = far < M(1100);
  } else if (seen_old){
    struct Basis oldb;
    basis_ypr(&oldb, tw.old_x, tw.old_y, tw.old_z, tw.old_yaw, tw.old_pitch, tw.old_roll);
    struct FigureDraw* d = figure_add(f, FIG_TOWER, figure_wave(FIG_TOWER, TOWER_STAND, g_beats / 16), tw.old_x, tw.old_y, tw.old_z);
    basis_apply(d, &oldb);
    d->lamps = (unsigned)lamps;
    d->shine = 90;
    d->casts = old_far < M(1100);
  }

  /* 2. The flag on the roof, moving with the cylinder's crown. */
  if ((!tw.shell_left && seen_body) || seen_old){
    int top[3];
    tower_top_world(top);
    struct FigureDraw* fl = figure_add(f, FIG_FLAG, (g_beats / 7) % 6, top[0], top[1], top[2] + M(1));
    figure_turn(fl, g_wind.yaw, 0, 0);
    fl->paint = (short)ribbon_colour(2);
    fl->casts = 0;
  }

  if (!seen_body) return;

  /* 3. Small town people waving on the summit when we fly near. */
  if (far < M(750) && !tw.shell_left){
    static short coats[4] = {0x34C, 0x4AE, 0xEEE, 0xB63};
    int top[3];
    tower_top_world(top);
    for (int p = 0; p < 8; ++p){
      int ang = p * 8192 + g_beats * 40;
      int px = top[0] + BYDIR(M(18), fx_cos(ang));
      int py = top[1] + BYDIR(M(18), fx_sin(ang));
      int hop = far < M(320) ? fx_abs(fx_sin(g_beats * 2200 + p * 7000)) * 4 : 0;
      glow_add(f, px, py, top[2] + M(3) + hop, 320, coats[p & 3], GLOW_GRAIN);
    }
  }

  /* 4. Armoured carrier front (or exposed pale-rose soft hind body). */
  int front_fig = tw.soft_mode || (tw.shell_left && tw.act != ACT_SETTLED) ? FIG_TOWER_SOFT : FIG_TOWER_FRONT;
  int front_pose;
  if (front_fig == FIG_TOWER_SOFT){
    int anim = tw.act == ACT_TRIPPED ? TOWER_SOFT_RECOIL : tw.act == ACT_FLEE ? TOWER_SOFT_CRAWL : TOWER_SOFT_CURL;
    front_pose = figure_wave(FIG_TOWER_SOFT, anim, g_beats / 8);
  } else {
    int anim = tw.act == ACT_WARN_SMASH || tw.act == ACT_WARN_SWEEP ? TOWER_FRONT_THREAT : TOWER_FRONT_OUT;
    front_pose = figure_wave(FIG_TOWER_FRONT, anim, g_beats / 12);
  }
  {
    struct FigureDraw* d = figure_add(f, front_fig, front_pose, front.x, front.y, front.z);
    basis_apply(d, &front);
    d->shine = 120;
    if (flash){
      d->look = LOOK_TINTED;
      d->tint = 0xFFF;
      d->much = 190;
    }
    d->casts = far < M(900);
  }

  /* 5. Huge 60 m right claw + lower movable jaw. */
  {
    int at[3], dir[3], pos[3];
    figure_spot(front_fig, front_pose, TOWER_FRONT_TAG_CLAW_R, at, dir);
    basis_point(&front, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), pos);
    struct Basis clawb;
    basis_child(&front, pos[0], pos[1], pos[2], tw.claw_r_yaw, tw.claw_r_pitch, tw.claw_r_roll, &clawb);
    struct FigureDraw* dr = figure_add(f, FIG_TOWER_CLAW_R, figure_first(FIG_TOWER_CLAW_R, TOWER_CLAW_R_OPEN), clawb.x, clawb.y, clawb.z);
    basis_apply(dr, &clawb);
    dr->shine = 130;
    if (tw.act == ACT_WARN_SMASH || tw.act == ACT_WARN_SWEEP || tw.act == ACT_WARN_THROW){
      /* Subtle warm flash on the claw during telegraphs so it reads clearly at 320x240. */
      dr->look = LOOK_TINTED;
      dr->tint = 0x5EF;
      dr->much = (unsigned char)(60 + (tw.abeat * 3 & 95));
    }
    dr->casts = far < M(800);
    figure_spot(FIG_TOWER_CLAW_R, figure_first(FIG_TOWER_CLAW_R, TOWER_CLAW_R_OPEN), TOWER_CLAW_R_TAG_JAW, at, dir);
    basis_point(&clawb, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), pos);
    struct Basis jawb;
    int jaw_p = -DEGREES(4) + (tw.claw_r_jaw * DEGREES(30) >> 8);
    basis_child(&clawb, pos[0], pos[1], pos[2], 0, jaw_p, 0, &jawb);
    struct FigureDraw* dl = figure_add(f, FIG_TOWER_CLAW_R_LO, figure_first(FIG_TOWER_CLAW_R_LO, TOWER_CLAW_R_LO_SHUT), jawb.x, jawb.y, jawb.z);
    basis_apply(dl, &jawb);
    dl->shine = 110;
    dl->casts = 0;
  }

  /* 6. Smaller 28 m left claw. */
  {
    int at[3], dir[3], pos[3];
    figure_spot(front_fig, front_pose, TOWER_FRONT_TAG_CLAW_L, at, dir);
    basis_point(&front, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), pos);
    struct Basis clawb;
    basis_child(&front, pos[0], pos[1], pos[2], tw.claw_l_yaw, tw.claw_l_pitch, 0, &clawb);
    struct FigureDraw* dl = figure_add(f, FIG_TOWER_CLAW_L, figure_first(FIG_TOWER_CLAW_L, TOWER_CLAW_L_OPEN), clawb.x, clawb.y, clawb.z);
    basis_apply(dl, &clawb);
    dl->shine = 110;
    dl->casts = 0;
  }

  /* 7. Six two-bone IK walking legs standing on the actual terrain. */
  if (tw.act == ACT_SETTLED) return;
  for (int k = 0; k < LEG_COUNT; ++k){
    int at[3], dir[3], hip[3], knee[3], foot[3];
    short out_w[3], bend[3];
    figure_spot(front_fig, front_pose, leg_tag[k], at, dir);
    basis_point(&front, FROM_UNITS(at[0]), FROM_UNITS(at[1]), FROM_UNITS(at[2]), hip);
    basis_dir(&front, leg_out[k][0], leg_out[k][1], 0, out_w);
    foot[0] = tw.leg[k].fx;
    foot[1] = tw.leg[k].fy;
    foot[2] = tw.leg[k].fz;
    solve_leg(hip, foot, out_w, knee, bend);
    struct FigureDraw* la = figure_add(f, FIG_TOWER_LEG_A, 0, hip[0], hip[1], hip[2]);
    orient_bone(la, hip, knee, bend);
    la->shine = 110;
    la->casts = far < M(700);
    struct FigureDraw* lb = figure_add(f, FIG_TOWER_LEG_B, 0, knee[0], knee[1], knee[2]);
    orient_bone(lb, knee, foot, bend);
    lb->shine = 110;
    lb->casts = far < M(700);
  }
}
