#include "ironclad.h"
#include "../crt/string.h"

/*
 * Procedural 3D polyhedral meshes, 64-material x 64-shade biome lighting/fog
 * lookup tables, and 8 procedural 16x16 surface micro-textures.
 *
 * Coordinate convention (left-handed): +X right, +Y up, +Z forward.
 * Outward-facing triangles are wound clockwise when viewed from outside,
 * giving outward normal n = (v1 - v0) x (v2 - v0) and positive 2D screen area.
 */

struct Mesh g_meshes[MESH_COUNT];

/* Reset a mesh builder before adding vertices and faces. */
static void mesh_begin(struct Mesh* m) {
  m->vert_count = 0;
  m->tri_count = 0;
  m->radius_fix = FIX_ONE;
}

/* Append a vertex in 8.8 model units (256 = 1.0 world unit) and update bounds. */
static int add_v(struct Mesh* m, int x, int y, int z) {
  if (m->vert_count >= MAX_MESH_VERTS) return m->vert_count - 1;
  int idx = m->vert_count++;
  m->verts[idx].x = (short)x;
  m->verts[idx].y = (short)y;
  m->verts[idx].z = (short)z;
  m->verts[idx].pad = 0;

  int r = vec3_len(x << 8, y << 8, z << 8);
  if (r > m->radius_fix) m->radius_fix = r;
  return idx;
}

/* Append a clockwise outward-facing triangle and compute its unit 8.8 normal. */
static void add_tri(struct Mesh* m, int v0, int v1, int v2, int mat, int flags) {
  if (m->tri_count >= MAX_MESH_TRIS) return;
  int idx = m->tri_count++;
  m->tris[idx].v0 = (unsigned char)v0;
  m->tris[idx].v1 = (unsigned char)v1;
  m->tris[idx].v2 = (unsigned char)v2;
  m->tris[idx].mat = (unsigned char)mat;
  m->tris[idx].flags = (unsigned short)flags;

  int e1x = (int)m->verts[v1].x - (int)m->verts[v0].x;
  int e1y = (int)m->verts[v1].y - (int)m->verts[v0].y;
  int e1z = (int)m->verts[v1].z - (int)m->verts[v0].z;

  int e2x = (int)m->verts[v2].x - (int)m->verts[v0].x;
  int e2y = (int)m->verts[v2].y - (int)m->verts[v0].y;
  int e2z = (int)m->verts[v2].z - (int)m->verts[v0].z;

  int nx = e1y * e2z - e1z * e2y;
  int ny = e1z * e2x - e1x * e2z;
  int nz = e1x * e2y - e1y * e2x;

  struct Vec3 n;
  n.x = nx << 4;
  n.y = ny << 4;
  n.z = nz << 4;
  vec3_normalize(&n);
  m->tris[idx].nx = (short)(n.x >> 8);
  m->tris[idx].ny = (short)(n.y >> 8);
  m->tris[idx].nz = (short)(n.z >> 8);
}

/* Append a clockwise outward-facing quad (BL, TL, TR, BR) as two triangles. */
static void add_quad(struct Mesh* m, int v0, int v1, int v2, int v3, int mat, int flags) {
  add_tri(m, v0, v1, v2, mat, flags);
  add_tri(m, v0, v2, v3, mat, flags);
}

/* Add a sloped 6-sided frustum/hull block with distinct top/side/front/back mats. */
static void add_frustum(struct Mesh* m,
                        int cx, int y_bot, int cz,
                        int wx_b, int wz_b,
                        int wx_t, int wz_t, int h,
                        int off_xt, int off_zt,
                        int mat_side, int mat_top, int mat_front, int mat_back,
                        int flags) {
  int y0 = y_bot;
  int y1 = y_bot + h;
  int b0 = add_v(m, cx - wx_b, y0, cz - wz_b); /* -X -Z */
  int b1 = add_v(m, cx + wx_b, y0, cz - wz_b); /* +X -Z */
  int b2 = add_v(m, cx + wx_b, y0, cz + wz_b); /* +X +Z */
  int b3 = add_v(m, cx - wx_b, y0, cz + wz_b); /* -X +Z */

  int tx = cx + off_xt;
  int tz = cz + off_zt;
  int t0 = add_v(m, tx - wx_t, y1, tz - wz_t); /* -X -Z */
  int t1 = add_v(m, tx + wx_t, y1, tz - wz_t); /* +X -Z */
  int t2 = add_v(m, tx + wx_t, y1, tz + wz_t); /* +X +Z */
  int t3 = add_v(m, tx - wx_t, y1, tz + wz_t); /* -X +Z */

  /* Back (-Z), Front (+Z), Right (+X), Left (-X), Top (+Y), Bottom (-Y) */
  add_quad(m, b0, t0, t1, b1, mat_back, flags & ~TRI_FLAG_HULL_TINT);
  add_quad(m, b2, t2, t3, b3, mat_front, flags);
  add_quad(m, b1, t1, t2, b2, mat_side, flags);
  add_quad(m, b3, t3, t0, b0, mat_side, flags);
  add_quad(m, t0, t3, t2, t1, mat_top, flags);
  add_quad(m, b3, b0, b1, b2, MAT_STEEL_DARK, 0);
}

