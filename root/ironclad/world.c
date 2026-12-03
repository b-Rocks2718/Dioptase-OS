#include "ironclad.h"
#include "../crt/string.h"

/*
 * Procedural 3D heightfield terrain, real-time crater deformation, hover-tank
 * & articulated-mech physics, ballistic/parabolic/piercing/homing weapons,
 * tactical Scrap Fabricator, 6 Campaign Sectors + Endless Skirmish, and the
 * multi-part Aegis Leviathan boss dreadnought.
 */

struct Unit g_units[MAX_UNITS];
struct Projectile g_projs[MAX_PROJS];
struct Particle3D g_parts[MAX_PARTICLES];
struct ScrapOrb g_scraps[MAX_SCRAP];
struct PlayerState g_player;

int g_sector_idx;
int g_biome_id;
int g_sky_flash;
int g_heavy_cd;
int g_skirmish_mode;
int g_skirmish_wave;
int g_mission_timer;
int g_mission_state;
int g_objectives_left;
int g_objectives_total;

char g_comms_speaker[16];
char g_comms_text[64];
int g_comms_timer;

int g_ion_active;
int g_ion_timer;
struct Vec3 g_ion_target;

int g_lead_valid;
struct Vec3 g_lead_world;
int g_hull_paint_mat = MAT_PLAYER_HULL;

int g_rail_beam_ttl;
struct Vec3 g_rail_beam_a;
struct Vec3 g_rail_beam_b;
int g_mouse_turn_step;

static unsigned world_rng = 0x9E3779B9u;
static int convoy_spawned;
static int convoy_escaped;
static int reinforcement_timer;
static int unit_gen_counter;
static int comms_priority;

/* Directional sun vector matching render3d.c for smooth heightfield shading. */
#define W_SUN_X 28400
#define W_SUN_Y 48200
#define W_SUN_Z -33800

/* Projectile speeds in 16.16 world units per 60 Hz tick. */
#define SPEED_AUTOCANNON   0x26000  /* 2.375 units/tick */
#define SPEED_ENEMY_PULSE  0x0A800  /* 0.656 units/tick */
#define SPEED_STRIDER_BEAM 0x0F800  /* 0.969 units/tick */
#define SPEED_MISSILE      0x17000  /* 1.437 units/tick */
#define GRAVITY_MORTAR     0x00A80  /* ~0.041 units/tick^2 */
#define GRAVITY_TANK       0x00900  /* hover/jump gravity */

/* Copy bounded ASCII string into fixed-capacity buffer with NUL terminator. */
static void copy_str(char* dst, const char* src, int cap) {
  int i = 0;
  while (src[i] != 0 && i < cap - 1) {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = 0;
}

/* Classify radio speaker urgency so critical briefings are not clobbered. */
static int speaker_prio(const char* s) {
  if (s[0] == 'C' || (s[0] == 'L' && s[1] == 'E')) return 2;
  if (s[0] == 'R' || s[0] == 'E' || s[0] == 'S' || s[0] == 'T') return 1;
  return 0;
}

/* Push an incoming tactical radio transmission onto the top comms banner. */
void world_push_comms(const char* speaker, const char* msg, int duration) {
  int p = speaker_prio(speaker);
  if (g_comms_timer > 60 && p < comms_priority) return;
  copy_str(g_comms_speaker, speaker, 16);
  copy_str(g_comms_text, msg, 64);
  if (duration < 165) duration = 165;
  g_comms_timer = duration;
  comms_priority = p;
}

/* Wrap signed angle difference `target - cur` into [-2048, +2047]. */
static int angle_diff(int target, int cur) {
  int d = (target - cur) & ANGLE_MASK;
  if (d >= ANGLE_HALF) d -= ANGLE_COUNT;
  return d;
}

/* Turn `cur` toward `target` by at most `max_step` angle units. */
static int turn_toward(int cur, int target, int max_step) {
  int d = angle_diff(target, cur);
  if (d > max_step) d = max_step;
  if (d < -max_step) d = -max_step;
  return (cur + d) & ANGLE_MASK;
}

/* Bilinearly interpolated terrain height (16.16) at world (wx, wz). */
int terrain_height_at(int wx, int wz) {
  int gx = wx >> CELL_SHIFT;
  int gz = wz >> CELL_SHIFT;
  int fx = (wx >> (CELL_SHIFT - 8)) & 255;
  int fz = (wz >> (CELL_SHIFT - 8)) & 255;

  int x0 = gx & TERRAIN_MASK;
  int x1 = (gx + 1) & TERRAIN_MASK;
  int z0 = gz & TERRAIN_MASK;
  int z1 = (gz + 1) & TERRAIN_MASK;

  int h00 = (int)g_terrain_h[z0 * TERRAIN_DIM + x0];
  int h10 = (int)g_terrain_h[z0 * TERRAIN_DIM + x1];
  int h01 = (int)g_terrain_h[z1 * TERRAIN_DIM + x0];
  int h11 = (int)g_terrain_h[z1 * TERRAIN_DIM + x1];

  int hx0 = (h00 * (256 - fx) + h10 * fx);
  int hx1 = (h01 * (256 - fx) + h11 * fx);
  return (hx0 * (256 - fz) + hx1 * fz) >> 8;
}

/* Sample unit surface normal (16.16) of the heightfield at world (wx, wz). */
void terrain_normal_at(int wx, int wz, struct Vec3* out_n) {
  int gx = (wx >> CELL_SHIFT) & TERRAIN_MASK;
  int gz = (wz >> CELL_SHIFT) & TERRAIN_MASK;
  int idx = gz * TERRAIN_DIM + gx;
  out_n->x = (int)g_terrain_nx[idx] << 8;
  out_n->z = (int)g_terrain_nz[idx] << 8;
  out_n->y = FIX_ONE;
  vec3_normalize(out_n);
}

/* Recompute central-difference normals and sunlight shades over [cx0..cx1, cz0..cz1]. */
void terrain_recompute_normals(int cx0, int cz0, int cx1, int cz1) {
  for (int cz = cz0; cz <= cz1; ++cz) {
    int iz = cz & TERRAIN_MASK;
    int zm = (cz - 1) & TERRAIN_MASK;
    int zp = (cz + 1) & TERRAIN_MASK;
    for (int cx = cx0; cx <= cx1; ++cx) {
      int ix = cx & TERRAIN_MASK;
      int xm = (cx - 1) & TERRAIN_MASK;
      int xp = (cx + 1) & TERRAIN_MASK;

      /* Height is in 8.8; horizontal span between xm and xp is 2*CELL_UNITS = 8.0 (2048 in 8.8). */
      int dhx = (int)g_terrain_h[iz * TERRAIN_DIM + xp] - (int)g_terrain_h[iz * TERRAIN_DIM + xm];
      int dhz = (int)g_terrain_h[zp * TERRAIN_DIM + ix] - (int)g_terrain_h[zm * TERRAIN_DIM + ix];

      struct Vec3 n;
      n.x = -dhx << 8;
      n.y = 2048 << 8;
      n.z = -dhz << 8;
      vec3_normalize(&n);

      int idx = iz * TERRAIN_DIM + ix;
      g_terrain_nx[idx] = (short)(n.x >> 8);
      g_terrain_nz[idx] = (short)(n.z >> 8);

      int tex = g_terrain_tex[idx];
      int shade;
      if (tex == TTEX_ASH_LAVA || tex == TTEX_ACID_BED) {
        shade = 56;
      } else if (tex == TTEX_CRYSTAL_VEIN) {
        shade = 48;
      } else {
        int ndotl = fixmul(n.x, W_SUN_X) + fixmul(n.y, W_SUN_Y) + fixmul(n.z, W_SUN_Z);
        shade = 26 + ((ndotl * 26) >> 16);
        int h8 = g_terrain_h[idx];
        if (h8 < -256) shade -= 4;
        if (h8 > 1024) shade += 4;
        if (tex == TTEX_SCORCHED) shade -= 8;
        if (shade < 8) shade = 8;
        if (shade > 56) shade = 56;
      }
      g_terrain_light[idx] = (unsigned char)shade;
    }
  }
}

/* Carve a scorched blast crater into the 3D terrain and re-bake local normals. */
void terrain_deform_crater(int wx, int wz, int radius_fix, int depth_fix) {
  int r_cells = (radius_fix >> CELL_SHIFT) + 2;
  int cgx = wx >> CELL_SHIFT;
  int cgz = wz >> CELL_SHIFT;
  int r_units = radius_fix >> 8; /* 8.8 units */
  if (r_units < 64) r_units = 64;
  int r2 = (r_units * r_units) >> 6;
  if (r2 < 1) r2 = 1;
  int depth8 = depth_fix >> 8;

  for (int dz = -r_cells; dz <= r_cells; ++dz) {
    for (int dx = -r_cells; dx <= r_cells; ++dx) {
      int vx = (cgx + dx) << CELL_SHIFT;
      int vz = (cgz + dz) << CELL_SHIFT;
      int ox = (vx - wx) >> 8;
      int oz = (vz - wz) >> 8;
      int d2 = (ox * ox + oz * oz) >> 6;
      if (d2 < r2) {
        int idx = ((cgz + dz) & TERRAIN_MASK) * TERRAIN_DIM + ((cgx + dx) & TERRAIN_MASK);
        int delta = (depth8 * (r2 - d2)) / r2;
        int nh = (int)g_terrain_h[idx] - delta;
        if (nh < -2048) nh = -2048;
        g_terrain_h[idx] = (short)nh;
        if (d2 * 2 < r2 && g_terrain_tex[idx] != TTEX_STEEL_DECK) {
          g_terrain_tex[idx] = TTEX_SCORCHED;
        }
      }
    }
  }
  terrain_recompute_normals(cgx - r_cells - 1, cgz - r_cells - 1,
                            cgx + r_cells + 1, cgz + r_cells + 1);
}

/* Stamp a flat fortress pad with sloped ramps into the heightfield. */
static void stamp_fortress_pad(int cx, int cz, int half_r, int h8, int tex) {
  int ramp = 3;
  for (int dz = -(half_r + ramp); dz <= (half_r + ramp); ++dz) {
    for (int dx = -(half_r + ramp); dx <= (half_r + ramp); ++dx) {
      int ax = dx < 0 ? -dx : dx;
      int az = dz < 0 ? -dz : dz;
      int d = ax > az ? ax : az;
      int idx = ((cz + dz) & TERRAIN_MASK) * TERRAIN_DIM + ((cx + dx) & TERRAIN_MASK);
      if (d <= half_r) {
        g_terrain_h[idx] = (short)h8;
        g_terrain_tex[idx] = (unsigned char)tex;
      } else {
        int t = ((d - half_r) * 256) / (ramp + 1);
        int cur = g_terrain_h[idx];
        g_terrain_h[idx] = (short)(((h8 * (256 - t)) + cur * t) >> 8);
      }
    }
  }
}

/* ---- Particle, Scrap & Entity Spawners ---- */

/* Spawn a 3D volumetric particle, tumbling armor shard, or shockwave ring. */
static void spawn_particle(int kind, struct Vec3 pos, struct Vec3 vel,
                           int size, int ttl,
                           unsigned short inner_col, unsigned short outer_col, int mat) {
  int slot = -1;
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    if (!g_parts[i].active) {
      slot = i;
      break;
    }
  }
  if (slot < 0) slot = (int)(rng_next(&world_rng) % MAX_PARTICLES);

  struct Particle3D* p = &g_parts[slot];
  p->active = 1;
  p->kind = kind;
  p->pos = pos;
  p->vel = vel;
  p->rot_yaw = (int)(rng_next(&world_rng) & ANGLE_MASK);
  p->rot_pitch = (int)(rng_next(&world_rng) & ANGLE_MASK);
  p->size = size;
  p->ttl = ttl;
  p->max_ttl = ttl;
  p->col_inner = inner_col;
  p->col_outer = outer_col;
  p->mat = mat;
}

/* Trigger a multi-layered 3D explosion (fireballs, shockring, sparks, 3D armor plates). */
static void spawn_explosion(struct Vec3 pos, int scale, int hull_mat, bool deform) {
  if (deform) {
    terrain_deform_crater(pos.x, pos.z, scale * 3, (scale * 3) >> 2);
  }

  /* Expanding horizontal shockwave ring */
  struct Vec3 zero_v;
  zero_v.x = 0; zero_v.y = 0; zero_v.z = 0;
  spawn_particle(4, pos, zero_v, scale, 18,
                 RGB12(15, 15, 13), RGB12(15, 8, 2), MAT_WHITE_HOT);

  /* Core fireballs & rising smoke plumes */
  int count = scale > (3 * FIX_ONE) ? 5 : 3;
  for (int i = 0; i < count; ++i) {
    struct Vec3 v;
    v.x = rng_range(&world_rng, -0x5000, 0x5000);
    v.y = rng_range(&world_rng, 0x2000, 0x8000);
    v.z = rng_range(&world_rng, -0x5000, 0x5000);
    spawn_particle(0, pos, v, (scale * 2) / 3, rng_range(&world_rng, 14, 26),
                   RGB12(15, 15, 11), RGB12(15, 6, 1), MAT_PLASMA_AMBER);
  }

  /* Tumbling 3D polyhedral wreckage plates */
  int shards = scale > (3 * FIX_ONE) ? 5 : 2;
  for (int i = 0; i < shards; ++i) {
    struct Vec3 v;
    v.x = rng_range(&world_rng, -0x9000, 0x9000);
    v.y = rng_range(&world_rng, 0x7000, 0x11000);
    v.z = rng_range(&world_rng, -0x9000, 0x9000);
    spawn_particle(3, pos, v, FIX_HALF + (scale >> 3), rng_range(&world_rng, 32, 55),
                   0, 0, hull_mat);
  }
}

/* Drop glowing salvage crystals when an enemy unit is destroyed. */
static void spawn_scrap_drop(struct Vec3 pos, int total_val) {
  int orbs = total_val >= 30 ? 3 : (total_val >= 15 ? 2 : 1);
  int each = total_val / orbs;
  if (each < 5) each = 5;
  for (int n = 0; n < orbs; ++n) {
    for (int i = 0; i < MAX_SCRAP; ++i) {
      if (!g_scraps[i].active) {
        g_scraps[i].active = 1;
        g_scraps[i].pos = pos;
        g_scraps[i].pos.y += FIX_ONE;
        g_scraps[i].vel.x = rng_range(&world_rng, -0x4800, 0x4800);
        g_scraps[i].vel.y = rng_range(&world_rng, 0x6000, 0xB000);
        g_scraps[i].vel.z = rng_range(&world_rng, -0x4800, 0x4800);
        g_scraps[i].value = each;
        g_scraps[i].spin = (int)(rng_next(&world_rng) & ANGLE_MASK);
        g_scraps[i].ttl = 900;
        break;
      }
    }
  }
}

/* Allocate and initialize a 3D unit at world (wx, wz). */
static int spawn_unit(int kind, int team, int wx, int wz, int yaw, int obj_flag) {
  int slot = -1;
  int start = (kind == UNIT_PLAYER) ? 0 : 1;
  for (int i = start; i < MAX_UNITS; ++i) {
    if (g_units[i].kind == UNIT_NONE) {
      slot = i;
      break;
    }
  }
  if (slot < 0) return -1;

  struct Unit* u = &g_units[slot];
  memset(u, 0, sizeof(struct Unit));
  u->kind = kind;
  u->team = team;
  u->spawn_gen = ++unit_gen_counter;
  u->pos.x = wx;
  u->pos.z = wz;
  u->pos.y = terrain_height_at(wx, wz);
  u->yaw = yaw & ANGLE_MASK;
  u->turret_yaw = u->yaw;
  u->objective_flag = obj_flag;
  u->target_idx = -1;
  u->anim_phase = (int)(rng_next(&world_rng) & ANGLE_MASK);
  if (team == TEAM_ENEMY) {
    u->cooldown1 = 80 + (slot & 7) * 15;
    u->cooldown2 = 110 + (slot & 7) * 14;
  }

  switch (kind) {
    case UNIT_PLAYER:
      u->max_hp = 140 + g_player.upg_armor * 30;
      u->max_shield = 80 + g_player.upg_shield * 25;
      u->radius = 2 * FIX_ONE;
      break;
    case UNIT_SCOUT:
      u->max_hp = 42;
      u->max_shield = 15;
      u->radius = (7 * FIX_ONE) >> 2;
      break;
    case UNIT_GOLIATH:
      u->max_hp = 115;
      u->max_shield = 35;
      u->radius = (5 * FIX_ONE) >> 1;
      break;
    case UNIT_STRIDER:
      u->max_hp = 155;
      u->max_shield = 45;
      u->radius = (5 * FIX_ONE) >> 1;
      u->pos.y += 2 * FIX_ONE;
      break;
    case UNIT_GUNSHIP:
      u->max_hp = 60;
      u->max_shield = 20;
      u->radius = 2 * FIX_ONE;
      u->pos.y += 11 * FIX_ONE;
      break;
    case UNIT_TURRET:
    case UNIT_SENTINEL:
      u->max_hp = (kind == UNIT_SENTINEL) ? 95 : 80;
      u->max_shield = (kind == UNIT_SENTINEL) ? 35 : 20;
      u->radius = 2 * FIX_ONE;
      break;
    case UNIT_RADAR:
      u->max_hp = 130;
      u->max_shield = 40;
      u->radius = (5 * FIX_ONE) >> 1;
      break;
    case UNIT_SHIELD_PYLON:
      u->max_hp = 110;
      u->max_shield = 30;
      u->radius = 2 * FIX_ONE;
      break;
    case UNIT_HAULER:
      u->max_hp = 170;
      u->max_shield = 40;
      u->radius = 3 * FIX_ONE;
      break;
    case UNIT_EXTRACTOR:
      u->max_hp = 260;
      u->max_shield = 80;
      u->radius = 3 * FIX_ONE;
      break;
    case UNIT_WINGMAN:
      u->max_hp = 120;
      u->max_shield = 60;
      u->radius = 2 * FIX_ONE;
      break;
    case UNIT_REPAIR_BEACON:
      u->max_hp = 70;
      u->max_shield = 20;
      u->radius = (3 * FIX_ONE) >> 1;
      break;
    case UNIT_BOSS_LEVIATHAN:
      u->max_hp = 520;
      u->max_shield = 160;
      u->radius = 6 * FIX_ONE;
      u->sub_max_hp = 135;
      for (int s = 0; s < 4; ++s) u->sub_hp[s] = u->sub_max_hp;
      u->pos.y += 9 * FIX_ONE;
      break;
    case UNIT_ROCK_SPIRE:
    case UNIT_WARP_GATE:
      u->max_hp = 9999;
      u->radius = (5 * FIX_ONE) >> 1;
      break;
    default:
      u->max_hp = 60;
      u->radius = 2 * FIX_ONE;
      break;
  }
  u->hp = u->max_hp;
  u->shield = u->max_shield;
  return slot;
}

/* Spawn a ballistic, mortar, laser, or homing projectile. */
static int spawn_proj(int kind, int team, int owner, struct Vec3 pos,
                      struct Vec3 vel, int target, int dmg, int splash, int ttl) {
  for (int i = 0; i < MAX_PROJS; ++i) {
    if (g_projs[i].kind == PROJ_NONE) {
      struct Projectile* p = &g_projs[i];
      p->kind = kind;
      p->team = team;
      p->owner_idx = owner;
      p->pos = pos;
      p->vel = vel;
      p->target_idx = target;
      p->damage = dmg;
      p->splash_rad = splash;
      p->ttl = ttl;
      p->smoke_tick = 0;
      return i;
    }
  }
  return -1;
}

/* Check whether an enemy structure is currently protected by an active Shield Pylon. */
static bool unit_has_pylon_invuln(int idx) {
  const struct Unit* u = &g_units[idx];
  if (u->team != TEAM_ENEMY) return false;
  if (u->kind == UNIT_BOSS_LEVIATHAN) {
    /* Leviathan dorsal shield pylon is sub_hp[3] */
    return u->sub_hp[3] > 0;
  }
  if (u->kind != UNIT_RADAR && u->kind != UNIT_TURRET) return false;
  for (int i = 1; i < MAX_UNITS; ++i) {
    if (g_units[i].kind == UNIT_SHIELD_PYLON && g_units[i].hp > 0) {
      int dx = g_units[i].pos.x - u->pos.x;
      int dz = g_units[i].pos.z - u->pos.z;
      if (vec3_len(dx, 0, dz) < 34 * FIX_ONE) return true;
    }
  }
  return false;
}

/* Apply damage to unit `idx` (handling shields, boss subsystems, scrap, and objectives). */
static void damage_unit(int idx, int dmg, struct Vec3 hit_pos, int attacker_idx) {
  struct Unit* u = &g_units[idx];
  if (u->kind == UNIT_NONE || u->kind == UNIT_ROCK_SPIRE || u->kind == UNIT_WARP_GATE) return;

  /* Check boss destructible subsystems first! */
  if (u->kind == UNIT_BOSS_LEVIATHAN) {
    struct Mat3 inv_b;
    struct Mat3 rot_b;
    mat3_from_euler(&rot_b, u->yaw, u->pitch, u->roll);
    mat3_transpose(&inv_b, &rot_b);
    struct Vec3 rel;
    rel.x = hit_pos.x - u->pos.x;
    rel.y = hit_pos.y - u->pos.y;
    rel.z = hit_pos.z - u->pos.z;
    struct Vec3 loc = mat3_mul_vec(&inv_b, rel);

    int sub = -1;
    if (loc.y > (2 * FIX_ONE) && u->sub_hp[3] > 0) sub = 3;         /* Dorsal Shield */
    else if (loc.x < -(2 * FIX_ONE) && u->sub_hp[0] > 0) sub = 0;   /* Left Wing */
    else if (loc.x > (2 * FIX_ONE) && u->sub_hp[1] > 0) sub = 1;    /* Right Wing */
    else if (loc.y < -(FIX_ONE) && u->sub_hp[2] > 0) sub = 2;       /* Belly Mortar */

    if (sub >= 0) {
      u->sub_hp[sub] -= dmg;
      u->sub_flash[sub] = 5;
      if (attacker_idx == 0) g_player.hit_confirm = 10;
      audio_play_sfx(SFX_HULL_HIT);
      if (u->sub_hp[sub] <= 0) {
        u->sub_hp[sub] = 0;
        spawn_explosion(hit_pos, 4 * FIX_ONE, MAT_BOSS_GOLD, false);
        audio_play_sfx(SFX_EXPLODE_LG);
        g_player.score += 400;
        spawn_scrap_drop(hit_pos, 30);
        if (sub == 3) {
          world_push_comms("TAC-AI", "DORSAL SHIELD SHATTERED - HIT LEVIATHAN CORE!", 240);
        } else {
          world_push_comms("TAC-AI", "LEVIATHAN WEAPON POD DESTROYED!", 180);
        }
      }
      return;
    }
  }

  /* Pylon-protected structures deflect hull damage until their pylon falls */
  if (unit_has_pylon_invuln(idx)) {
    u->hit_flash = 2;
    if (attacker_idx == 0) {
      g_player.hit_confirm = -8;
      if (g_comms_timer <= 0) {
        world_push_comms("TAC-AI",
                         u->kind == UNIT_BOSS_LEVIATHAN
                             ? "SHIELD ACTIVE - AIM HIGH AT TOP SHIELD GEN!"
                             : "TARGET SHIELDED - DESTROY SHIELD PYLON FIRST!",
                         200);
      }
    }
    audio_play_sfx(SFX_SHIELD_HIT);
    struct Vec3 zero_v;
    zero_v.x = 0; zero_v.y = 0; zero_v.z = 0;
    spawn_particle(2, hit_pos, zero_v, FIX_ONE, 10,
                   RGB12(15, 15, 15), RGB12(4, 11, 15), MAT_SHIELD_BLUE);
    return;
  }

  if (idx == 0 && attacker_idx >= 0 && g_units[attacker_idx].kind != UNIT_NONE) {
    g_player.hurt_dir_yaw = iatan2(g_units[attacker_idx].pos.x - u->pos.x,
                                   g_units[attacker_idx].pos.z - u->pos.z);
  }
  if (idx != 0 && u->team == TEAM_ENEMY && attacker_idx == 0) {
    g_player.hit_confirm = 10;
  }

  u->shield_delay = 150;
  if (u->shield > 0) {
    int absorb = dmg <= u->shield ? dmg : u->shield;
    u->shield -= absorb;
    dmg -= absorb;
    if (idx == 0) {
      if (g_player.hurt_flash < 6) g_player.hurt_flash = 6;
      audio_play_sfx(SFX_SHIELD_HIT);
    }
  }

  if (dmg > 0) {
    u->hp -= dmg;
    u->hit_flash = 5;
    if (idx == 0) {
      g_player.hurt_flash = 12;
      audio_play_sfx(SFX_HULL_HIT);
    }
  }

  if (u->hp <= 0) {
    u->hp = 0;
    int dead_kind = u->kind;
    int dead_team = u->team;
    int was_obj = u->objective_flag;
    struct Vec3 dpos = u->pos;
    u->kind = UNIT_NONE;

    bool big = (dead_kind == UNIT_GOLIATH || dead_kind == UNIT_STRIDER ||
                dead_kind == UNIT_RADAR || dead_kind == UNIT_BOSS_LEVIATHAN ||
                dead_kind == UNIT_HAULER || dead_kind == UNIT_EXTRACTOR);
    spawn_explosion(dpos, big ? (4 * FIX_ONE) : (2 * FIX_ONE),
                    dead_team == TEAM_ENEMY ? MAT_ENEMY_CRIMSON : MAT_ALLY_COBALT,
                    dpos.y <= terrain_height_at(dpos.x, dpos.z) + 3 * FIX_ONE);
    audio_play_sfx(big ? SFX_EXPLODE_LG : SFX_EXPLODE_SM);

    if (dead_team == TEAM_ENEMY) {
      g_player.kills++;
      int pts = 100;
      int scrap = 12;
      if (dead_kind == UNIT_GOLIATH)        { pts = 250; scrap = 22; }
      else if (dead_kind == UNIT_STRIDER)   { pts = 350; scrap = 28; }
      else if (dead_kind == UNIT_GUNSHIP)   { pts = 180; scrap = 16; }
      else if (dead_kind == UNIT_RADAR)     { pts = 400; scrap = 30; }
      else if (dead_kind == UNIT_HAULER)    { pts = 500; scrap = 35; }
      else if (dead_kind == UNIT_SHIELD_PYLON) { pts = 300; scrap = 25; }
      else if (dead_kind == UNIT_BOSS_LEVIATHAN) { pts = 2500; scrap = 80; }
      g_player.score += pts;
      spawn_scrap_drop(dpos, scrap);

      if (was_obj && g_objectives_left > 0) {
        g_objectives_left--;
        if (dead_kind == UNIT_SHIELD_PYLON) {
          world_push_comms("COMMAND", "SHIELD PYLON DOWN - CITADEL BARRIER WEAKENING!", 200);
        } else if (g_objectives_left > 0) {
          world_push_comms("COMMAND", "PRIMARY TARGET DESTROYED!", 190);
        }
      }
    } else if (idx == 0) {
      g_mission_state = 2; /* Player destroyed */
      world_push_comms("COMMAND", "IRONCLAD RIG CRITICAL FAILURE - EJECTING!", 240);
    } else if (dead_kind == UNIT_EXTRACTOR) {
      g_mission_state = 2; /* Allied extractor lost */
      world_push_comms("EXTRACTOR", "EXTRACTOR CORE BREACHED - SECTOR LOST!", 240);
    }
  }
}

/* Apply radial splash damage around `center` to enemies (and light self-knock). */
static void apply_splash_damage(struct Vec3 center, int radius, int max_dmg, int team, int owner) {
  for (int i = 0; i < MAX_UNITS; ++i) {
    struct Unit* u = &g_units[i];
    if (u->kind == UNIT_NONE) continue;
    if (u->team == team && i != 0) continue;

    int d = vec3_len(u->pos.x - center.x, u->pos.y - center.y, u->pos.z - center.z);
    int lim = radius + u->radius;
    if (d < lim) {
      int dmg = (max_dmg * (lim - d)) / (lim > 0 ? lim : 1);
      if (i == 0 && team == TEAM_ALLY) dmg >>= 2; /* quarter self-splash */
      if (dmg > 1) damage_unit(i, dmg, u->pos, owner);
    }
  }
}

/* ---- Procedural Terrain & 6-Sector Campaign Generator ---- */