/* Add a symmetric octahedron (crystals, cores, beacons). */
static void add_octahedron(struct Mesh* m, int cx, int cy, int cz,
                           int rx, int ry, int rz, int mat, int flags) {
  int v_top = add_v(m, cx, cy + ry, cz);
  int v_bot = add_v(m, cx, cy - ry, cz);
  int v_n   = add_v(m, cx, cy, cz + rz);
  int v_e   = add_v(m, cx + rx, cy, cz);
  int v_s   = add_v(m, cx, cy, cz - rz);
  int v_w   = add_v(m, cx - rx, cy, cz);

  /* Upper 4 faces */
  add_tri(m, v_s, v_top, v_e, mat, flags);
  add_tri(m, v_e, v_top, v_n, mat, flags);
  add_tri(m, v_n, v_top, v_w, mat, flags);
  add_tri(m, v_w, v_top, v_s, mat, flags);
  /* Lower 4 faces */
  add_tri(m, v_e, v_bot, v_s, mat, flags);
  add_tri(m, v_n, v_bot, v_e, mat, flags);
  add_tri(m, v_w, v_bot, v_n, mat, flags);
  add_tri(m, v_s, v_bot, v_w, mat, flags);
}

/* Build all 32 articulated 3D vehicle, mech, structure, and boss meshes. */
void models_init(void) {
  struct Mesh* m;

  /* 0: MESH_TANK_HULL -- Sloped reactive hover-tank chassis with twin sponsons & thrusters */
  m = &g_meshes[MESH_TANK_HULL];
  mesh_begin(m);
  add_frustum(m, 0, 48, 0, 220, 340, 170, 260, 110, 0, -20,
              MAT_PLAYER_HULL, MAT_PLAYER_HULL, MAT_PLAYER_TRIM, MAT_THRUSTER_CYAN,
              TRI_FLAG_HULL_TINT);
  /* Left & right hover-skirt sponsons */
  add_frustum(m, -235, 24, 10, 65, 310, 50, 270, 75, 10, 0,
              MAT_STEEL_MID, MAT_PLAYER_TRIM, MAT_HAZARD_GOLD, MAT_THRUSTER_CYAN,
              TRI_FLAG_HULL_TINT);
  add_frustum(m, 235, 24, 10, 65, 310, 50, 270, 75, -10, 0,
              MAT_STEEL_MID, MAT_PLAYER_TRIM, MAT_HAZARD_GOLD, MAT_THRUSTER_CYAN,
              TRI_FLAG_HULL_TINT);
  /* Glowing rear thruster vents */
  add_frustum(m, -110, 62, -350, 55, 24, 45, 24, 44, 0, 0,
              MAT_THRUSTER_CYAN, MAT_THRUSTER_CYAN, MAT_THRUSTER_CYAN, MAT_WHITE_HOT,
              TRI_FLAG_EMISSIVE);
  add_frustum(m, 110, 62, -350, 55, 24, 45, 24, 44, 0, 0,
              MAT_THRUSTER_CYAN, MAT_THRUSTER_CYAN, MAT_THRUSTER_CYAN, MAT_WHITE_HOT,
              TRI_FLAG_EMISSIVE);

  /* 1: MESH_TANK_TURRET -- Sleek angular turret dome + sensorvisor */
  m = &g_meshes[MESH_TANK_TURRET];
  mesh_begin(m);
  add_frustum(m, 0, 0, -20, 145, 185, 100, 130, 92, 0, -15,
              MAT_PLAYER_HULL, MAT_PLAYER_TRIM, MAT_COCKPIT_GLASS, MAT_STEEL_MID,
              TRI_FLAG_HULL_TINT);
  /* Missile rack pod on turret roof */
  add_frustum(m, 0, 92, -65, 75, 65, 65, 55, 42, 0, 0,
              MAT_STEEL_DARK, MAT_STEEL_LIGHT, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);

  /* 2: MESH_TANK_BARRELS -- Twin heavy autocannon / rail barrels */
  m = &g_meshes[MESH_TANK_BARRELS];
  mesh_begin(m);
  add_frustum(m, -68, 24, 210, 22, 160, 18, 160, 28, 0, 0,
              MAT_STEEL_LIGHT, MAT_CHROME, MAT_PLASMA_GREEN, MAT_STEEL_DARK, 0);
  add_frustum(m, 68, 24, 210, 22, 160, 18, 160, 28, 0, 0,
              MAT_STEEL_LIGHT, MAT_CHROME, MAT_PLASMA_GREEN, MAT_STEEL_DARK, 0);

  /* 3: MESH_SCOUT -- Dart-shaped enemy crimson skimmer with swept delta wings */
  m = &g_meshes[MESH_SCOUT];
  mesh_begin(m);
  add_frustum(m, 0, 50, 20, 95, 280, 55, 180, 75, 0, -40,
              MAT_ENEMY_CRIMSON, MAT_ENEMY_ORANGE, MAT_COCKPIT_GLASS, MAT_PLASMA_AMBER, 0);
  add_frustum(m, -175, 55, -50, 95, 140, 25, 90, 26, -30, -30,
              MAT_ENEMY_DARK, MAT_ENEMY_CRIMSON, MAT_ENEMY_ORANGE, MAT_PLASMA_AMBER, 0);
  add_frustum(m, 175, 55, -50, 95, 140, 25, 90, 26, 30, -30,
              MAT_ENEMY_DARK, MAT_ENEMY_CRIMSON, MAT_ENEMY_ORANGE, MAT_PLASMA_AMBER, 0);

  /* 4: MESH_GOLIATH_HULL -- Massive twin-treaded enemy siege tank */
  m = &g_meshes[MESH_GOLIATH_HULL];
  mesh_begin(m);
  add_frustum(m, 0, 50, 0, 250, 390, 210, 320, 130, 0, 0,
              MAT_ENEMY_DARK, MAT_ENEMY_CRIMSON, MAT_HAZARD_GOLD, MAT_PLASMA_AMBER, 0);
  add_frustum(m, -285, 0, 0, 65, 410, 60, 370, 115, 0, 0,
              MAT_STEEL_DARK, MAT_STEEL_MID, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);
  add_frustum(m, 285, 0, 0, 65, 410, 60, 370, 115, 0, 0,
              MAT_STEEL_DARK, MAT_STEEL_MID, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);

  /* 5: MESH_GOLIATH_TURRET -- Heavy siege mortar turret */
  m = &g_meshes[MESH_GOLIATH_TURRET];
  mesh_begin(m);
  add_frustum(m, 0, 0, -20, 185, 210, 135, 160, 115, 0, -20,
              MAT_ENEMY_CRIMSON, MAT_ENEMY_ORANGE, MAT_STEEL_LIGHT, MAT_ENEMY_DARK, 0);
  add_frustum(m, 0, 38, 220, 48, 170, 38, 170, 54, 0, 25,
              MAT_STEEL_MID, MAT_CHROME, MAT_PLASMA_AMBER, MAT_STEEL_DARK, 0);

  /* 6..9: Articulated Mantis Strider Mech (Pelvis, Thigh, Shin, Torso+Arms) */
  m = &g_meshes[MESH_STRIDER_PELVIS];
  mesh_begin(m);
  add_frustum(m, 0, -35, 0, 145, 120, 120, 105, 75, 0, 0,
              MAT_STEEL_MID, MAT_STEEL_LIGHT, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_STRIDER_THIGH];
  mesh_begin(m);
  add_frustum(m, 0, -220, 0, 42, 48, 52, 58, 220, 0, 30,
              MAT_ENEMY_DARK, MAT_STEEL_MID, MAT_ENEMY_PURPLE, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_STRIDER_SHIN];
  mesh_begin(m);
  add_frustum(m, 0, -260, 0, 52, 75, 38, 42, 260, 0, -25,
              MAT_STEEL_MID, MAT_STEEL_LIGHT, MAT_ENEMY_CRIMSON, MAT_STEEL_DARK, 0);
  /* Armored claw foot */
  add_frustum(m, 0, -285, 25, 75, 115, 55, 80, 32, 0, -15,
              MAT_STEEL_DARK, MAT_HAZARD_GOLD, MAT_ENEMY_CRIMSON, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_STRIDER_TORSO];
  mesh_begin(m);
  add_frustum(m, 0, 0, 10, 165, 210, 125, 165, 195, 0, 35,
              MAT_ENEMY_PURPLE, MAT_ENEMY_CRIMSON, MAT_COCKPIT_GLASS, MAT_PLASMA_AMBER, 0);
  /* Glowing crimson visor slit */
  add_frustum(m, 0, 95, 195, 95, 28, 80, 22, 36, 0, 10,
              MAT_PLASMA_CRIMSON, MAT_WHITE_HOT, MAT_PLASMA_CRIMSON, MAT_ENEMY_DARK,
              TRI_FLAG_EMISSIVE);
  /* Left & right side laser weapon pods */
  add_frustum(m, -215, 55, 65, 52, 195, 42, 165, 85, 0, 0,
              MAT_STEEL_MID, MAT_ENEMY_CRIMSON, MAT_PLASMA_CRIMSON, MAT_STEEL_DARK, 0);
  add_frustum(m, 215, 55, 65, 52, 195, 42, 165, 85, 0, 0,
              MAT_STEEL_MID, MAT_ENEMY_CRIMSON, MAT_PLASMA_CRIMSON, MAT_STEEL_DARK, 0);

  /* 10: MESH_GUNSHIP -- Banking VTOL interceptor aircraft */
  m = &g_meshes[MESH_GUNSHIP];
  mesh_begin(m);
  add_frustum(m, 0, -35, 30, 88, 320, 56, 210, 90, 0, -30,
              MAT_ENEMY_DARK, MAT_ENEMY_ORANGE, MAT_COCKPIT_GLASS, MAT_PLASMA_AMBER, 0);
  /* Swept wings + twin tilt-thruster nacelles */
  add_frustum(m, -210, 0, -20, 130, 95, 110, 70, 24, 0, -20,
              MAT_ENEMY_CRIMSON, MAT_ENEMY_ORANGE, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);
  add_frustum(m, 210, 0, -20, 130, 95, 110, 70, 24, 0, -20,
              MAT_ENEMY_CRIMSON, MAT_ENEMY_ORANGE, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);
  add_frustum(m, -310, -22, -25, 36, 110, 32, 95, 58, 0, 0,
              MAT_STEEL_MID, MAT_STEEL_LIGHT, MAT_CHROME, MAT_PLASMA_AMBER, 0);
  add_frustum(m, 310, -22, -25, 36, 110, 32, 95, 58, 0, 0,
              MAT_STEEL_MID, MAT_STEEL_LIGHT, MAT_CHROME, MAT_PLASMA_AMBER, 0);
  /* Tail fin */
  add_frustum(m, 0, 45, -230, 18, 85, 10, 55, 110, 0, -35,
              MAT_ENEMY_CRIMSON, MAT_ENEMY_ORANGE, MAT_ENEMY_DARK, MAT_PLASMA_AMBER, 0);

  /* 11 & 12: Bastion / Sentinel Turret Base + Rotating Head */
  m = &g_meshes[MESH_TURRET_BASE];
  mesh_begin(m);
  add_frustum(m, 0, 0, 0, 240, 240, 165, 165, 180, 0, 0,
              MAT_STEEL_DARK, MAT_STEEL_MID, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_TURRET_HEAD];
  mesh_begin(m);
  add_frustum(m, 0, 0, 0, 135, 155, 95, 120, 110, 0, -10,
              MAT_ENEMY_CRIMSON, MAT_STEEL_LIGHT, MAT_COCKPIT_GLASS, MAT_STEEL_DARK,
              TRI_FLAG_HULL_TINT);
  add_frustum(m, -55, 36, 175, 22, 130, 18, 130, 28, 0, 0,
              MAT_CHROME, MAT_CHROME, MAT_PLASMA_AMBER, MAT_STEEL_DARK, 0);
  add_frustum(m, 55, 36, 175, 22, 130, 18, 130, 28, 0, 0,
              MAT_CHROME, MAT_CHROME, MAT_PLASMA_AMBER, MAT_STEEL_DARK, 0);

  /* 13 & 14: Radar Relay Tower Base + Spinning Parabolic Dish */
  m = &g_meshes[MESH_RADAR_BASE];
  mesh_begin(m);
  add_frustum(m, 0, 0, 0, 220, 220, 95, 95, 420, 0, 0,
              MAT_ENEMY_DARK, MAT_HAZARD_GOLD, MAT_ENEMY_CRIMSON, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_RADAR_DISH];
  mesh_begin(m);
  add_frustum(m, 0, -40, 35, 230, 45, 180, 35, 210, 0, 55,
              MAT_HAZARD_GOLD, MAT_WHITE_HOT, MAT_ENEMY_CRIMSON, MAT_STEEL_MID, 0);
  add_octahedron(m, 0, 65, 145, 52, 52, 52, MAT_PLASMA_CRIMSON, TRI_FLAG_EMISSIVE);

  /* 15 & 16: Shield Pylon Strut Cage + Levitating Crystal Octahedron */
  m = &g_meshes[MESH_PYLON_CAGE];
  mesh_begin(m);
  add_frustum(m, 0, 0, 0, 210, 210, 155, 155, 120, 0, 0,
              MAT_STEEL_DARK, MAT_HAZARD_GOLD, MAT_STEEL_MID, MAT_STEEL_DARK, 0);
  add_frustum(m, -135, 120, -135, 26, 26, 20, 20, 380, 30, 30,
              MAT_STEEL_MID, MAT_CHROME, MAT_STEEL_LIGHT, MAT_STEEL_DARK, 0);
  add_frustum(m, 135, 120, -135, 26, 26, 20, 20, 380, -30, 30,
              MAT_STEEL_MID, MAT_CHROME, MAT_STEEL_LIGHT, MAT_STEEL_DARK, 0);
  add_frustum(m, -135, 120, 135, 26, 26, 20, 20, 380, 30, -30,
              MAT_STEEL_MID, MAT_CHROME, MAT_STEEL_LIGHT, MAT_STEEL_DARK, 0);
  add_frustum(m, 135, 120, 135, 26, 26, 20, 20, 380, -30, -30,
              MAT_STEEL_MID, MAT_CHROME, MAT_STEEL_LIGHT, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_CRYSTAL_OCTA];
  mesh_begin(m);
  add_octahedron(m, 0, 0, 0, 125, 220, 125, MAT_CRYSTAL_BRIGHT, TRI_FLAG_EMISSIVE);

  /* 17: MESH_HAULER -- Heavy armored supply convoy transport */
  m = &g_meshes[MESH_HAULER];
  mesh_begin(m);
  add_frustum(m, 0, 40, 240, 165, 150, 130, 115, 155, 0, 20,
              MAT_ENEMY_ORANGE, MAT_HAZARD_GOLD, MAT_COCKPIT_GLASS, MAT_STEEL_DARK, 0);
  add_frustum(m, 0, 35, -130, 220, 270, 195, 255, 185, 0, 0,
              MAT_COPPER, MAT_HAZARD_GOLD, MAT_STEEL_MID, MAT_PLASMA_AMBER, 0);
  add_octahedron(m, 0, 240, -130, 95, 75, 180, MAT_CRYSTAL_EMERALD, TRI_FLAG_EMISSIVE);

  /* 18: MESH_EXTRACTOR -- Allied Dioptase Crystal Extractor Rig */
  m = &g_meshes[MESH_EXTRACTOR];
  mesh_begin(m);
  add_frustum(m, 0, 0, 0, 320, 320, 240, 240, 175, 0, 0,
              MAT_ALLY_COBALT, MAT_ALLY_TRIM, MAT_HAZARD_GOLD, MAT_ALLY_COBALT, 0);
  add_frustum(m, 0, 175, 0, 130, 130, 75, 75, 340, 0, 0,
              MAT_STEEL_LIGHT, MAT_CHROME, MAT_THRUSTER_CYAN, MAT_THRUSTER_CYAN, 0);
  add_octahedron(m, 0, 560, 0, 115, 155, 115, MAT_THRUSTER_CYAN, TRI_FLAG_EMISSIVE);

  /* 19: MESH_REPAIR_PAD -- Pulsing field repair & coolant pylon */
  m = &g_meshes[MESH_REPAIR_PAD];
  mesh_begin(m);
  add_frustum(m, 0, 0, 0, 180, 180, 140, 140, 48, 0, 0,
              MAT_ALLY_COBALT, MAT_SHIELD_EMERALD, MAT_ALLY_TRIM, MAT_ALLY_COBALT, 0);
  add_octahedron(m, 0, 170, 0, 68, 115, 68, MAT_PLASMA_GREEN, TRI_FLAG_EMISSIVE);

  /* 20..24: BOSS -- THE AEGIS LEVIATHAN (Core + 4 Destructible Subsystems) */
  m = &g_meshes[MESH_BOSS_CORE];
  mesh_begin(m);
  add_frustum(m, 0, -110, 0, 420, 680, 290, 510, 280, 0, 50,
              MAT_BOSS_OBSIDIAN, MAT_BOSS_GOLD, MAT_PLASMA_CRIMSON, MAT_THRUSTER_CYAN, 0);
  /* Glowing vulnerable crimson reactor heart at front-lower bow */
  add_octahedron(m, 0, 20, 690, 165, 145, 145, MAT_PLASMA_CRIMSON, TRI_FLAG_EMISSIVE);

  m = &g_meshes[MESH_BOSS_WING_L];
  mesh_begin(m);
  add_frustum(m, -620, -40, -30, 260, 390, 180, 280, 145, -70, -40,
              MAT_ENEMY_CRIMSON, MAT_BOSS_GOLD, MAT_PLASMA_AMBER, MAT_THRUSTER_CYAN, 0);
  add_frustum(m, -720, -20, 310, 55, 180, 40, 180, 65, 0, 0,
              MAT_CHROME, MAT_WHITE_HOT, MAT_PLASMA_CRIMSON, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_BOSS_WING_R];
  mesh_begin(m);
  add_frustum(m, 620, -40, -30, 260, 390, 180, 280, 145, 70, -40,
              MAT_ENEMY_CRIMSON, MAT_BOSS_GOLD, MAT_PLASMA_AMBER, MAT_THRUSTER_CYAN, 0);
  add_frustum(m, 720, -20, 310, 55, 180, 40, 180, 65, 0, 0,
              MAT_CHROME, MAT_WHITE_HOT, MAT_PLASMA_CRIMSON, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_BOSS_BELLY];
  mesh_begin(m);
  add_frustum(m, 0, -260, 80, 230, 280, 280, 320, 155, 0, 0,
              MAT_STEEL_DARK, MAT_BOSS_OBSIDIAN, MAT_PLASMA_AMBER, MAT_BOSS_GOLD, 0);

  m = &g_meshes[MESH_BOSS_DORSAL];
  mesh_begin(m);
  add_frustum(m, 0, 170, -80, 210, 260, 120, 160, 180, 0, -30,
              MAT_BOSS_GOLD, MAT_BOSS_OBSIDIAN, MAT_SHIELD_BLUE, MAT_BOSS_GOLD, 0);
  add_octahedron(m, 0, 450, -95, 130, 175, 130, MAT_SHIELD_BLUE, TRI_FLAG_EMISSIVE);

  /* 25: MESH_DEBRIS_PLATE -- Tumbling 3D armor wreckage shard */
  m = &g_meshes[MESH_DEBRIS_PLATE];
  mesh_begin(m);
  add_frustum(m, 0, -12, 0, 95, 130, 75, 105, 24, 15, -10,
              MAT_STEEL_MID, MAT_ENEMY_CRIMSON, MAT_SCORCH, MAT_HAZARD_GOLD,
              TRI_FLAG_HULL_TINT);

  /* 26: MESH_MISSILE -- 3D finned warhead */
  m = &g_meshes[MESH_MISSILE];
  mesh_begin(m);
  add_frustum(m, 0, -22, 0, 28, 120, 18, 95, 44, 0, 20,
              MAT_WHITE_HOT, MAT_CHROME, MAT_PLASMA_CRIMSON, MAT_PLASMA_AMBER,
              TRI_FLAG_EMISSIVE);

  /* 27: MESH_SHIELD_DOME -- Translucent 8-sided geodesic energy dome */
  m = &g_meshes[MESH_SHIELD_DOME];
  mesh_begin(m);
  {
    int v_top = add_v(m, 0, 256, 0);
    int ring1[8];
    int ring0[8];
    for (int i = 0; i < 8; ++i) {
      int ang = i * 512;
      int c = icos(ang) >> 8;
      int s = isin(ang) >> 8;
      ring1[i] = add_v(m, (c * 180) >> 8, 175, (s * 180) >> 8);
      ring0[i] = add_v(m, c, 0, s);
    }
    for (int i = 0; i < 8; ++i) {
      int n = (i + 1) & 7;
      /* Note: angles go +Z -> +X clockwise from top; check outward winding */
      add_tri(m, ring1[n], v_top, ring1[i], MAT_SHIELD_BLUE, TRI_FLAG_EMISSIVE);
      add_quad(m, ring0[n], ring1[n], ring1[i], ring0[i], MAT_SHIELD_BLUE, TRI_FLAG_EMISSIVE);
    }
  }

  /* 28 & 29: First-person 3D Cockpit Left/Right Weapon Pods */
  m = &g_meshes[MESH_COCKPIT_GUN_L];
  mesh_begin(m);
  add_frustum(m, 0, -28, 0, 38, 190, 28, 175, 52, 6, 0,
              MAT_STEEL_MID, MAT_PLAYER_HULL, MAT_CHROME, MAT_STEEL_DARK,
              TRI_FLAG_HULL_TINT);
  add_frustum(m, 8, -12, 230, 14, 95, 12, 95, 22, 0, 0,
              MAT_CHROME, MAT_WHITE_HOT, MAT_THRUSTER_CYAN, MAT_STEEL_DARK, 0);

  m = &g_meshes[MESH_COCKPIT_GUN_R];
  mesh_begin(m);
  add_frustum(m, 0, -28, 0, 38, 190, 28, 175, 52, -6, 0,
              MAT_STEEL_MID, MAT_PLAYER_HULL, MAT_CHROME, MAT_STEEL_DARK,
              TRI_FLAG_HULL_TINT);
  add_frustum(m, -8, -12, 230, 14, 95, 12, 95, 22, 0, 0,
              MAT_CHROME, MAT_WHITE_HOT, MAT_THRUSTER_CYAN, MAT_STEEL_DARK, 0);

  /* 30: MESH_ROCK_SPIRE -- Natural Dioptase crystal monolith */
  m = &g_meshes[MESH_ROCK_SPIRE];
  mesh_begin(m);
  add_frustum(m, 0, 0, 0, 165, 165, 35, 35, 580, 25, -20,
              MAT_CRYSTAL_EMERALD, MAT_CRYSTAL_BRIGHT, MAT_CRYSTAL_EMERALD, MAT_ROCK_DARK, 0);
  add_frustum(m, 110, 0, 60, 95, 95, 20, 20, 340, 40, 25,
              MAT_CRYSTAL_BRIGHT, MAT_WHITE_HOT, MAT_CRYSTAL_EMERALD, MAT_ROCK_MID, 0);

  /* 31: MESH_GATE_ARCH -- Enemy warp gate arch for Convoy Ambush */
  m = &g_meshes[MESH_GATE_ARCH];
  mesh_begin(m);
  add_frustum(m, -380, 0, 0, 85, 95, 65, 75, 560, 30, 0,
              MAT_BOSS_OBSIDIAN, MAT_BOSS_GOLD, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);
  add_frustum(m, 380, 0, 0, 85, 95, 65, 75, 560, -30, 0,
              MAT_BOSS_OBSIDIAN, MAT_BOSS_GOLD, MAT_HAZARD_GOLD, MAT_STEEL_DARK, 0);
  add_frustum(m, 0, 520, 0, 460, 90, 410, 75, 110, 0, 0,
              MAT_BOSS_GOLD, MAT_BOSS_OBSIDIAN, MAT_PLASMA_CRIMSON, MAT_PLASMA_CRIMSON,
              TRI_FLAG_EMISSIVE);
}