/* Generate terrain heightfield, textures, landmarks, and units for a sector. */
void world_generate_sector(int sector_idx, int biome_override, unsigned seed, bool attract) {
  world_rng = seed != 0 ? seed : (0xA53C9E11u + (unsigned)sector_idx * 0x1F3D5B79u);
  g_sector_idx = sector_idx;
  g_biome_id = biome_override >= 0 ? biome_override : (sector_idx % 6);
  g_sky_flash = 0;
  g_heavy_cd = 0;
  g_mission_timer = 0;
  g_mission_state = 0;
  g_objectives_left = 0;
  g_objectives_total = 0;
  g_ion_active = 0;
  g_ion_timer = 0;
  g_rail_beam_ttl = 0;
  g_comms_timer = 0;
  comms_priority = 0;
  g_mouse_turn_step = 0;
  convoy_spawned = 0;
  convoy_escaped = 0;
  reinforcement_timer = 300;

  memset(g_units, 0, sizeof(g_units));
  memset(g_projs, 0, sizeof(g_projs));
  memset(g_parts, 0, sizeof(g_parts));
  memset(g_scraps, 0, sizeof(g_scraps));

  /* 1. Synthesize multi-harmonic 64x64 periodic terrain heightfield (8.8 heights) */
  int p1 = (int)(rng_next(&world_rng) & ANGLE_MASK);
  int p2 = (int)(rng_next(&world_rng) & ANGLE_MASK);
  int p3 = (int)(rng_next(&world_rng) & ANGLE_MASK);

  for (int gz = 0; gz < TERRAIN_DIM; ++gz) {
    for (int gx = 0; gx < TERRAIN_DIM; ++gx) {
      /* Periodic harmonics across 64 cells (4096 / 64 = 64 angle units/cell) */
      int a1 = (gx * 64 + p1) & ANGLE_MASK;
      int b1 = (gz * 64 + p2) & ANGLE_MASK;
      int a2 = (gx * 128 + gz * 64 + p3) & ANGLE_MASK;
      int a3 = (gx * 192 - gz * 192 + p1) & ANGLE_MASK;

      int h = (isin(a1) >> 6) + (icos(b1) >> 6) + (isin(a2) >> 7) + (icos(a3) >> 8);
      /* Distance from central arena (32, 32) raises natural mountain rim near border */
      int dx = gx - 32;
      int dz = gz - 32;
      int r2 = dx * dx + dz * dz;
      if (r2 > 480) {
        h += (r2 - 480) * 3;
        if (h > 2600) h = 2600;
      }

      /* Ashfall Rift canyon road along X near Z=32 */
      if (g_biome_id == BIOME_ASHFALL && (dz >= -3 && dz <= 3)) {
        h = (h >> 2) - 180;
      }
      /* Sunken Caldera central basin */
      if (g_biome_id == BIOME_CALDERA && r2 < 160) {
        h = (h >> 2) - 340;
      }

      int idx = gz * TERRAIN_DIM + gx;
      g_terrain_h[idx] = (short)h;

      /* Assign biome-appropriate surface micro-texture */
      unsigned char tex = TTEX_MOSS_ROCK;
      if (h > 1150) {
        tex = (g_biome_id == BIOME_FROSTBITE) ? TTEX_GLACIER_ICE : TTEX_BASALT;
      } else if (h < -220) {
        if (g_biome_id == BIOME_ASHFALL || g_biome_id == BIOME_CITADEL) tex = TTEX_ASH_LAVA;
        else if (g_biome_id == BIOME_CALDERA) tex = TTEX_ACID_BED;
        else if (g_biome_id == BIOME_FROSTBITE) tex = TTEX_GLACIER_ICE;
        else tex = TTEX_CRYSTAL_VEIN;
      } else if (((gx * 7 + gz * 13) & 31) == 0) {
        tex = TTEX_CRYSTAL_VEIN;
      }
      g_terrain_tex[idx] = tex;
    }
  }

  /* 2. Stamp flat tactical fortress pads & player drop zone */
  int home_cx = 32;
  int home_cz = 16;
  stamp_fortress_pad(home_cx, home_cz, 2, 120, TTEX_STEEL_DECK);

  if (sector_idx == 0 || g_skirmish_mode || attract) {
    stamp_fortress_pad(30, 34, 2, 240, TTEX_STEEL_DECK);
    stamp_fortress_pad(42, 40, 2, 280, TTEX_STEEL_DECK);
    stamp_fortress_pad(32, 48, 3, 420, TTEX_STEEL_DECK);
  } else if (sector_idx == 1) {
    stamp_fortress_pad(12, 32, 2, -120, TTEX_STEEL_DECK);
    stamp_fortress_pad(52, 32, 2, -120, TTEX_STEEL_DECK);
  } else if (sector_idx == 2) {
    stamp_fortress_pad(32, 32, 4, 240, TTEX_STEEL_DECK);
  } else if (sector_idx == 3) {
    stamp_fortress_pad(32, 42, 4, 520, TTEX_STEEL_DECK);
    stamp_fortress_pad(20, 36, 2, 220, TTEX_STEEL_DECK);
    stamp_fortress_pad(44, 36, 2, 220, TTEX_STEEL_DECK);
    stamp_fortress_pad(32, 52, 2, 320, TTEX_STEEL_DECK);
  } else if (sector_idx == 4) {
    stamp_fortress_pad(22, 34, 2, -180, TTEX_STEEL_DECK);
    stamp_fortress_pad(42, 34, 2, -180, TTEX_STEEL_DECK);
    stamp_fortress_pad(32, 46, 3, 180, TTEX_STEEL_DECK);
  } else {
    stamp_fortress_pad(32, 38, 5, 320, TTEX_STEEL_DECK);
  }

  terrain_recompute_normals(0, 0, TERRAIN_DIM - 1, TERRAIN_DIM - 1);

  /* 3. Scatter natural Dioptase crystal spires around terrain ridges */
  for (int i = 0; i < 8; ++i) {
    int cx = rng_range(&world_rng, 14, 50);
    int cz = rng_range(&world_rng, 14, 52);
    if ((cx - home_cx) * (cx - home_cx) + (cz - home_cz) * (cz - home_cz) < 25) continue;
    int idx = cz * TERRAIN_DIM + cx;
    if (g_terrain_tex[idx] == TTEX_STEEL_DECK) continue;
    spawn_unit(UNIT_ROCK_SPIRE, TEAM_NEUTRAL, cx << CELL_SHIFT, cz << CELL_SHIFT,
               rng_range(&world_rng, 0, 4095), 0);
  }

  /* 4. Spawn Player Hover-Tank at Drop Pad */
  int player_z = (sector_idx == 2) ? (26 << CELL_SHIFT) : (home_cz << CELL_SHIFT);
  g_player.unit_idx = spawn_unit(UNIT_PLAYER, TEAM_ALLY, home_cx << CELL_SHIFT, player_z, 0, 0);
  g_player.heat = 0;
  g_player.overheated = 0;
  g_player.boost_fuel = 1000;
  g_player.jump_cd = 0;
  g_player.hurt_flash = 0;
  g_player.hit_confirm = 0;
  g_player.lock_count = 0;
  for (int i = 0; i < 4; ++i) {
    g_player.lock_targets[i] = -1;
    g_player.lock_gens[i] = 0;
    g_player.lock_progress[i] = 0;
  }
  if (g_player.scrap < 40) g_player.scrap = 40;

  /* 5. Populate Mission Entities */
  if (attract) {
    /* Dramatic live battle for the Title Screen attract mode! */
    spawn_unit(UNIT_WINGMAN, TEAM_ALLY, (home_cx - 3) << CELL_SHIFT, (home_cz + 3) << CELL_SHIFT, 0, 0);
    spawn_unit(UNIT_WINGMAN, TEAM_ALLY, (home_cx + 3) << CELL_SHIFT, (home_cz + 3) << CELL_SHIFT, 0, 0);
    spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 26 << CELL_SHIFT, 30 << CELL_SHIFT, ANGLE_HALF, 0);
    spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 38 << CELL_SHIFT, 31 << CELL_SHIFT, ANGLE_HALF, 0);
    spawn_unit(UNIT_GOLIATH, TEAM_ENEMY, 30 << CELL_SHIFT, 36 << CELL_SHIFT, ANGLE_HALF, 1);
    spawn_unit(UNIT_STRIDER, TEAM_ENEMY, 35 << CELL_SHIFT, 38 << CELL_SHIFT, ANGLE_HALF, 1);
    spawn_unit(UNIT_GUNSHIP, TEAM_ENEMY, 32 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 0);
    spawn_unit(UNIT_RADAR, TEAM_ENEMY, 32 << CELL_SHIFT, 48 << CELL_SHIFT, 0, 1);
    g_objectives_left = 3;
    g_objectives_total = 3;
    return;
  }

  if (g_skirmish_mode) {
    g_skirmish_wave = 1;
    g_objectives_left = 4;
    g_objectives_total = 4;
    spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 24 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 1);
    spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 40 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 1);
    spawn_unit(UNIT_GOLIATH, TEAM_ENEMY, 32 << CELL_SHIFT, 40 << CELL_SHIFT, ANGLE_HALF, 1);
    spawn_unit(UNIT_GUNSHIP, TEAM_ENEMY, 32 << CELL_SHIFT, 44 << CELL_SHIFT, ANGLE_HALF, 1);
    world_push_comms("SKIRMISH", "WAVE 1 INBOUND - ELIMINATE ALL HOSTILES!", 260);
    return;
  }

  switch (sector_idx) {
    case 0: /* Sector 1: Emerald Basin -- Destroy 3 Radar Relays */
      spawn_unit(UNIT_WINGMAN, TEAM_ALLY, (home_cx + 3) << CELL_SHIFT, (home_cz + 2) << CELL_SHIFT, 0, 0);
      spawn_unit(UNIT_RADAR, TEAM_ENEMY, 30 << CELL_SHIFT, 34 << CELL_SHIFT, 0, 1);
      spawn_unit(UNIT_RADAR, TEAM_ENEMY, 42 << CELL_SHIFT, 40 << CELL_SHIFT, 0, 1);
      spawn_unit(UNIT_RADAR, TEAM_ENEMY, 32 << CELL_SHIFT, 48 << CELL_SHIFT, 0, 1);
      spawn_unit(UNIT_TURRET, TEAM_ENEMY, 27 << CELL_SHIFT, 35 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_TURRET, TEAM_ENEMY, 40 << CELL_SHIFT, 38 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 24 << CELL_SHIFT, 31 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 38 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_GOLIATH, TEAM_ENEMY, 32 << CELL_SHIFT, 44 << CELL_SHIFT, ANGLE_HALF, 0);
      g_objectives_left = 3;
      g_objectives_total = 3;
      world_push_comms("COMMAND", "DESTROY ALL 3 CRIMSON RADAR RELAYS AHEAD!", 300);
      break;

    case 1: /* Sector 2: Ashfall Rift -- Intercept 4 Armored Supply Haulers */
      spawn_unit(UNIT_WARP_GATE, TEAM_NEUTRAL, 52 << CELL_SHIFT, 32 << CELL_SHIFT, ANGLE_QUARTER, 0);
      spawn_unit(UNIT_HAULER, TEAM_ENEMY, 14 << CELL_SHIFT, 32 << CELL_SHIFT, ANGLE_QUARTER, 1);
      spawn_unit(UNIT_HAULER, TEAM_ENEMY, 22 << CELL_SHIFT, 32 << CELL_SHIFT, ANGLE_QUARTER, 1);
      convoy_spawned = 2;
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 18 << CELL_SHIFT, 29 << CELL_SHIFT, ANGLE_QUARTER, 0);
      spawn_unit(UNIT_GOLIATH, TEAM_ENEMY, 26 << CELL_SHIFT, 35 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_GUNSHIP, TEAM_ENEMY, 30 << CELL_SHIFT, 32 << CELL_SHIFT, ANGLE_HALF, 0);
      g_objectives_left = 4;
      g_objectives_total = 4;
      world_push_comms("COMMAND", "INTERCEPT ALL 4 CONVOY HAULERS BEFORE WARP GATE!", 300);
      break;

    case 2: /* Sector 3: Frostbite Ridge -- Defend Allied Crystal Extractor for 75s */
      spawn_unit(UNIT_EXTRACTOR, TEAM_ALLY, 32 << CELL_SHIFT, 32 << CELL_SHIFT, 0, 0);
      spawn_unit(UNIT_SENTINEL, TEAM_ALLY, 29 << CELL_SHIFT, 35 << CELL_SHIFT, 0, 0);
      spawn_unit(UNIT_SENTINEL, TEAM_ALLY, 35 << CELL_SHIFT, 35 << CELL_SHIFT, 0, 0);
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 22 << CELL_SHIFT, 44 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 42 << CELL_SHIFT, 44 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_STRIDER, TEAM_ENEMY, 32 << CELL_SHIFT, 48 << CELL_SHIFT, ANGLE_HALF, 0);
      g_objectives_left = 75; /* seconds remaining */
      g_objectives_total = 75;
      world_push_comms("EXTRACTOR", "DEFEND EXTRACTOR 75s - Z/X/C/B DEPLOY SCRAP!", 300);
      break;

    case 3: /* Sector 4: Obsidian Night -- Shatter 3 Shield Pylons & Citadel Core */
      spawn_unit(UNIT_SHIELD_PYLON, TEAM_ENEMY, 20 << CELL_SHIFT, 36 << CELL_SHIFT, 0, 1);
      spawn_unit(UNIT_SHIELD_PYLON, TEAM_ENEMY, 44 << CELL_SHIFT, 36 << CELL_SHIFT, 0, 1);
      spawn_unit(UNIT_SHIELD_PYLON, TEAM_ENEMY, 32 << CELL_SHIFT, 52 << CELL_SHIFT, 0, 1);
      spawn_unit(UNIT_RADAR, TEAM_ENEMY, 32 << CELL_SHIFT, 42 << CELL_SHIFT, 0, 1);
      spawn_unit(UNIT_TURRET, TEAM_ENEMY, 29 << CELL_SHIFT, 40 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_TURRET, TEAM_ENEMY, 35 << CELL_SHIFT, 40 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_STRIDER, TEAM_ENEMY, 26 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_GUNSHIP, TEAM_ENEMY, 38 << CELL_SHIFT, 38 << CELL_SHIFT, ANGLE_HALF, 0);
      g_objectives_left = 4;
      g_objectives_total = 4;
      world_push_comms("COMMAND", "SHATTER 3 SHIELD PYLONS TO EXPOSE CITADEL CORE!", 300);
      break;

    case 4: /* Sector 5: Sunken Caldera -- Eliminate the Mantis Strider Battalion */
      spawn_unit(UNIT_WINGMAN, TEAM_ALLY, (home_cx - 3) << CELL_SHIFT, (home_cz + 2) << CELL_SHIFT, 0, 0);
      spawn_unit(UNIT_STRIDER, TEAM_ENEMY, 22 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 1);
      spawn_unit(UNIT_STRIDER, TEAM_ENEMY, 42 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 1);
      spawn_unit(UNIT_STRIDER, TEAM_ENEMY, 32 << CELL_SHIFT, 46 << CELL_SHIFT, ANGLE_HALF, 1);
      spawn_unit(UNIT_GOLIATH, TEAM_ENEMY, 28 << CELL_SHIFT, 40 << CELL_SHIFT, ANGLE_HALF, 1);
      spawn_unit(UNIT_GUNSHIP, TEAM_ENEMY, 24 << CELL_SHIFT, 42 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_GUNSHIP, TEAM_ENEMY, 40 << CELL_SHIFT, 42 << CELL_SHIFT, ANGLE_HALF, 0);
      g_objectives_left = 4;
      g_objectives_total = 4;
      world_push_comms("COMMAND", "SUNKEN CALDERA - CRUSH THE STRIDER BATTALION!", 300);
      break;

    default: /* Sector 6: The Iron Citadel -- Boss Dreadnought AEGIS LEVIATHAN */
      spawn_unit(UNIT_WINGMAN, TEAM_ALLY, (home_cx - 4) << CELL_SHIFT, (home_cz + 2) << CELL_SHIFT, 0, 0);
      spawn_unit(UNIT_WINGMAN, TEAM_ALLY, (home_cx + 4) << CELL_SHIFT, (home_cz + 2) << CELL_SHIFT, 0, 0);
      spawn_unit(UNIT_BOSS_LEVIATHAN, TEAM_ENEMY, 32 << CELL_SHIFT, 42 << CELL_SHIFT, ANGLE_HALF, 1);
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 24 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 0);
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 40 << CELL_SHIFT, 34 << CELL_SHIFT, ANGLE_HALF, 0);
      g_objectives_left = 1;
      g_objectives_total = 1;
      world_push_comms("LEVIATHAN", "AEGIS LEVIATHAN! DESTROY TOP SHIELD GEN FIRST!", 320);
      break;
  }
}

/* ---- Reticle Raycast, Ballistic Lead & Multi-Lock Tracker ---- */

/* Update 3D aim point under the 640x480 reticle, target hover, and lead pip. */
void world_update_reticle_aim(const struct Camera* cam) {
  struct Vec3 ray = render3d_unproject_ray(cam, g_player.ret_x, g_player.ret_y);

  /* Start terrain raymarch forward of the player chassis in chase camera */
  int start_step = 2;
  if (g_units[0].kind == UNIT_PLAYER) {
    int cd = vec3_len(g_units[0].pos.x - cam->pos.x, 0, g_units[0].pos.z - cam->pos.z) >> 16;
    if (cd > 4) start_step = cd + 3;
  }

  /* Raymarch terrain intersection up to 96 units with 4-step bisection refinement */
  struct Vec3 hit;
  hit.x = cam->pos.x;
  hit.y = cam->pos.y;
  hit.z = cam->pos.z;
  bool hit_ground = false;
  for (int step = start_step; step <= 96; step += 2) {
    struct Vec3 p;
    p.x = cam->pos.x + ray.x * step;
    p.y = cam->pos.y + ray.y * step;
    p.z = cam->pos.z + ray.z * step;
    int th = terrain_height_at(p.x, p.z);
    if (p.y <= th) {
      int lo = (step - 2) * FIX_ONE;
      int hi = step * FIX_ONE;
      for (int b = 0; b < 4; ++b) {
        int mid = (lo + hi) >> 1;
        int mx = cam->pos.x + fixmul(ray.x, mid);
        int my = cam->pos.y + fixmul(ray.y, mid);
        int mz = cam->pos.z + fixmul(ray.z, mid);
        if (my <= terrain_height_at(mx, mz)) hi = mid;
        else lo = mid;
      }
      hit.x = cam->pos.x + fixmul(ray.x, hi);
      hit.z = cam->pos.z + fixmul(ray.z, hi);
      hit.y = terrain_height_at(hit.x, hit.z);
      hit_ground = true;
      break;
    }
  }
  if (!hit_ground) {
    hit.x = cam->pos.x + ray.x * 72;
    hit.y = cam->pos.y + ray.y * 72;
    hit.z = cam->pos.z + ray.z * 72;
  }
  g_player.aim_world = hit;

  /* Find enemy unit closest to reticle ray (cone pick) */
  int best_u = -1;
  int best_px2 = 46 * 46;
  for (int i = 1; i < MAX_UNITS; ++i) {
    struct Unit* u = &g_units[i];
    if (u->kind == UNIT_NONE || u->team != TEAM_ENEMY) continue;
    struct Vec3 center = u->pos;
    center.y += (u->kind == UNIT_BOSS_LEVIATHAN && u->sub_hp[3] > 0)
                    ? ((9 * FIX_ONE) >> 1)
                    : FIX_ONE;
    int sx, sy, vz;
    if (render3d_project_point(cam, center, &sx, &sy, &vz)) {
      int dx = sx - g_player.ret_x;
      int dy = sy - g_player.ret_y;
      int d2 = dx * dx + dy * dy;
      if (d2 < best_px2) {
        best_px2 = d2;
        best_u = i;
      }
    }
  }
  g_player.hovered_unit = best_u;

  /* Snap aim_world to hovered airborne/ground enemy when using direct weapons */
  if (best_u >= 0 && g_player.heavy_weap != HWEAP_MORTAR) {
    struct Unit* bu = &g_units[best_u];
    g_player.aim_world = bu->pos;
    g_player.aim_world.y += (bu->kind == UNIT_BOSS_LEVIATHAN && bu->sub_hp[3] > 0)
                                ? ((9 * FIX_ONE) >> 1)
                                : FIX_ONE;
  }

  /* Compute first-order ballistic lead indicator measured from player tank */
  g_lead_valid = 0;
  int lead_u = best_u;
  if (lead_u < 0) {
    int near_d = 60 * FIX_ONE;
    for (int i = 1; i < MAX_UNITS; ++i) {
      if (g_units[i].kind == UNIT_NONE || g_units[i].team != TEAM_ENEMY) continue;
      int sx, sy, vz;
      if (render3d_project_point(cam, g_units[i].pos, &sx, &sy, &vz) && vz < near_d) {
        if (sx > 80 && sx < 560 && sy > 20 && sy < 380) {
          near_d = vz;
          lead_u = i;
        }
      }
    }
  }

  if (lead_u >= 0) {
    const struct Unit* tu = &g_units[lead_u];
    int ox_p = (g_units[0].kind == UNIT_PLAYER) ? g_units[0].pos.x : cam->pos.x;
    int oy_p = (g_units[0].kind == UNIT_PLAYER) ? g_units[0].pos.y : cam->pos.y;
    int oz_p = (g_units[0].kind == UNIT_PLAYER) ? g_units[0].pos.z : cam->pos.z;
    int dist = vec3_len(tu->pos.x - ox_p, tu->pos.y - oy_p, tu->pos.z - oz_p);
    int tof = dist / SPEED_AUTOCANNON;
    int anchor_off = (tu->kind == UNIT_BOSS_LEVIATHAN && tu->sub_hp[3] > 0)
                         ? ((9 * FIX_ONE) >> 1)
                         : FIX_ONE;
    g_lead_world.x = tu->pos.x + tu->vel.x * tof;
    g_lead_world.y = tu->pos.y + anchor_off + tu->vel.y * tof;
    g_lead_world.z = tu->pos.z + tu->vel.z * tof;
    g_lead_valid = 1;
  }
}

/* ---- Tactical Scrap Fabricator & Wingman Orders ---- */

/* Execute player Scrap Fabricator deployment or wingman command action. */
void world_trigger_action(int action_id) {
  struct Unit* pl = &g_units[0];
  if (pl->kind != UNIT_PLAYER) return;

  int fwd_x = isin(pl->yaw);
  int fwd_z = icos(pl->yaw);
  int drop_x = pl->pos.x + fwd_x * 6;
  int drop_z = pl->pos.z + fwd_z * 6;

  switch (action_id) {
    case ACT_DEPLOY_BEACON:
      if (g_player.scrap < COST_BEACON) {
        world_push_comms("FABRICATOR", "NEED 25 SCRAP FOR REPAIR BEACON!", 90);
        return;
      }
      if (spawn_unit(UNIT_REPAIR_BEACON, TEAM_ALLY, drop_x, drop_z, 0, 0) >= 0) {
        g_player.scrap -= COST_BEACON;
        audio_play_sfx(SFX_DEPLOY);
        world_push_comms("FABRICATOR", "REPAIR & COOLING BEACON DEPLOYED!", 120);
      }
      break;

    case ACT_DEPLOY_SENTINEL:
      if (g_player.scrap < COST_SENTINEL) {
        world_push_comms("FABRICATOR", "NEED 35 SCRAP FOR SENTINEL TURRET!", 90);
        return;
      }
      if (spawn_unit(UNIT_SENTINEL, TEAM_ALLY, drop_x, drop_z, pl->turret_yaw, 0) >= 0) {
        g_player.scrap -= COST_SENTINEL;
        audio_play_sfx(SFX_DEPLOY);
        world_push_comms("FABRICATOR", "SENTINEL AUTO-TURRET ONLINE!", 120);
      }
      break;

    case ACT_DEPLOY_WINGMAN:
      if (g_player.scrap < COST_WINGMAN) {
        world_push_comms("FABRICATOR", "NEED 50 SCRAP FOR LANCER WINGMAN!", 90);
        return;
      }
      if (spawn_unit(UNIT_WINGMAN, TEAM_ALLY, drop_x, drop_z, pl->yaw, 0) >= 0) {
        g_player.scrap -= COST_WINGMAN;
        audio_play_sfx(SFX_DEPLOY);
        world_push_comms("LANCER", "LANCER WINGMAN DROPPED IN -- AWAITING ORDERS!", 140);
      }
      break;

    case ACT_CYCLE_ORDER:
      g_player.wingman_order = (g_player.wingman_order + 1) % 3;
      audio_play_sfx(SFX_UI_SELECT);
      if (g_player.wingman_order == ORDER_ESCORT) {
        world_push_comms("LANCER", "ORDER: ESCORT FORMATION ON COMMANDER!", 110);
      } else if (g_player.wingman_order == ORDER_ATTACK) {
        world_push_comms("LANCER", "ORDER: SEEK AND DESTROY HOSTILES!", 110);
      } else {
        world_push_comms("LANCER", "ORDER: HOLD AND DEFEND POSITION!", 110);
      }
      break;

    case ACT_ORBITAL_ION:
      if (g_ion_active) return;
      if (g_player.scrap < COST_ION) {
        world_push_comms("ORBITAL", "NEED 75 SCRAP FOR ORBITAL ION STRIKE!", 90);
        return;
      }
      g_player.scrap -= COST_ION;
      g_ion_active = 1;
      g_ion_timer = 75;
      g_ion_target = g_player.aim_world;
      audio_play_sfx(SFX_ION_WARN);
      world_push_comms("ORBITAL", "ORBITAL ION CANNON LOCKED -- STAND CLEAR!", 120);
      break;
  }
}

/* ---- Weapons Firing Helpers ---- */

/* Fire twin alternating plasma-tipped Vulcan autocannon bolts from player tank. */
static void player_fire_primary(struct Unit* pl) {
  if (g_player.overheated || pl->cooldown1 > 0) return;

  pl->cooldown1 = 7;
  int heat_add = 40 - g_player.upg_cooling * 6;
  g_player.heat += heat_add;
  if (g_player.heat >= 1000) {
    g_player.heat = 1000;
    g_player.overheated = 1;
    audio_play_sfx(SFX_OVERHEAT);
  } else {
    audio_play_sfx(SFX_CANNON);
  }

  g_player.barrel_toggle ^= 1;
  if (g_player.barrel_toggle) g_player.recoil_r = 6;
  else g_player.recoil_l = 6;

  int side = g_player.barrel_toggle ? 1 : -1;
  int rx = icos(pl->turret_yaw);
  int rz = -isin(pl->turret_yaw);
  int fx = isin(pl->turret_yaw);
  int fz = icos(pl->turret_yaw);

  struct Vec3 muz;
  muz.x = pl->pos.x + (rx >> 2) * side + fx * 2;
  muz.y = pl->pos.y + FIX_ONE + (FIX_ONE >> 2);
  muz.z = pl->pos.z + (rz >> 2) * side + fz * 2;

  struct Vec3 dir;
  dir.x = g_player.aim_world.x - muz.x;
  dir.y = g_player.aim_world.y - muz.y;
  dir.z = g_player.aim_world.z - muz.z;
  vec3_normalize(&dir);
  if (fixmul(dir.x, fx) + fixmul(dir.z, fz) < (FIX_ONE >> 2)) {
    dir.x = fx;
    dir.y = isin(pl->turret_pitch);
    dir.z = fz;
    vec3_normalize(&dir);
  }

  struct Vec3 vel;
  vel.x = fixmul(dir.x, SPEED_AUTOCANNON);
  vel.y = fixmul(dir.y, SPEED_AUTOCANNON);
  vel.z = fixmul(dir.z, SPEED_AUTOCANNON);

  int dmg = 19 + g_player.upg_cannon * 5;
  spawn_proj(PROJ_AUTOCANNON, TEAM_ALLY, 0, muz, vel, -1, dmg, 0, 52);
}

/* Fire the currently selected heavy ordnance (Mortar, Railgun, or Swarm Missiles). */
static void player_fire_heavy(struct Unit* pl) {
  if (g_heavy_cd > 0) return;

  struct Vec3 muz = pl->pos;
  muz.y += (3 * FIX_ONE) >> 1;

  if (g_player.heavy_weap == HWEAP_MORTAR) {
    g_heavy_cd = 48;
    audio_play_sfx(SFX_MORTAR_FIRE);

    int dx = g_player.aim_world.x - muz.x;
    int dy = g_player.aim_world.y - muz.y;
    int dz = g_player.aim_world.z - muz.z;
    int hdist = vec3_len(dx, 0, dz);
    int tof = (hdist >> 15) + 28;
    if (tof < 26) tof = 26;
    if (tof > 72) tof = 72;

    struct Vec3 vel;
    vel.x = dx / tof;
    vel.z = dz / tof;
    vel.y = (dy / tof) + ((GRAVITY_MORTAR * (tof + 1)) >> 1);
    spawn_proj(PROJ_PLASMA_MORTAR, TEAM_ALLY, 0, muz, vel, -1, 72 + g_player.upg_cannon * 12,
               7 * FIX_ONE, tof + 20);
  } else if (g_player.heavy_weap == HWEAP_RAILGUN) {
    g_heavy_cd = 62;
    g_sky_flash = 2;
    audio_play_sfx(SFX_RAILGUN);

    struct Vec3 dir;
    dir.x = g_player.aim_world.x - muz.x;
    dir.y = g_player.aim_world.y - muz.y;
    dir.z = g_player.aim_world.z - muz.z;
    vec3_normalize(&dir);

    int max_len = 84;
    for (int s = 4; s <= 84; s += 2) {
      int px = muz.x + dir.x * s;
      int py = muz.y + dir.y * s;
      int pz = muz.z + dir.z * s;
      if (py <= terrain_height_at(px, pz)) {
        max_len = s;
        break;
      }
    }

    g_rail_beam_a = muz;
    g_rail_beam_b.x = muz.x + dir.x * max_len;
    g_rail_beam_b.y = muz.y + dir.y * max_len;
    g_rail_beam_b.z = muz.z + dir.z * max_len;
    g_rail_beam_ttl = 20;

    /* Instant hitscan piercing ray across enemy hulls before terrain impact */
    int dmg = 88 + g_player.upg_cannon * 16;
    int max_t = max_len * FIX_ONE;
    for (int i = 1; i < MAX_UNITS; ++i) {
      struct Unit* u = &g_units[i];
      if (u->kind == UNIT_NONE || u->team != TEAM_ENEMY) continue;
      int anchor_y = u->pos.y +
          ((u->kind == UNIT_BOSS_LEVIATHAN && u->sub_hp[3] > 0)
               ? ((9 * FIX_ONE) >> 1)
               : FIX_ONE);
      struct Vec3 rel;
      rel.x = u->pos.x - muz.x;
      rel.y = anchor_y - muz.y;
      rel.z = u->pos.z - muz.z;
      int t = fixmul(rel.x, dir.x) + fixmul(rel.y, dir.y) + fixmul(rel.z, dir.z);
      if (t <= 0 || t > max_t) continue;
      struct Vec3 closest;
      closest.x = muz.x + fixmul(dir.x, t);
      closest.y = muz.y + fixmul(dir.y, t);
      closest.z = muz.z + fixmul(dir.z, t);
      int perp = vec3_len(u->pos.x - closest.x, anchor_y - closest.y, u->pos.z - closest.z);
      if (perp <= u->radius + FIX_ONE) {
        damage_unit(i, dmg, closest, 0);
      }
    }
  } else {
    /* HWEAP_SWARM: Launch up to 4 homing missiles at generation-verified targets */
    g_heavy_cd = 56;
    audio_play_sfx(SFX_MISSILE_LAUNCH);
    int count = g_player.lock_count > 0 ? g_player.lock_count : 3;
    for (int m = 0; m < count; ++m) {
      int tgt = -1;
      if (m < g_player.lock_count) {
        int cand = g_player.lock_targets[m];
        if (cand >= 0 && g_units[cand].kind != UNIT_NONE &&
            g_units[cand].spawn_gen == g_player.lock_gens[m]) {
          tgt = cand;
        }
      } else {
        tgt = g_player.hovered_unit;
      }
      int spread = (m - 1) * 140;
      int ang = (pl->turret_yaw + spread) & ANGLE_MASK;
      struct Vec3 vel;
      vel.x = fixmul(isin(ang), SPEED_MISSILE);
      vel.y = 0x6000;
      vel.z = fixmul(icos(ang), SPEED_MISSILE);
      spawn_proj(PROJ_HOMING_MISSILE, TEAM_ALLY, 0, muz, vel, tgt,
                 36 + g_player.upg_cannon * 6, 4 * FIX_ONE, 110);
    }
    g_player.lock_count = 0;
  }
}