/* Base RGB (0..255 each) for the 64 materials before lighting & biome fog. */
static void get_material_rgb(int mat, int biome_id, int* r, int* g, int* b) {
  switch (mat) {
    case MAT_ROCK_DARK:
      if (biome_id == BIOME_ASHFALL)   { *r = 68;  *g = 42;  *b = 38;  return; }
      if (biome_id == BIOME_FROSTBITE) { *r = 56;  *g = 74;  *b = 104; return; }
      if (biome_id == BIOME_OBSIDIAN)  { *r = 34;  *g = 36;  *b = 54;  return; }
      if (biome_id == BIOME_CALDERA)   { *r = 46;  *g = 62;  *b = 44;  return; }
      if (biome_id == BIOME_CITADEL)   { *r = 52;  *g = 40;  *b = 58;  return; }
      *r = 48; *g = 62; *b = 58; return;
    case MAT_ROCK_MID:
      if (biome_id == BIOME_ASHFALL)   { *r = 112; *g = 68;  *b = 54;  return; }
      if (biome_id == BIOME_FROSTBITE) { *r = 98;  *g = 128; *b = 168; return; }
      if (biome_id == BIOME_OBSIDIAN)  { *r = 58;  *g = 62;  *b = 88;  return; }
      if (biome_id == BIOME_CALDERA)   { *r = 78;  *g = 98;  *b = 68;  return; }
      if (biome_id == BIOME_CITADEL)   { *r = 86;  *g = 68;  *b = 92;  return; }
      *r = 78; *g = 98; *b = 88; return;
    case MAT_ROCK_LIGHT:
      if (biome_id == BIOME_ASHFALL)   { *r = 158; *g = 98;  *b = 72;  return; }
      if (biome_id == BIOME_FROSTBITE) { *r = 164; *g = 196; *b = 232; return; }
      if (biome_id == BIOME_OBSIDIAN)  { *r = 88;  *g = 96;  *b = 132; return; }
      *r = 118; *g = 142; *b = 124; return;
    case MAT_GRASS_MOSS:      *r = 52;  *g = 142; *b = 86;  return;
    case MAT_CRYSTAL_EMERALD: *r = 24;  *g = 212; *b = 148; return;
    case MAT_CRYSTAL_BRIGHT:  *r = 96;  *g = 255; *b = 204; return;
    case MAT_SAND_ASH:        *r = 132; *g = 104; *b = 82;  return;
    case MAT_LAVA_GLOW:       *r = 255; *g = 108; *b = 24;  return;
    case MAT_ICE_DARK:        *r = 72;  *g = 138; *b = 198; return;
    case MAT_ICE_BRIGHT:      *r = 148; *g = 220; *b = 255; return;
    case MAT_SNOW:            *r = 224; *g = 238; *b = 252; return;
    case MAT_SCORCH:          *r = 32;  *g = 28;  *b = 28;  return;
    case MAT_STEEL_DARK:      *r = 58;  *g = 66;  *b = 78;  return;
    case MAT_STEEL_MID:       *r = 104; *g = 116; *b = 134; return;
    case MAT_STEEL_LIGHT:     *r = 164; *g = 178; *b = 196; return;
    case MAT_CHROME:          *r = 218; *g = 230; *b = 246; return;
    case MAT_HAZARD_GOLD:     *r = 238; *g = 186; *b = 38;  return;
    case MAT_PLAYER_HULL:     *r = 36;  *g = 168; *b = 126; return;
    case MAT_PLAYER_TRIM:     *r = 110; *g = 236; *b = 186; return;
    case MAT_ALLY_COBALT:     *r = 46;  *g = 122; *b = 228; return;
    case MAT_ALLY_TRIM:       *r = 128; *g = 198; *b = 255; return;
    case MAT_ENEMY_CRIMSON:   *r = 214; *g = 46;  *b = 56;  return;
    case MAT_ENEMY_DARK:      *r = 88;  *g = 34;  *b = 44;  return;
    case MAT_ENEMY_ORANGE:    *r = 242; *g = 118; *b = 38;  return;
    case MAT_ENEMY_PURPLE:    *r = 148; *g = 56;  *b = 188; return;
    case MAT_BOSS_OBSIDIAN:   *r = 48;  *g = 38;  *b = 64;  return;
    case MAT_BOSS_GOLD:       *r = 246; *g = 196; *b = 64;  return;
    case MAT_COCKPIT_GLASS:   *r = 76;  *g = 218; *b = 244; return;
    case MAT_THRUSTER_CYAN:   *r = 64;  *g = 242; *b = 255; return;
    case MAT_PLASMA_GREEN:    *r = 72;  *g = 255; *b = 144; return;
    case MAT_PLASMA_AMBER:    *r = 255; *g = 178; *b = 48;  return;
    case MAT_PLASMA_CRIMSON:  *r = 255; *g = 64;  *b = 92;  return;
    case MAT_RAIL_CYAN:       *r = 148; *g = 248; *b = 255; return;
    case MAT_SHIELD_BLUE:     *r = 78;  *g = 178; *b = 255; return;
    case MAT_SHIELD_EMERALD:  *r = 64;  *g = 244; *b = 178; return;
    case MAT_WHITE_HOT:       *r = 255; *g = 252; *b = 238; return;
    case MAT_SMOKE_DARK:      *r = 64;  *g = 64;  *b = 72;  return;
    case MAT_SMOKE_LIGHT:     *r = 148; *g = 152; *b = 162; return;
    case MAT_ACID_GREEN:      *r = 154; *g = 242; *b = 44;  return;
    case MAT_COPPER:          *r = 192; *g = 116; *b = 64;  return;
    case MAT_RADAR_GREEN:     *r = 48;  *g = 232; *b = 112; return;
    default:                  *r = 128; *g = 128; *b = 128; return;
  }
}