/* ---- AI & Physics Simulation Step ---- */

/* Find nearest living hostile target for `u` within `max_dist`. */
static int find_nearest_hostile(const struct Unit* u, int max_dist) {
  int best = -1;
  int best_d = max_dist;
  for (int i = 0; i < MAX_UNITS; ++i) {
    const struct Unit* o = &g_units[i];
    if (o->kind == UNIT_NONE || o->team == TEAM_NEUTRAL || o->team == u->team) continue;
    if (o->kind == UNIT_REPAIR_BEACON) continue;
    int d = vec3_len(o->pos.x - u->pos.x, 0, o->pos.z - u->pos.z);
    /* Sector 3 enemies prioritize the Extractor if reasonably close */
    if (u->team == TEAM_ENEMY && o->kind == UNIT_EXTRACTOR) d = (d * 3) >> 2;
    if (d < best_d) {
      best_d = d;
      best = i;
    }
  }
  return best;
}

/* Keep world X/Z gently inside the central 216x216 playable region. */
static void clamp_arena_pos(struct Vec3* pos) {
  int min_c = 5 << CELL_SHIFT;
  int max_c = 59 << CELL_SHIFT;
  if (pos->x < min_c) pos->x = min_c;
  if (pos->x > max_c) pos->x = max_c;
  if (pos->z < min_c) pos->z = min_c;
  if (pos->z > max_c) pos->z = max_c;
}

/* Step one tick (1/60s) of physics, AI, projectiles, particles, and mission rules. */
static void world_step_one_tick(unsigned input_buttons, int move_fwd, int move_turn,
                                int mouse_turn, bool boost_held, bool jump_pressed,
                                bool attract_ai) {
  g_mission_timer++;
  if (g_sky_flash > 0) g_sky_flash--;
  if (g_heavy_cd > 0) g_heavy_cd--;
  if (g_comms_timer > 0) g_comms_timer--;
  if (g_rail_beam_ttl > 0) g_rail_beam_ttl--;
  if (g_player.hurt_flash > 0) g_player.hurt_flash--;
  if (g_player.hit_confirm > 0) g_player.hit_confirm--;
  else if (g_player.hit_confirm < 0) g_player.hit_confirm++;
  if (g_player.recoil_l > 0) g_player.recoil_l--;
  if (g_player.recoil_r > 0) g_player.recoil_r--;
  if (g_player.jump_cd > 0) g_player.jump_cd--;

  bool enemy_fire_grace = (!attract_ai && g_mission_timer < 120);

  /* Weapon cooling */
  int cool_rate = (g_player.overheated ? 9 : 6) + g_player.upg_cooling * 2;
  g_player.heat -= cool_rate;
  if (g_player.heat <= 0) {
    g_player.heat = 0;
    g_player.overheated = 0;
  }

  /* Orbital Ion Cannon countdown & blast! */
  if (g_ion_active) {
    g_ion_timer--;
    if (g_ion_timer <= 0) {
      g_ion_active = 0;
      g_sky_flash = 6;
      audio_play_sfx(SFX_ION_BLAST);
      spawn_explosion(g_ion_target, 9 * FIX_ONE, MAT_RAIL_CYAN, true);
      apply_splash_damage(g_ion_target, 16 * FIX_ONE, 220, TEAM_ALLY, 0);
      struct Vec3 zero_v;
      zero_v.x = 0; zero_v.y = 0; zero_v.z = 0;
      spawn_particle(5, g_ion_target, zero_v, 3 * FIX_ONE, 28,
                     RGB12(15, 15, 15), RGB12(5, 14, 15), MAT_RAIL_CYAN);
    }
  }

  /* Autonomous AI commander when running behind the Title Screen */
  struct Unit* pl = &g_units[0];
  if (attract_ai && pl->kind == UNIT_PLAYER) {
    pl->hp = pl->max_hp;
    int tgt = find_nearest_hostile(pl, 90 * FIX_ONE);
    if (tgt >= 0) {
      int dx = g_units[tgt].pos.x - pl->pos.x;
      int dz = g_units[tgt].pos.z - pl->pos.z;
      int want_yaw = iatan2(dx, dz);
      int diff = angle_diff(want_yaw, pl->yaw);
      move_turn = diff > 48 ? 1 : (diff < -48 ? -1 : 0);
      int d = vec3_len(dx, 0, dz);
      move_fwd = d > 26 * FIX_ONE ? 1 : (d < 15 * FIX_ONE ? -1 : 0);
      pl->turret_yaw = turn_toward(pl->turret_yaw, want_yaw, 28);
      g_player.aim_world = g_units[tgt].pos;
      g_player.aim_world.y += FIX_ONE;
      if ((g_mission_timer & 7) == 0) input_buttons |= BTN_FIRE_PRI;
      if (g_heavy_cd == 0 && (g_mission_timer % 120) == 0) {
        g_player.heavy_weap = (g_player.heavy_weap + 1) % 3;
        input_buttons |= BTN_FIRE_HEAVY;
      }
    } else {
      move_fwd = 1;
      move_turn = 1;
    }
  }

  /* 1. Step Player Hover-Tank Physics & Weapons */
  if (pl->kind == UNIT_PLAYER) {
    int turn_speed = 13 + g_player.upg_thruster * 2;
    int yaw_step = move_turn * turn_speed + mouse_turn;
    pl->yaw = (pl->yaw + yaw_step) & ANGLE_MASK;
    pl->turret_yaw = (pl->turret_yaw + yaw_step) & ANGLE_MASK;

    bool boosting = boost_held && g_player.boost_fuel > 15;
    if (boosting) {
      g_player.boost_fuel -= 8;
      if (g_player.boost_fuel < 0) g_player.boost_fuel = 0;
    } else if (g_player.boost_fuel < 1000) {
      g_player.boost_fuel += 4;
    }

    int max_spd = (0x4000 + g_player.upg_thruster * 0x0900) * (boosting ? 3 : 2) >> 1;
    int fx = isin(pl->yaw);
    int fz = icos(pl->yaw);
    int rx = icos(pl->yaw);
    int rz = -isin(pl->yaw);

    int strafe = 0;
    if (input_buttons & BTN_STRAFE_L) strafe -= 1;
    if (input_buttons & BTN_STRAFE_R) strafe += 1;

    int accel_x = fixmul(fx, move_fwd * 0x0980) + fixmul(rx, strafe * 0x0780);
    int accel_z = fixmul(fz, move_fwd * 0x0980) + fixmul(rz, strafe * 0x0780);
    pl->vel.x = ((pl->vel.x * 15) >> 4) + accel_x;
    pl->vel.z = ((pl->vel.z * 15) >> 4) + accel_z;

    int hspd = vec3_len(pl->vel.x, 0, pl->vel.z);
    if (hspd > max_spd) {
      pl->vel.x = fixmul(pl->vel.x, fixdiv(max_spd, hspd));
      pl->vel.z = fixmul(pl->vel.z, fixdiv(max_spd, hspd));
    }

    /* Jump-jet vertical impulse */
    if (jump_pressed && g_player.jump_cd == 0) {
      pl->vel.y = 0x10800;
      g_player.jump_cd = 60;
      audio_play_sfx(SFX_JUMP_JET);
    }

    pl->pos.x += pl->vel.x;
    pl->pos.z += pl->vel.z;
    clamp_arena_pos(&pl->pos);

    /* Hover spring suspension & terrain slope alignment */
    int ground_y = terrain_height_at(pl->pos.x, pl->pos.z);
    int hover_target = ground_y + 0x9000; /* 0.56 units hover clearance */
    if (pl->pos.y <= hover_target + 0x6000 && pl->vel.y <= 0x2000) {
      int err = hover_target - pl->pos.y;
      pl->vel.y = ((pl->vel.y * 11) >> 4) + (err >> 2);
    } else {
      pl->vel.y -= GRAVITY_TANK;
    }
    pl->pos.y += pl->vel.y;
    if (pl->pos.y < ground_y + 0x3000) {
      pl->pos.y = ground_y + 0x3000;
      if (pl->vel.y < 0) pl->vel.y = 0;
    }

    /* Smoothly tilt hull pitch & roll to match underlying 3D terrain slope */
    int h_front = terrain_height_at(pl->pos.x + fx * 2, pl->pos.z + fz * 2);
    int h_back  = terrain_height_at(pl->pos.x - fx * 2, pl->pos.z - fz * 2);
    int h_right = terrain_height_at(pl->pos.x + rx * 2, pl->pos.z + rz * 2);
    int h_left  = terrain_height_at(pl->pos.x - rx * 2, pl->pos.z - rz * 2);
    int want_pitch = ((h_front - h_back) >> 10);
    int want_roll  = ((h_left - h_right) >> 10) - move_turn * 10 - strafe * 14;
    if (want_pitch > 180) want_pitch = 180;
    if (want_pitch < -180) want_pitch = -180;
    if (want_roll > 160) want_roll = 160;
    if (want_roll < -160) want_roll = -160;
    pl->pitch += ((want_pitch - pl->pitch) >> 2);
    pl->roll  += ((want_roll - pl->roll) >> 2);

    /* Aim turret yaw & barrel pitch smoothly toward 3D reticle point */
    if (!attract_ai) {
      int aim_dx = g_player.aim_world.x - pl->pos.x;
      int aim_dz = g_player.aim_world.z - pl->pos.z;
      int aim_dy = g_player.aim_world.y - (pl->pos.y + 0x9E00);
      if ((aim_dx | aim_dz) != 0) {
        pl->turret_yaw = turn_toward(pl->turret_yaw, iatan2(aim_dx, aim_dz), 64);
        int hdist = vec3_len(aim_dx, 0, aim_dz);
        int wpitch = iatan2(aim_dy, hdist);
        if (wpitch > ANGLE_HALF) wpitch -= ANGLE_COUNT;
        if (wpitch > 280) wpitch = 280;
        if (wpitch < -220) wpitch = -220;
        pl->turret_pitch = wpitch & ANGLE_MASK;
      }
    }

    /* Update 4-slot Swarm Missile lock-on when Swarm weapon is selected */
    if (g_player.heavy_weap == HWEAP_SWARM && g_player.hovered_unit >= 0) {
      int hu = g_player.hovered_unit;
      int gen = g_units[hu].spawn_gen;
      bool already = false;
      for (int k = 0; k < g_player.lock_count; ++k) {
        if (g_player.lock_targets[k] == hu && g_player.lock_gens[k] == gen) {
          already = true;
          break;
        }
      }
      if (!already && g_player.lock_count < 4) {
        g_player.lock_progress[0]++;
        if (g_player.lock_progress[0] == 8) audio_play_sfx(SFX_LOCK_BEEP);
        if (g_player.lock_progress[0] >= 15) {
          int slot = g_player.lock_count++;
          g_player.lock_targets[slot] = hu;
          g_player.lock_gens[slot] = gen;
          g_player.lock_progress[0] = 0;
          audio_play_sfx(SFX_LOCK_TONE);
        }
      }
    } else {
      g_player.lock_progress[0] = 0;
    }

    if (input_buttons & BTN_FIRE_PRI) player_fire_primary(pl);
    if (input_buttons & BTN_FIRE_HEAVY) player_fire_heavy(pl);
  }

  /* 2. Step All AI Units, Structures, Wingmen, & Leviathan Boss */
  for (int i = 0; i < MAX_UNITS; ++i) {
    struct Unit* u = &g_units[i];
    if (u->kind == UNIT_NONE) continue;

    if (u->cooldown1 > 0) u->cooldown1--;
    if (u->cooldown2 > 0) u->cooldown2--;
    if (u->hit_flash > 0) u->hit_flash--;
    for (int s = 0; s < 4; ++s) {
      if (u->sub_flash[s] > 0) u->sub_flash[s]--;
    }
    if (u->shield_delay > 0) {
      u->shield_delay--;
    } else if (u->shield < u->max_shield && (g_mission_timer & 3) == 0) {
      u->shield++;
    }

    if (i == 0) continue;

    if (u->kind == UNIT_RADAR || u->kind == UNIT_SHIELD_PYLON || u->kind == UNIT_EXTRACTOR) {
      u->anim_phase = (u->anim_phase + 16) & ANGLE_MASK;
      continue;
    }

    if (u->kind == UNIT_REPAIR_BEACON) {
      u->anim_phase = (u->anim_phase + 28) & ANGLE_MASK;
      if ((g_mission_timer % 15) == 0) {
        for (int a = 0; a < MAX_UNITS; ++a) {
          if (g_units[a].kind != UNIT_NONE && g_units[a].team == TEAM_ALLY) {
            int d = vec3_len(g_units[a].pos.x - u->pos.x, 0, g_units[a].pos.z - u->pos.z);
            if (d < 14 * FIX_ONE) {
              if (g_units[a].hp < g_units[a].max_hp) g_units[a].hp += 3;
              if (a == 0 && g_player.heat > 40) g_player.heat -= 40;
            }
          }
        }
      }
      continue;
    }

    if (u->kind == UNIT_TURRET || u->kind == UNIT_SENTINEL) {
      int max_r = (u->kind == UNIT_SENTINEL) ? (50 * FIX_ONE) : (40 * FIX_ONE);
      int tgt = find_nearest_hostile(u, max_r);
      if (tgt >= 0) {
        int dx = g_units[tgt].pos.x - u->pos.x;
        int dz = g_units[tgt].pos.z - u->pos.z;
        int want = iatan2(dx, dz);
        u->turret_yaw = turn_toward(u->turret_yaw, want, 20);
        int ad = angle_diff(want, u->turret_yaw);
        bool can_fire = (u->team == TEAM_ALLY) || !enemy_fire_grace;
        if (can_fire && u->cooldown1 == 0 && ad > -96 && ad < 96) {
          u->cooldown1 = (u->kind == UNIT_SENTINEL) ? 20 : 68;
          struct Vec3 muz = u->pos;
          muz.y += (3 * FIX_ONE) >> 1;
          struct Vec3 dir;
          dir.x = dx;
          dir.y = (g_units[tgt].pos.y + FIX_ONE) - muz.y;
          dir.z = dz;
          vec3_normalize(&dir);
          int spd = (u->kind == UNIT_SENTINEL) ? SPEED_AUTOCANNON : SPEED_ENEMY_PULSE;
          struct Vec3 vel;
          vel.x = fixmul(dir.x, spd);
          vel.y = fixmul(dir.y, spd);
          vel.z = fixmul(dir.z, spd);
          spawn_proj(u->kind == UNIT_SENTINEL ? PROJ_AUTOCANNON : PROJ_ENEMY_PULSE,
                     u->team, i, muz, vel, -1, 8, 0, 75);
        }
      }
      continue;
    }

    if (u->kind == UNIT_HAULER) {
      /* March steadily along the canyon road toward the eastern Warp Gate (X=52) */
      int goal_x = 52 << CELL_SHIFT;
      int goal_z = (32 << CELL_SHIFT) + isin(u->pos.x >> 11) * 3;
      int want = iatan2(goal_x - u->pos.x, goal_z - u->pos.z);
      u->yaw = turn_toward(u->yaw, want, 10);
      u->vel.x = fixmul(isin(u->yaw), 0x1B00);
      u->vel.z = fixmul(icos(u->yaw), 0x1B00);
      u->pos.x += u->vel.x;
      u->pos.z += u->vel.z;
      u->pos.y = terrain_height_at(u->pos.x, u->pos.z);
      if (u->pos.x >= (51 << CELL_SHIFT)) {
        u->kind = UNIT_NONE;
        convoy_escaped++;
        g_mission_state = 2;
        world_push_comms("COMMAND", "CONVOY ESCAPED THROUGH WARP GATE - MISSION FAILED!", 240);
      }
      continue;
    }

    if (u->kind == UNIT_BOSS_LEVIATHAN) {
      u->anim_phase = (u->anim_phase + 10) & ANGLE_MASK;
      int orbit_ang = (g_mission_timer * 2) & ANGLE_MASK;
      int goal_x = (32 << CELL_SHIFT) + icos(orbit_ang) * 24;
      int goal_z = (38 << CELL_SHIFT) + isin(orbit_ang) * 16;
      int want = iatan2(pl->pos.x - u->pos.x, pl->pos.z - u->pos.z);
      u->yaw = turn_toward(u->yaw, want, 7);
      u->vel.x = (goal_x - u->pos.x) >> 7;
      u->vel.z = (goal_z - u->pos.z) >> 7;
      u->pos.x += u->vel.x;
      u->pos.z += u->vel.z;
      int gh = terrain_height_at(u->pos.x, u->pos.z);
      u->pos.y = gh + 9 * FIX_ONE + (isin(u->anim_phase) * 3 >> 1);
      u->roll = isin(orbit_ang) >> 10;

      /* Wing pulse cannons (sub_hp[0], sub_hp[1]) */
      if (!enemy_fire_grace && u->cooldown1 == 0 &&
          (u->sub_hp[0] > 0 || u->sub_hp[1] > 0)) {
        u->cooldown1 = 50;
        for (int s = 0; s < 2; ++s) {
          if (u->sub_hp[s] <= 0) continue;
          int side = (s == 0) ? -4 : 4;
          struct Vec3 muz = u->pos;
          muz.x += icos(u->yaw) * side;
          muz.z -= isin(u->yaw) * side;
          struct Vec3 dir;
          dir.x = pl->pos.x - muz.x;
          dir.y = (pl->pos.y + FIX_ONE) - muz.y;
          dir.z = pl->pos.z - muz.z;
          vec3_normalize(&dir);
          struct Vec3 vel;
          vel.x = fixmul(dir.x, SPEED_STRIDER_BEAM);
          vel.y = fixmul(dir.y, SPEED_STRIDER_BEAM);
          vel.z = fixmul(dir.z, SPEED_STRIDER_BEAM);
          spawn_proj(PROJ_STRIDER_LASER, TEAM_ENEMY, i, muz, vel, -1, 11, 0, 85);
        }
      }
      /* Belly siege mortar (sub_hp[2]) */
      if (!enemy_fire_grace && u->cooldown2 == 0 && u->sub_hp[2] > 0) {
        u->cooldown2 = 130;
        struct Vec3 muz = u->pos;
        muz.y -= FIX_ONE;
        int tof = 52;
        struct Vec3 vel;
        vel.x = (pl->pos.x - muz.x) / tof;
        vel.z = (pl->pos.z - muz.z) / tof;
        vel.y = ((pl->pos.y - muz.y) / tof) + ((GRAVITY_MORTAR * (tof + 1)) >> 1);
        spawn_proj(PROJ_PLASMA_MORTAR, TEAM_ENEMY, i, muz, vel, -1, 18, 5 * FIX_ONE, 75);
      }
      continue;
    }

    /* Mobile vehicles, Striders, Gunships, and Allied Wingmen */
    int aggro_r = (u->team == TEAM_ALLY || attract_ai) ? (85 * FIX_ONE) : (56 * FIX_ONE);
    int tgt = find_nearest_hostile(u, aggro_r);
    int goal_x = u->pos.x;
    int goal_z = u->pos.z;

    if (u->kind == UNIT_WINGMAN) {
      if (g_player.wingman_order == ORDER_ESCORT) {
        int side = (i & 1) ? 6 : -6;
        goal_x = pl->pos.x + icos(pl->yaw) * side - isin(pl->yaw) * 5;
        goal_z = pl->pos.z - isin(pl->yaw) * side - icos(pl->yaw) * 5;
      } else if (g_player.wingman_order == ORDER_ATTACK && tgt >= 0) {
        goal_x = g_units[tgt].pos.x;
        goal_z = g_units[tgt].pos.z;
      }
    } else if (tgt >= 0) {
      goal_x = g_units[tgt].pos.x;
      goal_z = g_units[tgt].pos.z;
    }

    int dx_g = goal_x - u->pos.x;
    int dz_g = goal_z - u->pos.z;
    int dist_g = vec3_len(dx_g, 0, dz_g);

    int spd = 0x2400;
    if (u->kind == UNIT_SCOUT)   spd = 0x2D00;
    if (u->kind == UNIT_GOLIATH) spd = 0x1B00;
    if (u->kind == UNIT_STRIDER) spd = 0x2100;
    if (u->kind == UNIT_GUNSHIP) spd = 0x3100;
    if (u->kind == UNIT_WINGMAN) spd = 0x3C00;

    if (u->kind == UNIT_WINGMAN && g_player.wingman_order == ORDER_DEFEND) {
      spd = 0;
    } else if (tgt >= 0 && u->kind != UNIT_WINGMAN && dist_g < 26 * FIX_ONE) {
      /* Wide, readable circle-strafe around player instead of rushing past camera */
      int orbit_dir = (i & 1) ? ANGLE_QUARTER : -ANGLE_QUARTER;
      int want = (iatan2(dx_g, dz_g) + orbit_dir) & ANGLE_MASK;
      u->yaw = turn_toward(u->yaw, want, 10);
    } else if (dist_g > 3 * FIX_ONE) {
      int want = iatan2(dx_g, dz_g);
      u->yaw = turn_toward(u->yaw, want, 12);
    } else {
      spd = 0;
    }

    u->vel.x = fixmul(isin(u->yaw), spd);
    u->vel.z = fixmul(icos(u->yaw), spd);
    u->pos.x += u->vel.x;
    u->pos.z += u->vel.z;
    clamp_arena_pos(&u->pos);

    int gh = terrain_height_at(u->pos.x, u->pos.z);
    if (u->kind == UNIT_GUNSHIP) {
      int alt = gh + 9 * FIX_ONE + (isin(u->anim_phase) << 1);
      u->pos.y += (alt - u->pos.y) >> 3;
      u->roll = (i & 1) ? 140 : -140;
      u->anim_phase = (u->anim_phase + 18) & ANGLE_MASK;
    } else if (u->kind == UNIT_STRIDER) {
      u->anim_phase = (u->anim_phase + (spd > 0 ? 36 : 10)) & ANGLE_MASK;
      int bob = isin(u->anim_phase * 2) >> 3;
      u->pos.y = gh + 0x1D000 + bob; /* pelvis 1.81 units above ground */
    } else {
      u->pos.y = gh + 0x7000;
    }

    /* Aim turret / torso and fire at nearest hostile when barrel aligns */
    if (tgt >= 0) {
      int tx = g_units[tgt].pos.x - u->pos.x;
      int tz = g_units[tgt].pos.z - u->pos.z;
      int tdist = vec3_len(tx, 0, tz);
      int want_t = iatan2(tx, tz);
      u->turret_yaw = turn_toward(u->turret_yaw, want_t, 20);
      int ad = angle_diff(want_t, u->turret_yaw);
      int fire_r = (u->team == TEAM_ALLY) ? (52 * FIX_ONE) : (40 * FIX_ONE);
      bool can_fire = (u->team == TEAM_ALLY) || !enemy_fire_grace;

      if (can_fire && u->cooldown1 == 0 && tdist < fire_r && ad > -96 && ad < 96) {
        struct Vec3 muz = u->pos;
        muz.y += FIX_ONE;
        if (u->kind == UNIT_GOLIATH) {
          u->cooldown1 = 125 + (i & 7) * 4;
          int tof = (tdist >> 15) + 34;
          struct Vec3 vel;
          vel.x = tx / tof;
          vel.z = tz / tof;
          vel.y = ((g_units[tgt].pos.y - muz.y) / tof) + ((GRAVITY_MORTAR * (tof + 1)) >> 1);
          spawn_proj(PROJ_PLASMA_MORTAR, u->team, i, muz, vel, -1, 14, 4 * FIX_ONE, tof + 15);
        } else {
          u->cooldown1 = (u->kind == UNIT_WINGMAN) ? 18 :
                         (u->kind == UNIT_STRIDER) ? (78 + (i & 7) * 3) :
                                                     (64 + (i & 7) * 3);
          int pspd = (u->kind == UNIT_WINGMAN) ? SPEED_AUTOCANNON :
                     (u->kind == UNIT_STRIDER) ? SPEED_STRIDER_BEAM : SPEED_ENEMY_PULSE;
          struct Vec3 dir;
          dir.x = tx;
          dir.y = (g_units[tgt].pos.y + FIX_ONE) - muz.y;
          dir.z = tz;
          vec3_normalize(&dir);
          struct Vec3 vel;
          vel.x = fixmul(dir.x, pspd);
          vel.y = fixmul(dir.y, pspd);
          vel.z = fixmul(dir.z, pspd);
          int pkind = (u->kind == UNIT_WINGMAN) ? PROJ_AUTOCANNON :
                      (u->kind == UNIT_STRIDER) ? PROJ_STRIDER_LASER : PROJ_ENEMY_PULSE;
          spawn_proj(pkind, u->team, i, muz, vel, -1,
                     (u->kind == UNIT_STRIDER) ? 11 : 7, 0, 75);
        }
      }
    }
  }

  /* Soft unit-to-unit horizontal separation so rigs never overlap */
  for (int i = 0; i < MAX_UNITS; ++i) {
    if (g_units[i].kind == UNIT_NONE || g_units[i].kind == UNIT_GUNSHIP ||
        g_units[i].kind == UNIT_BOSS_LEVIATHAN) continue;
    for (int j = i + 1; j < MAX_UNITS; ++j) {
      if (g_units[j].kind == UNIT_NONE || g_units[j].kind == UNIT_GUNSHIP ||
          g_units[j].kind == UNIT_BOSS_LEVIATHAN) continue;
      int dx = g_units[i].pos.x - g_units[j].pos.x;
      int dz = g_units[i].pos.z - g_units[j].pos.z;
      int min_r = g_units[i].radius + g_units[j].radius;
      if (dx > -min_r && dx < min_r && dz > -min_r && dz < min_r) {
        int d = vec3_len(dx, 0, dz);
        if (d > 0 && d < min_r) {
          int push = (min_r - d) >> 2;
          int px = fixmul(fixdiv(dx, d), push);
          int pz = fixmul(fixdiv(dz, d), push);
          if (g_units[i].kind <= UNIT_GUNSHIP || g_units[i].kind == UNIT_WINGMAN) {
            g_units[i].pos.x += px;
            g_units[i].pos.z += pz;
          }
          if (g_units[j].kind <= UNIT_GUNSHIP || g_units[j].kind == UNIT_WINGMAN) {
            g_units[j].pos.x -= px;
            g_units[j].pos.z -= pz;
          }
        }
      }
    }
  }

  /* 3. Step Projectiles & Collisions */
  for (int i = 0; i < MAX_PROJS; ++i) {
    struct Projectile* p = &g_projs[i];
    if (p->kind == PROJ_NONE) continue;
    if (--p->ttl <= 0) {
      p->kind = PROJ_NONE;
      continue;
    }

    if (p->kind == PROJ_PLASMA_MORTAR) {
      p->vel.y -= GRAVITY_MORTAR;
    } else if (p->kind == PROJ_HOMING_MISSILE && p->target_idx >= 0 &&
               g_units[p->target_idx].kind != UNIT_NONE) {
      struct Vec3 want;
      want.x = g_units[p->target_idx].pos.x - p->pos.x;
      want.y = (g_units[p->target_idx].pos.y + FIX_ONE) - p->pos.y;
      want.z = g_units[p->target_idx].pos.z - p->pos.z;
      vec3_normalize(&want);
      p->vel.x = ((p->vel.x * 7) >> 3) + (fixmul(want.x, SPEED_MISSILE) >> 3);
      p->vel.y = ((p->vel.y * 7) >> 3) + (fixmul(want.y, SPEED_MISSILE) >> 3);
      p->vel.z = ((p->vel.z * 7) >> 3) + (fixmul(want.z, SPEED_MISSILE) >> 3);
    }

    p->pos.x += p->vel.x;
    p->pos.y += p->vel.y;
    p->pos.z += p->vel.z;

    /* Smoke trail for missiles & mortar shells */
    if ((p->kind == PROJ_HOMING_MISSILE || p->kind == PROJ_PLASMA_MORTAR) &&
        (++p->smoke_tick & 1) == 0) {
      struct Vec3 zero_v;
      zero_v.x = 0; zero_v.y = 0x1200; zero_v.z = 0;
      spawn_particle(1, p->pos, zero_v, FIX_HALF, 14,
                     RGB12(9, 9, 10), RGB12(4, 4, 5), MAT_SMOKE_LIGHT);
    }

    /* Check unit hits */
    bool hit = false;
    for (int u = 0; u < MAX_UNITS; ++u) {
      if (u == p->owner_idx || g_units[u].kind == UNIT_NONE) continue;
      if (g_units[u].team == p->team) continue;
      int anchor_y = g_units[u].pos.y +
          ((g_units[u].kind == UNIT_BOSS_LEVIATHAN && g_units[u].sub_hp[3] > 0)
               ? ((9 * FIX_ONE) >> 1)
               : FIX_ONE);
      int dy_c = anchor_y - p->pos.y;
      int hit_pad = (p->team == TEAM_ALLY) ? ((3 * FIX_ONE) >> 2) : (FIX_ONE >> 1);
      int d = vec3_len(g_units[u].pos.x - p->pos.x, dy_c, g_units[u].pos.z - p->pos.z);
      if (d <= g_units[u].radius + hit_pad) {
        if (p->splash_rad > 0) {
          spawn_explosion(p->pos, p->splash_rad >> 1, MAT_PLASMA_AMBER, false);
          audio_play_sfx(SFX_EXPLODE_SM);
          apply_splash_damage(p->pos, p->splash_rad, p->damage, p->team, p->owner_idx);
        } else {
          damage_unit(u, p->damage, p->pos, p->owner_idx);
          struct Vec3 zero_v;
          zero_v.x = 0; zero_v.y = 0x2000; zero_v.z = 0;
          spawn_particle(2, p->pos, zero_v, (3 * FIX_ONE) >> 2, 12,
                         RGB12(15, 15, 15), RGB12(15, 10, 3), MAT_WHITE_HOT);
        }
        hit = true;
        break;
      }
    }

    /* Check terrain impact */
    if (!hit) {
      int th = terrain_height_at(p->pos.x, p->pos.z);
      if (p->pos.y <= th) {
        p->pos.y = th;
        if (p->splash_rad > 0) {
          spawn_explosion(p->pos, p->splash_rad >> 1, MAT_PLASMA_AMBER, true);
          audio_play_sfx(SFX_EXPLODE_SM);
          apply_splash_damage(p->pos, p->splash_rad, p->damage, p->team, p->owner_idx);
        } else {
          struct Vec3 up_v;
          up_v.x = 0; up_v.y = 0x3000; up_v.z = 0;
          spawn_particle(2, p->pos, up_v, FIX_HALF, 10,
                         RGB12(15, 14, 9), RGB12(12, 6, 2), MAT_PLASMA_AMBER);
        }
        hit = true;
      }
    }

    if (hit) p->kind = PROJ_NONE;
  }

  /* 4. Step 3D Particles & Tumbling Wreckage */
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    struct Particle3D* pt = &g_parts[i];
    if (!pt->active) continue;
    if (--pt->ttl <= 0) {
      pt->active = 0;
      continue;
    }
    pt->pos.x += pt->vel.x;
    pt->pos.y += pt->vel.y;
    pt->pos.z += pt->vel.z;
    if (pt->kind == 3) {
      /* 3D armor shard bounces off terrain! */
      pt->vel.y -= GRAVITY_TANK;
      pt->rot_yaw = (pt->rot_yaw + 54) & ANGLE_MASK;
      pt->rot_pitch = (pt->rot_pitch + 38) & ANGLE_MASK;
      int th = terrain_height_at(pt->pos.x, pt->pos.z);
      if (pt->pos.y < th + (FIX_ONE >> 2)) {
        pt->pos.y = th + (FIX_ONE >> 2);
        pt->vel.y = (-pt->vel.y) >> 1;
        pt->vel.x = (pt->vel.x * 3) >> 2;
        pt->vel.z = (pt->vel.z * 3) >> 2;
      }
    }
  }

  /* 5. Step Magnetic Salvage Scrap Orbs */
  for (int i = 0; i < MAX_SCRAP; ++i) {
    struct ScrapOrb* sc = &g_scraps[i];
    if (!sc->active) continue;
    if (--sc->ttl <= 0) {
      sc->active = 0;
      continue;
    }
    sc->spin = (sc->spin + 44) & ANGLE_MASK;
    sc->vel.y -= (GRAVITY_TANK >> 1);
    sc->pos.x += sc->vel.x;
    sc->pos.y += sc->vel.y;
    sc->pos.z += sc->vel.z;
    int th = terrain_height_at(sc->pos.x, sc->pos.z) + (FIX_ONE >> 1);
    if (sc->pos.y < th) {
      sc->pos.y = th;
      sc->vel.y = 0;
      sc->vel.x = (sc->vel.x * 7) >> 3;
      sc->vel.z = (sc->vel.z * 7) >> 3;
    }
    if (pl->kind == UNIT_PLAYER) {
      int dx = pl->pos.x - sc->pos.x;
      int dz = pl->pos.z - sc->pos.z;
      int d = vec3_len(dx, 0, dz);
      if (d < 16 * FIX_ONE && d > 0) {
        sc->pos.x += fixmul(fixdiv(dx, d), 0x8000);
        sc->pos.z += fixmul(fixdiv(dz, d), 0x8000);
      }
      if (d < 3 * FIX_ONE) {
        sc->active = 0;
        g_player.scrap += sc->value;
        g_player.score += sc->value * 5;
        if (pl->hp < pl->max_hp) {
          pl->hp += 8;
          if (pl->hp > pl->max_hp) pl->hp = pl->max_hp;
        }
        audio_play_sfx(SFX_SCRAP_PICKUP);
      }
    }
  }

  /* 6. Sector Mission Progression & Wave Spawners */
  if (attract_ai) {
    /* Respawn fallen enemies in attract mode so the battle runs forever */
    if ((g_mission_timer % 180) == 0 && g_objectives_left < 2) {
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY,
                 rng_range(&world_rng, 22, 42) << CELL_SHIFT,
                 rng_range(&world_rng, 32, 46) << CELL_SHIFT, ANGLE_HALF, 1);
      g_objectives_left++;
    }
    return;
  }

  if (g_mission_state != 0) return;

  if (g_skirmish_mode) {
    if (g_objectives_left <= 0) {
      g_skirmish_wave++;
      int count = 3 + g_skirmish_wave;
      if (count > 9) count = 9;
      g_objectives_left = count;
      g_objectives_total = count;
      for (int w = 0; w < count; ++w) {
        int r = rng_range(&world_rng, 0, 99);
        int k = r < 35 ? UNIT_SCOUT : (r < 65 ? UNIT_GOLIATH :
                (r < 85 ? UNIT_STRIDER : UNIT_GUNSHIP));
        int ang = (w * ANGLE_COUNT) / count;
        int sx = (32 << CELL_SHIFT) + icos(ang) * 20;
        int sz = (36 << CELL_SHIFT) + isin(ang) * 20;
        spawn_unit(k, TEAM_ENEMY, sx, sz, ANGLE_HALF, 1);
      }
      world_push_comms("SKIRMISH", "HOSTILE REINFORCEMENT WAVE INBOUND!", 200);
    }
    return;
  }

  /* Sector 2 Convoy spawns remaining 2 haulers over time */
  if (g_sector_idx == 1 && convoy_spawned < 4 && (g_mission_timer % 520) == 0) {
    spawn_unit(UNIT_HAULER, TEAM_ENEMY, 10 << CELL_SHIFT, 32 << CELL_SHIFT, ANGLE_QUARTER, 1);
    spawn_unit(UNIT_SCOUT, TEAM_ENEMY, 12 << CELL_SHIFT, 30 << CELL_SHIFT, ANGLE_QUARTER, 0);
    convoy_spawned++;
    world_push_comms("RECON", "ARMORED HAULER ENTERED ASHFALL CANYON!", 200);
  }

  /* Sector 3 Extractor Defense timer & wave spawns */
  if (g_sector_idx == 2) {
    int secs_left = 75 - (g_mission_timer / 60);
    if (secs_left < 0) secs_left = 0;
    g_objectives_left = secs_left;
    if (--reinforcement_timer <= 0 && secs_left > 8) {
      reinforcement_timer = 420;
      int ang = rng_range(&world_rng, 0, 4095);
      int sx = (32 << CELL_SHIFT) + icos(ang) * 20;
      int sz = (32 << CELL_SHIFT) + isin(ang) * 20;
      spawn_unit(UNIT_SCOUT, TEAM_ENEMY, sx, sz, ANGLE_HALF, 0);
      spawn_unit((secs_left < 40) ? UNIT_STRIDER : UNIT_GOLIATH,
                 TEAM_ENEMY, sx + (4 << CELL_SHIFT), sz, ANGLE_HALF, 0);
      world_push_comms("EXTRACTOR", "HOSTILE SQUAD CLOSING ON EXTRACTOR!", 200);
    }
    if (secs_left == 0) {
      g_mission_state = 1;
      world_push_comms("COMMAND", "EXTRACTION COMPLETE - FROSTBITE SECURED!", 240);
    }
    return;
  }

  if (g_objectives_left <= 0) {
    g_mission_state = 1;
    world_push_comms("COMMAND", "PRIMARY OBJECTIVES COMPLETE - SECTOR SECURED!", 240);
  }
}