/* Horizon fog RGB for each of the 6 campaign biomes. */
static void get_biome_fog_rgb(int biome_id, int* fr, int* fg, int* fb) {
  switch (biome_id) {
    case BIOME_EMERALD:   *fr = 28;  *fg = 64;  *fb = 76;  return;
    case BIOME_ASHFALL:   *fr = 96;  *fg = 42;  *fb = 28;  return;
    case BIOME_FROSTBITE: *fr = 124; *fg = 168; *fb = 214; return;
    case BIOME_OBSIDIAN:  *fr = 18;  *fg = 22;  *fb = 46;  return;
    case BIOME_CALDERA:   *fr = 44;  *fg = 76;  *fb = 42;  return;
    case BIOME_CITADEL:   *fr = 64;  *fg = 26;  *fb = 48;  return;
    default:              *fr = 32;  *fg = 48;  *fb = 64;  return;
  }
}

/* Populate shade_lut (64 mats x 4 fog tiers x 16 shades) and 8 micro-textures. */
void build_biome_palette(struct RenderShare* share, int biome_id) {
  int fr, fg, fb;
  get_biome_fog_rgb(biome_id, &fr, &fg, &fb);

  int fog_weights[FOG_TIERS];
  fog_weights[0] = 0;    /* near: crisp material colors */
  fog_weights[1] = 56;   /* mid:  ~22% atmospheric perspective */
  fog_weights[2] = 124;  /* far:  ~48% atmospheric perspective */
  fog_weights[3] = 196;  /* edge: ~76% horizon blend */

  for (int mat = 0; mat < NUM_MATERIALS; ++mat) {
    int mr, mg, mb;
    get_material_rgb(mat, biome_id, &mr, &mg, &mb);
    bool unit_mat = (mat >= MAT_HAZARD_GOLD && mat <= MAT_WHITE_HOT);

    for (int ft = 0; ft < FOG_TIERS; ++ft) {
      int fw = fog_weights[ft];
      if (unit_mat && ft <= 2) fw >>= 1;
      for (int sh = 0; sh < SHADE_LEVELS; ++sh) {
        /* Shade 0..12 scales ambient->diffuse (22%..105%), 13..15 adds specular highlight */
        int scale = 56 + sh * 17; /* 56..311 out of 256 */
        int spec = sh > 12 ? (sh - 12) * 26 : 0;

        int lr = ((mr * scale) >> 8) + spec;
        int lg = ((mg * scale) >> 8) + spec;
        int lb = ((mb * scale) >> 8) + spec;
        if (lr > 255) lr = 255;
        if (lg > 255) lg = 255;
        if (lb > 255) lb = 255;

        int rr = ((lr * (256 - fw)) + fr * fw) >> 8;
        int gg = ((lg * (256 - fw)) + fg * fw) >> 8;
        int bb = ((lb * (256 - fw)) + fb * fw) >> 8;

        share->shade_lut[mat * SHADE_STRIDE + ft * SHADE_LEVELS + sh] =
            (unsigned short)RGB12(rr >> 4, gg >> 4, bb >> 4);
      }
    }
  }

  /* Build the 8 16x16 procedural surface micro-textures (material IDs). */
  unsigned seed = 0xC0FFEE42u;
  for (int t = 0; t < TEX_COUNT; ++t) {
    unsigned char* dst = &share->textures[t * 256];
    for (int y = 0; y < 16; ++y) {
      for (int x = 0; x < 16; ++x) {
        unsigned r = rng_next(&seed) & 255;
        unsigned char m = MAT_ROCK_MID;
        switch (t) {
          case TTEX_BASALT:
            m = r < 65 ? MAT_ROCK_DARK : (r > 205 ? MAT_ROCK_LIGHT : MAT_ROCK_MID);
            if (((x + y * 3) & 15) == 0) m = MAT_ROCK_DARK;
            break;
          case TTEX_MOSS_ROCK:
            if (biome_id == BIOME_FROSTBITE) {
              m = r < 90 ? MAT_SNOW : (r < 180 ? MAT_ROCK_LIGHT : MAT_ROCK_MID);
            } else if (biome_id == BIOME_ASHFALL) {
              m = r < 90 ? MAT_SAND_ASH : (r < 190 ? MAT_ROCK_MID : MAT_ROCK_DARK);
            } else if (biome_id == BIOME_OBSIDIAN || biome_id == BIOME_CITADEL) {
              m = r < 70 ? MAT_ROCK_LIGHT : (r < 180 ? MAT_ROCK_MID : MAT_ROCK_DARK);
            } else {
              m = r < 120 ? MAT_GRASS_MOSS : (r < 200 ? MAT_ROCK_MID : MAT_ROCK_LIGHT);
            }
            break;
          case TTEX_CRYSTAL_VEIN:
            m = MAT_ROCK_DARK;
            if (((x - y) & 7) <= 1 || ((x + y * 2) & 11) == 0) {
              m = (r & 1) ? MAT_CRYSTAL_BRIGHT : MAT_CRYSTAL_EMERALD;
            }
            break;
          case TTEX_ASH_LAVA:
            m = r < 80 ? MAT_SCORCH : MAT_ROCK_DARK;
            if (((x + (y >> 1)) & 7) <= 1 || ((y * 3 - x) & 15) <= 1) {
              m = r > 140 ? MAT_WHITE_HOT : MAT_LAVA_GLOW;
            }
            break;
          case TTEX_GLACIER_ICE:
            m = r < 70 ? MAT_ICE_BRIGHT : (r < 200 ? MAT_ICE_DARK : MAT_SNOW);
            if (((x + y) & 15) == 0) m = MAT_WHITE_HOT;
            break;
          case TTEX_STEEL_DECK:
            m = MAT_STEEL_MID;
            if (x == 0 || y == 0) m = MAT_STEEL_DARK;
            else if (x == 1 || y == 1) m = MAT_STEEL_LIGHT;
            else if ((y == 14 || y == 15) && ((x + y) & 3) < 2) m = MAT_HAZARD_GOLD;
            else if ((x == 4 || x == 12) && (y == 4 || y == 12)) m = MAT_CHROME;
            break;
          case TTEX_SCORCHED:
            m = r < 165 ? MAT_SCORCH : (r < 235 ? MAT_ROCK_DARK : MAT_LAVA_GLOW);
            break;
          case TTEX_ACID_BED:
            m = r < 120 ? MAT_ACID_GREEN : (r < 210 ? MAT_CRYSTAL_EMERALD : MAT_ROCK_DARK);
            break;
        }
        dst[y * 16 + x] = m;
      }
    }
  }
}