/* Advance the world simulation by `dt_frames` 60 Hz ticks (clamped to 4). */
void world_step(int dt_frames, unsigned input_buttons, int move_fwd, int move_turn,
                bool boost_held, bool jump_pressed, bool attract_ai) {
  if (dt_frames < 1) dt_frames = 1;
  if (dt_frames > 4) dt_frames = 4;
  int m_base = g_mouse_turn_step / dt_frames;
  int m_rem  = g_mouse_turn_step - m_base * dt_frames;
  g_mouse_turn_step = 0;
  for (int t = 0; t < dt_frames; ++t) {
    int m_step = m_base + (t == 0 ? m_rem : 0);
    world_step_one_tick(input_buttons, move_fwd, move_turn, m_step,
                        boost_held, t == 0 ? jump_pressed : false, attract_ai);
  }
}

/* ---- 3D Scene & Articulated Hierarchy Emitter ---- */

/* Emit dynamic lights, terrain, articulated units, projectiles, and 3D FX. */
void world_emit_scene(const struct Camera* cam, bool first_person, int frame_tick) {
  /* 1. Dynamic 3D point lights from plasma projectiles, beacons, & explosions */
  for (int i = 0; i < MAX_PROJS; ++i) {
    struct Projectile* p = &g_projs[i];
    if (p->kind == PROJ_NONE) continue;
    render3d_add_light(p->pos.x, p->pos.y, p->pos.z,
                       (p->kind == PROJ_PLASMA_MORTAR) ? (12 * FIX_ONE) : (7 * FIX_ONE), 14);
  }
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    if (g_parts[i].active && (g_parts[i].kind == 0 || g_parts[i].kind == 5)) {
      render3d_add_light(g_parts[i].pos.x, g_parts[i].pos.y, g_parts[i].pos.z,
                         14 * FIX_ONE, 18);
    }
  }
  if (g_ion_active) {
    render3d_add_light(g_ion_target.x, g_ion_target.y + 2 * FIX_ONE, g_ion_target.z,
                       16 * FIX_ONE, 22);
  }

  /* 2. Emit 2-tier LOD heightfield terrain */
  render3d_emit_terrain(cam);

  /* 3. Emit all 3D polyhedral vehicles, articulated mechs, structures, & boss */
  for (int i = 0; i < MAX_UNITS; ++i) {
    struct Unit* u = &g_units[i];
    if (u->kind == UNIT_NONE) continue;
    if (i == 0 && first_person) continue;

    int flash = u->hit_flash > 0 ? 1 : 0;
    int tint = -1;
    if (i == 0) tint = g_hull_paint_mat;
    else if (u->team == TEAM_ALLY) tint = MAT_ALLY_COBALT;

    switch (u->kind) {
      case UNIT_PLAYER:
      case UNIT_WINGMAN: {
        render3d_emit_mesh(cam, MESH_TANK_HULL, u->pos, u->yaw, u->pitch, u->roll,
                           FIX_ONE, tint, flash, RMODE_GOURAUD);
        struct Vec3 tpos = u->pos;
        tpos.y += 0x9E00; /* +0.62 units */
        int bpitch = (i == 0) ? u->turret_pitch : u->pitch;
        render3d_emit_mesh(cam, MESH_TANK_TURRET, tpos, u->turret_yaw, u->pitch, 0,
                           FIX_ONE, tint, flash, RMODE_GOURAUD);
        render3d_emit_mesh(cam, MESH_TANK_BARRELS, tpos, u->turret_yaw, bpitch, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        break;
      }

      case UNIT_SCOUT:
        render3d_emit_mesh(cam, MESH_SCOUT, u->pos, u->yaw, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        break;

      case UNIT_GOLIATH: {
        render3d_emit_mesh(cam, MESH_GOLIATH_HULL, u->pos, u->yaw, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        struct Vec3 tpos = u->pos;
        tpos.y += 0xB400;
        render3d_emit_mesh(cam, MESH_GOLIATH_TURRET, tpos, u->turret_yaw, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        break;
      }

      case UNIT_STRIDER: {
        /* 4-part articulated walking mech: pelvis + L/R thigh/shin + swiveling torso! */
        render3d_emit_mesh(cam, MESH_STRIDER_PELVIS, u->pos, u->yaw, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        int rx = icos(u->yaw);
        int rz = -isin(u->yaw);
        int fx = isin(u->yaw);
        int fz = icos(u->yaw);
        for (int leg = 0; leg < 2; ++leg) {
          int side = (leg == 0) ? -1 : 1;
          int ph = (u->anim_phase + (leg == 0 ? 0 : ANGLE_HALF)) & ANGLE_MASK;
          int thigh_pitch = (isin(ph) * 340) >> 16;
          int knee_bend = (icos(ph) * 260) >> 16;
          int shin_pitch = (thigh_pitch - 220 + knee_bend) & ANGLE_MASK;

          struct Vec3 hip = u->pos;
          hip.x += fixmul(rx, 0x8800 * side);
          hip.z += fixmul(rz, 0x8800 * side);
          render3d_emit_mesh(cam, MESH_STRIDER_THIGH, hip, u->yaw, thigh_pitch & ANGLE_MASK, 0,
                             FIX_ONE, -1, flash, RMODE_GOURAUD);

          /* Knee joint at end of 0.86-unit thigh */
          int tp_s = isin(thigh_pitch);
          int tp_c = icos(thigh_pitch);
          struct Vec3 knee = hip;
          knee.x += fixmul(fx, fixmul(tp_s, 0xDC00));
          knee.z += fixmul(fz, fixmul(tp_s, 0xDC00));
          knee.y -= fixmul(tp_c, 0xDC00);
          render3d_emit_mesh(cam, MESH_STRIDER_SHIN, knee, u->yaw, shin_pitch, 0,
                             FIX_ONE, -1, flash, RMODE_GOURAUD);
        }
        struct Vec3 torso = u->pos;
        torso.y += 0x2800;
        render3d_emit_mesh(cam, MESH_STRIDER_TORSO, torso, u->turret_yaw, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        break;
      }

      case UNIT_GUNSHIP:
        render3d_emit_mesh(cam, MESH_GUNSHIP, u->pos, u->yaw, 0, u->roll,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        break;

      case UNIT_TURRET:
      case UNIT_SENTINEL: {
        render3d_emit_mesh(cam, MESH_TURRET_BASE, u->pos, 0, 0, 0,
                           FIX_ONE, tint, flash, RMODE_GOURAUD);
        struct Vec3 hpos = u->pos;
        hpos.y += 0xB400;
        render3d_emit_mesh(cam, MESH_TURRET_HEAD, hpos, u->turret_yaw, 0, 0,
                           FIX_ONE, tint, flash, RMODE_GOURAUD);
        if (unit_has_pylon_invuln(i)) {
          render3d_emit_mesh(cam, MESH_SHIELD_DOME, u->pos, frame_tick * 12, 0, 0,
                             3 * FIX_ONE, -1, 0, RMODE_TRANSLUCENT);
        }
        break;
      }

      case UNIT_RADAR: {
        render3d_emit_mesh(cam, MESH_RADAR_BASE, u->pos, 0, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        struct Vec3 dpos = u->pos;
        dpos.y += 0x1A400;
        render3d_emit_mesh(cam, MESH_RADAR_DISH, dpos, u->anim_phase, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        if (unit_has_pylon_invuln(i)) {
          render3d_emit_mesh(cam, MESH_SHIELD_DOME, u->pos, frame_tick * 12, 0, 0,
                             (7 * FIX_ONE) >> 1, -1, 0, RMODE_TRANSLUCENT);
        }
        struct Vec3 btop = dpos;
        btop.y += 10 * FIX_ONE;
        render3d_emit_beam(cam, dpos, btop, FIX_ONE >> 2,
                           RGB12(15, 14, 4), RGB12(15, 4, 3), 5);
        break;
      }

      case UNIT_SHIELD_PYLON: {
        render3d_emit_mesh(cam, MESH_PYLON_CAGE, u->pos, 0, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        struct Vec3 cpos = u->pos;
        cpos.y += 0x12000 + (isin(u->anim_phase * 2) >> 2);
        render3d_emit_mesh(cam, MESH_CRYSTAL_OCTA, cpos, u->anim_phase, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        struct Vec3 btop = cpos;
        btop.y += 9 * FIX_ONE;
        render3d_emit_beam(cam, cpos, btop, FIX_ONE >> 2,
                           RGB12(6, 15, 15), RGB12(2, 10, 15), 4);
        break;
      }

      case UNIT_HAULER: {
        render3d_emit_mesh(cam, MESH_HAULER, u->pos, u->yaw, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        struct Vec3 bbase = u->pos;
        bbase.y += 2 * FIX_ONE;
        struct Vec3 btop = bbase;
        btop.y += 8 * FIX_ONE;
        render3d_emit_beam(cam, bbase, btop, FIX_ONE >> 2,
                           RGB12(15, 14, 4), RGB12(15, 5, 2), 4);
        break;
      }

      case UNIT_EXTRACTOR:
        render3d_emit_mesh(cam, MESH_EXTRACTOR, u->pos, u->anim_phase >> 1, 0, 0,
                           (5 * FIX_ONE) >> 2, -1, flash, RMODE_GOURAUD);
        render3d_emit_mesh(cam, MESH_SHIELD_DOME, u->pos, frame_tick * 8, 0, 0,
                           4 * FIX_ONE, -1, 0, RMODE_TRANSLUCENT);
        break;

      case UNIT_REPAIR_BEACON:
        render3d_emit_mesh(cam, MESH_REPAIR_PAD, u->pos, u->anim_phase, 0, 0,
                           FIX_ONE, -1, flash, RMODE_GOURAUD);
        render3d_emit_ground_ring(cam, u->pos, 14 * FIX_ONE, RGB12(3, 15, 9));
        break;

      case UNIT_BOSS_LEVIATHAN: {
        int sc = (3 * FIX_ONE) >> 1;
        render3d_emit_mesh(cam, MESH_BOSS_CORE, u->pos, u->yaw, u->pitch, u->roll,
                           sc, -1, flash, RMODE_GOURAUD);
        if (u->sub_hp[0] > 0) {
          render3d_emit_mesh(cam, MESH_BOSS_WING_L, u->pos, u->yaw, u->pitch, u->roll,
                             sc, -1, u->sub_flash[0] > 0 ? 1 : 0, RMODE_GOURAUD);
        }
        if (u->sub_hp[1] > 0) {
          render3d_emit_mesh(cam, MESH_BOSS_WING_R, u->pos, u->yaw, u->pitch, u->roll,
                             sc, -1, u->sub_flash[1] > 0 ? 1 : 0, RMODE_GOURAUD);
        }
        if (u->sub_hp[2] > 0) {
          render3d_emit_mesh(cam, MESH_BOSS_BELLY, u->pos, u->yaw, u->pitch, u->roll,
                             sc, -1, u->sub_flash[2] > 0 ? 1 : 0, RMODE_GOURAUD);
        }
        if (u->sub_hp[3] > 0) {
          render3d_emit_mesh(cam, MESH_BOSS_DORSAL, u->pos, u->yaw, u->pitch, u->roll,
                             sc, -1, u->sub_flash[3] > 0 ? 1 : 0, RMODE_GOURAUD);
          struct Vec3 dpos = u->pos;
          dpos.y -= 2 * FIX_ONE;
          render3d_emit_mesh(cam, MESH_SHIELD_DOME, dpos, frame_tick * 8, 0, 0,
                             7 * FIX_ONE, -1, 0, RMODE_TRANSLUCENT);
        }
        break;
      }

      case UNIT_ROCK_SPIRE:
        render3d_emit_mesh(cam, MESH_ROCK_SPIRE, u->pos, u->yaw, 0, 0,
                           (5 * FIX_ONE) >> 2, -1, 0, RMODE_GOURAUD);
        break;

      case UNIT_WARP_GATE:
        render3d_emit_mesh(cam, MESH_GATE_ARCH, u->pos, u->yaw, 0, 0,
                           (3 * FIX_ONE) >> 1, -1, 0, RMODE_GOURAUD);
        break;
    }
  }

  /* 4. First-person 3D Cockpit Gun Barrels with compact framing & muzzle flash */
  if (first_person && g_units[0].kind == UNIT_PLAYER) {
    struct Vec3 rx_v;
    rx_v.x = cam->inv_view.m[0][0];
    rx_v.y = cam->inv_view.m[1][0];
    rx_v.z = cam->inv_view.m[2][0];
    struct Vec3 up_v;
    up_v.x = cam->inv_view.m[0][1];
    up_v.y = cam->inv_view.m[1][1];
    up_v.z = cam->inv_view.m[2][1];
    struct Vec3 fw_v;
    fw_v.x = cam->inv_view.m[0][2];
    fw_v.y = cam->inv_view.m[1][2];
    fw_v.z = cam->inv_view.m[2][2];

    int kl = (18 - g_player.recoil_l) << 12;
    int kr = (18 - g_player.recoil_r) << 12;
    int gsc = (3 * FIX_ONE) >> 2;

    struct Vec3 gl;
    gl.x = cam->pos.x - ((rx_v.x * 11) >> 4) - ((up_v.x * 17) >> 5) + fixmul(fw_v.x, kl);
    gl.y = cam->pos.y - ((rx_v.y * 11) >> 4) - ((up_v.y * 17) >> 5) + fixmul(fw_v.y, kl);
    gl.z = cam->pos.z - ((rx_v.z * 11) >> 4) - ((up_v.z * 17) >> 5) + fixmul(fw_v.z, kl);
    render3d_emit_mesh(cam, MESH_COCKPIT_GUN_L, gl, cam->yaw, cam->pitch, cam->roll,
                       gsc, g_hull_paint_mat, 0, RMODE_GOURAUD);
    if (g_player.recoil_l >= 5) {
      struct Vec3 tip;
      tip.x = gl.x + (fw_v.x >> 1);
      tip.y = gl.y + (fw_v.y >> 1);
      tip.z = gl.z + (fw_v.z >> 1);
      render3d_emit_fx_orb(cam, tip, FIX_ONE >> 2,
                           RGB12(14, 15, 15), RGB12(3, 14, 10), FX_ORB_GLOW);
    }

    struct Vec3 gr;
    gr.x = cam->pos.x + ((rx_v.x * 11) >> 4) - ((up_v.x * 17) >> 5) + fixmul(fw_v.x, kr);
    gr.y = cam->pos.y + ((rx_v.y * 11) >> 4) - ((up_v.y * 17) >> 5) + fixmul(fw_v.y, kr);
    gr.z = cam->pos.z + ((rx_v.z * 11) >> 4) - ((up_v.z * 17) >> 5) + fixmul(fw_v.z, kr);
    render3d_emit_mesh(cam, MESH_COCKPIT_GUN_R, gr, cam->yaw, cam->pitch, cam->roll,
                       gsc, g_hull_paint_mat, 0, RMODE_GOURAUD);
    if (g_player.recoil_r >= 5) {
      struct Vec3 tip;
      tip.x = gr.x + (fw_v.x >> 1);
      tip.y = gr.y + (fw_v.y >> 1);
      tip.z = gr.z + (fw_v.z >> 1);
      render3d_emit_fx_orb(cam, tip, FIX_ONE >> 2,
                           RGB12(14, 15, 15), RGB12(3, 14, 10), FX_ORB_GLOW);
    }
  }

  /* 5. Emit Salvage Scrap Crystals */
  for (int i = 0; i < MAX_SCRAP; ++i) {
    if (!g_scraps[i].active) continue;
    render3d_emit_mesh(cam, MESH_CRYSTAL_OCTA, g_scraps[i].pos, g_scraps[i].spin, 0, 0,
                       (3 * FIX_ONE) >> 2, -1, 0, RMODE_GOURAUD);
  }

  /* 6. Emit Projectiles (Cyan-Emerald Allied Tracers vs Dark-Rimmed Crimson Bolts) */
  for (int i = 0; i < MAX_PROJS; ++i) {
    struct Projectile* p = &g_projs[i];
    if (p->kind == PROJ_NONE) continue;
    if (p->kind == PROJ_HOMING_MISSILE) {
      int yaw = iatan2(p->vel.x, p->vel.z);
      render3d_emit_mesh(cam, MESH_MISSILE, p->pos, yaw, 0, 0,
                         FIX_ONE, -1, 0, RMODE_GOURAUD);
    } else if (p->kind == PROJ_PLASMA_MORTAR) {
      if (p->team == TEAM_ALLY) {
        render3d_emit_fx_orb(cam, p->pos, (3 * FIX_ONE) >> 2,
                             RGB12(15, 15, 12), RGB12(15, 9, 2), FX_ORB_GLOW);
      } else {
        render3d_emit_fx_orb(cam, p->pos, (7 * FIX_ONE) >> 3,
                             RGB12(15, 6, 2), RGB12(3, 0, 1), FX_ENEMY_BOLT);
      }
    } else if (p->kind == PROJ_AUTOCANNON) {
      struct Vec3 tail;
      tail.x = p->pos.x - (p->vel.x >> 1);
      tail.y = p->pos.y - (p->vel.y >> 1);
      tail.z = p->pos.z - (p->vel.z >> 1);
      render3d_emit_beam(cam, tail, p->pos, (3 * FIX_ONE) >> 3,
                         RGB12(13, 15, 15), RGB12(2, 14, 10), 2);
    } else {
      struct Vec3 tail;
      tail.x = p->pos.x - p->vel.x;
      tail.y = p->pos.y - p->vel.y;
      tail.z = p->pos.z - p->vel.z;
      render3d_emit_fx_orb(cam, p->pos, (3 * FIX_ONE) >> 2,
                           RGB12(15, 3, 7), RGB12(3, 0, 1), FX_ENEMY_BOLT);
      render3d_emit_fx_orb(cam, tail, FIX_HALF,
                           RGB12(13, 2, 4), RGB12(2, 0, 1), FX_ENEMY_BOLT);
    }
  }

  /* 7. Emit 3D Particles, Wreckage Shards, Railgun Beam, & Ion Strike */
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    struct Particle3D* pt = &g_parts[i];
    if (!pt->active) continue;
    if (pt->kind == 3) {
      render3d_emit_mesh(cam, MESH_DEBRIS_PLATE, pt->pos, pt->rot_yaw, pt->rot_pitch, 0,
                         pt->size, pt->mat, 0, RMODE_GOURAUD);
    } else if (pt->kind == 4) {
      int grow = pt->max_ttl - pt->ttl;
      int rad = pt->size + grow * (FIX_ONE >> 1);
      render3d_emit_fx_orb(cam, pt->pos, rad, pt->col_inner, pt->col_outer, FX_RING_H);
    } else if (pt->kind == 5) {
      struct Vec3 sky_top = pt->pos;
      sky_top.y += 38 * FIX_ONE;
      render3d_emit_beam(cam, pt->pos, sky_top, 2 * FIX_ONE,
                         RGB12(15, 15, 15), RGB12(4, 13, 15), 14);
    } else {
      int fx_k = (pt->kind == 1) ? FX_SMOKE : (pt->kind == 2 ? FX_SPARK : FX_ORB_GLOW);
      render3d_emit_fx_orb(cam, pt->pos, pt->size, pt->col_inner, pt->col_outer, fx_k);
    }
  }

  if (g_rail_beam_ttl > 0) {
    render3d_emit_beam(cam, g_rail_beam_a, g_rail_beam_b, FIX_HALF,
                       RGB12(15, 15, 15), RGB12(4, 14, 15), 18);
  }

  /* 3D Mortar Blast Predictor Ring or Orbital Ion Target Ring on Terrain */
  if (g_ion_active) {
    render3d_emit_ground_ring(cam, g_ion_target, (g_ion_timer >> 2) * FIX_ONE + 3 * FIX_ONE,
                              RGB12(5, 15, 15));
  } else if (g_player.ret_x > 0 && g_units[0].kind == UNIT_PLAYER &&
             g_player.heavy_weap == HWEAP_MORTAR) {
    render3d_emit_ground_ring(cam, g_player.aim_world, 7 * FIX_ONE, RGB12(15, 11, 2));
  }
}
