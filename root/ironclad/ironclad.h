#ifndef IRONCLAD_H
#define IRONCLAD_H

/*
 * IRONCLAD: Bastion of the Shard
 * Signed by gemini-4-carbon
 *
 * True 3D Z-buffered Gouraud & micro-textured polygon hover-tank/mech combat
 * game and tactical battlefield commander for Dioptase-OS.
 *
 * Hardware contracts relied upon:
 *   - docs/ISA.md: mul, mulh, mulhu, div, clz, cmov<cc>, fada, 32-bit word/half
 *     aligned memory accesses.
 *   - docs/abi.md: r1-r8 args, r1 return, r20-r27 callee-saved.
 *   - docs/mem_map.md & Dioptase-OS/docs/syscalls.md:
 *     * Pixel framebuffer (get_pixel_fb): 320x240 0x0BGR 12-bit pixels,
 *       only pixels 0..75775 (rows 0..235 + 256 px of 236) mapped in user mode.
 *     * Tile framebuffer (get_tile_fb) & tilemap (get_tilemap): 80x60 grid
 *       at scale 0 (8x8 screen pixels per tile), giving crisp 640x480 HUD
 *       text and tactical panels over the 2x-scaled 320x240 pixel framebuffer.
 *     * Spritemap (get_spritemap): 16 hardware 32x32 sprites in 640x480 coords,
 *       0xF000 transparent, sprite 15 on top of sprite 0.
 *     * Audio ring (audio_open/write/buffered/close): 25,000 Hz mono s16le PCM.
 */

#include "../crt/stdbool.h"
#include "../crt/stddef.h"

/* ---- Fixed-Point (16.16) & Angle Conventions ---- */
#define FIX_SHIFT 16
#define FIX_ONE 65536
#define FIX_HALF 32768
#define ANGLE_BITS 12
#define ANGLE_COUNT 4096
#define ANGLE_MASK 4095
#define ANGLE_QUARTER 1024
#define ANGLE_HALF 2048

/* ---- Display & Band-Rasterizer Layout ----
 * Pixel framebuffer is 320x240 at scale 0 (2x screen pixels -> 640x480).
 * User-mapped range ends in row 236 (PIXEL_FB_USER_PIXELS = 75776), so:
 *   - Rows 0..199   (320x200): 3D viewport, split into 10 horizontal bands of
 *     320x20 pixels. One band's color + 1/z buffers occupy 25,600 bytes
 *     (6.25 pages), staying inside the 16-entry hardware TLB.
 *   - Rows 200..231 (320x32):  Armored cockpit dashboard & topographic radar.
 *   - Rows 232..239 (320x8):   Covered by opaque tile-layer status trim so we
 *     never touch unmapped pixel rows 236..239.
 * Tile layer runs at scale 0 (80x60 tiles of 8x8 screen pixels = full 640x480
 * hi-res HUD typography, tactical map labels, and title emblem). */
#define SCREEN_W 640
#define SCREEN_H 480
#define FB_W 320
#define VIEW_W 320
#define VIEW_H 200
#define VIEW_CX 160
#define VIEW_CY 100
#define DASH_Y 200
#define DASH_H 32
#define SAFE_FB_ROWS 232

#define BAND_H 20
#define NUM_BANDS 10
#define BAND_PIXELS 6400
#define BAND_WORDS 3200

/* Tile layer constants (docs/mem_map.md: 80x60 entries, 256 8x8 tiles). */
#define TILE_COLS 80
#define TILE_ROWS 60
#define TILE_PIXELS 64
#define TILE_TRANSPARENT 0xF000
#define TILE_FG_COLORED 0xC000

/* Reserved tile indices in the 256-tile hardware tilemap. */
#define TILE_IDX_EMPTY 0
#define TILE_IDX_BLACK 1
#define TILE_IDX_SOLID 2
#define TILE_IDX_PANEL_BG 3
#define TILE_IDX_PANEL_TOP 4
#define TILE_IDX_PANEL_BOT 5
#define TILE_IDX_PANEL_L 6
#define TILE_IDX_PANEL_R 7
#define TILE_IDX_BAR_BASE 8       /* 8..16: 0..8 px horizontal bar fill */
#define TILE_IDX_LOGO_BASE 17     /* 17..19: beveled 3D metallic emblem tiles */
#define TILE_IDX_ASCII_BASE 32    /* 32..126: outlined glyphs (transparent bg) */
#define TILE_IDX_OPAQUE_ASCII 128 /* 128..222: outlined glyphs (opaque panel bg) */

/* Hardware sprite assignments (0..15, higher index draws on top). */
#define SPR_ENEMY_BASE 0          /* 0..5: 3D hostile HUD target brackets */
#define SPR_ENEMY_COUNT 6
#define SPR_WAYPOINT 8
#define SPR_WARN 9
#define SPR_LOCK0 10
#define SPR_LOCK1 11
#define SPR_LOCK2 12
#define SPR_LOCK3 13
#define SPR_LEAD_PIP 14
#define SPR_RETICLE 15
#define SPR_OFFSCREEN 1000

/* 12-bit 0x0BGR color pack macro (docs/mem_map.md: R in [3:0], G [7:4], B [11:8]). */
#define RGB12(r, g, b) (((((b) & 0xF) << 8) | (((g) & 0xF) << 4) | ((r) & 0xF)))

/* ---- 3D Projection & Depth Constants ----
 * Camera space: +X right, +Y up, +Z forward.
 * inv_z = INVZ_NUM / (vz >> 4), clamped to 1..65535 so larger inv_z = nearer. */
#define FOCAL_PX 180
#define Z_NEAR 24576            /* 0.375 in 16.16 */
#define Z_FAR (104 * FIX_ONE)   /* 104.0 world units */
#define INVZ_NUM 96000000       /* at Z_NEAR (vz>>4 = 1536), inv_z = 62500 */

/* ---- Shading & Material Palette ----
 * 64 material slots x 64 shade entries (16 light levels x 4 distance-fog tiers).
 * Textured triangles index 8 procedural 16x16 micro-textures of material IDs. */
#define NUM_MATERIALS 64
#define SHADE_LEVELS 16
#define FOG_TIERS 4
#define SHADE_STRIDE 64         /* FOG_TIERS * SHADE_LEVELS */
#define SHADE_LUT_LEN 4096      /* NUM_MATERIALS * SHADE_STRIDE */
#define TEX_COUNT 8
#define TEX_DIM 16
#define TEX_MASK 15
#define TEX_STORAGE_LEN 2048    /* TEX_COUNT * TEX_DIM * TEX_DIM */

/* Material palette IDs (0..63). */
enum MaterialId {
  MAT_ROCK_DARK = 0,
  MAT_ROCK_MID = 1,
  MAT_ROCK_LIGHT = 2,
  MAT_GRASS_MOSS = 3,
  MAT_CRYSTAL_EMERALD = 4,
  MAT_CRYSTAL_BRIGHT = 5,
  MAT_SAND_ASH = 6,
  MAT_LAVA_GLOW = 7,
  MAT_ICE_DARK = 8,
  MAT_ICE_BRIGHT = 9,
  MAT_SNOW = 10,
  MAT_SCORCH = 11,
  MAT_STEEL_DARK = 12,
  MAT_STEEL_MID = 13,
  MAT_STEEL_LIGHT = 14,
  MAT_CHROME = 15,
  MAT_HAZARD_GOLD = 16,
  MAT_PLAYER_HULL = 17,
  MAT_PLAYER_TRIM = 18,
  MAT_ALLY_COBALT = 19,
  MAT_ALLY_TRIM = 20,
  MAT_ENEMY_CRIMSON = 21,
  MAT_ENEMY_DARK = 22,
  MAT_ENEMY_ORANGE = 23,
  MAT_ENEMY_PURPLE = 24,
  MAT_BOSS_OBSIDIAN = 25,
  MAT_BOSS_GOLD = 26,
  MAT_COCKPIT_GLASS = 27,
  MAT_THRUSTER_CYAN = 28,
  MAT_PLASMA_GREEN = 29,
  MAT_PLASMA_AMBER = 30,
  MAT_PLASMA_CRIMSON = 31,
  MAT_RAIL_CYAN = 32,
  MAT_SHIELD_BLUE = 33,
  MAT_SHIELD_EMERALD = 34,
  MAT_WHITE_HOT = 35,
  MAT_SMOKE_DARK = 36,
  MAT_SMOKE_LIGHT = 37,
  MAT_ACID_GREEN = 38,
  MAT_COPPER = 39,
  MAT_RADAR_GREEN = 40
};

/* Procedural micro-texture IDs for terrain & fortress surfaces. */
enum TerrainTexId {
  TTEX_BASALT = 0,
  TTEX_MOSS_ROCK = 1,
  TTEX_CRYSTAL_VEIN = 2,
  TTEX_ASH_LAVA = 3,
  TTEX_GLACIER_ICE = 4,
  TTEX_STEEL_DECK = 5,
  TTEX_SCORCHED = 6,
  TTEX_ACID_BED = 7
};

/* ---- Terrain Grid ----
 * 64x64 vertex grid (wrapping modulo 64 so you can never fall off the world,
 * while sector objectives sit inside the central 192x192 arena).
 * Each cell is 4.0 world units (256.0 x 256.0 total world). */
#define TERRAIN_DIM 64
#define TERRAIN_MASK 63
#define TERRAIN_SHIFT 6
#define TERRAIN_CELLS 4096      /* TERRAIN_DIM * TERRAIN_DIM */
#define CELL_UNITS 4
#define CELL_SHIFT 18           /* 4 * 65536 = 262144 = 1 << 18 */
#define CELL_FIX (1 << CELL_SHIFT)
#define WORLD_HALF (128 * FIX_ONE)

/* ---- 3D Math Types ---- */

/* 3D vector in 16.16 fixed point (or 2.14 unit normal). */
struct Vec3 {
  int x;
  int y;
  int z;
};

/* Orthonormal 3x3 rotation matrix with entries in 16.16 fixed point. */
struct Mat3 {
  int m[3][3];
};

/* Camera pose, velocity, and precomputed basis matrices. */
struct Camera {
  struct Vec3 pos;
  int yaw;
  int pitch;
  int roll;
  int fov_focal;
  struct Mat3 view;     /* world-to-camera rotation */
  struct Mat3 inv_view; /* camera-to-world rotation */
};

/* ---- 3D Mesh Representation ---- */
#define MAX_MESH_VERTS 96
#define MAX_MESH_TRIS 144

/* Compact model-space vertex in 8.8 fixed point (1 = 1/256 world unit). */
struct MeshVert {
  short x;
  short y;
  short z;
  short pad;
};

#define TRI_FLAG_EMISSIVE 1     /* ignores shadow, stays bright at distance */
#define TRI_FLAG_DOUBLE   2     /* disable backface cull */
#define TRI_FLAG_HULL_TINT 4    /* remap material to unit's custom paint */

/* Model triangle with vertex indices, material, flags, and facet normal (8.8). */
struct MeshTri {
  unsigned char v0;
  unsigned char v1;
  unsigned char v2;
  unsigned char mat;
  short nx;
  short ny;
  short nz;
  unsigned short flags;
};

/* Static or procedurally built 3D polyhedral part. */
struct Mesh {
  int vert_count;
  int tri_count;
  int radius_fix;               /* bounding sphere radius in 16.16 */
  struct MeshVert verts[MAX_MESH_VERTS];
  struct MeshTri tris[MAX_MESH_TRIS];
};

/* Identifiers for all 32 procedural 3D polyhedral meshes. */
enum MeshId {
  MESH_TANK_HULL = 0,
  MESH_TANK_TURRET = 1,
  MESH_TANK_BARRELS = 2,
  MESH_SCOUT = 3,
  MESH_GOLIATH_HULL = 4,
  MESH_GOLIATH_TURRET = 5,
  MESH_STRIDER_PELVIS = 6,
  MESH_STRIDER_THIGH = 7,
  MESH_STRIDER_SHIN = 8,
  MESH_STRIDER_TORSO = 9,
  MESH_GUNSHIP = 10,
  MESH_TURRET_BASE = 11,
  MESH_TURRET_HEAD = 12,
  MESH_RADAR_BASE = 13,
  MESH_RADAR_DISH = 14,
  MESH_PYLON_CAGE = 15,
  MESH_CRYSTAL_OCTA = 16,
  MESH_HAULER = 17,
  MESH_EXTRACTOR = 18,
  MESH_REPAIR_PAD = 19,
  MESH_BOSS_CORE = 20,
  MESH_BOSS_WING_L = 21,
  MESH_BOSS_WING_R = 22,
  MESH_BOSS_BELLY = 23,
  MESH_BOSS_DORSAL = 24,
  MESH_DEBRIS_PLATE = 25,
  MESH_MISSILE = 26,
  MESH_SHIELD_DOME = 27,
  MESH_COCKPIT_GUN_L = 28,
  MESH_COCKPIT_GUN_R = 29,
  MESH_ROCK_SPIRE = 30,
  MESH_GATE_ARCH = 31
};
#define MESH_COUNT 32

/* ---- Screen-Space Binned Primitives (Shared Across Render Cores) ---- */
#define MAX_SCREEN_TRIS 2048
#define MAX_BIN_INDICES 8192
#define MAX_SCREEN_FX 384
#define MAX_FX_BIN_INDICES 1536
#define SKY_ROWS_LEN 264        /* VIEW_H + 64 */

/* Rasterization modes for a projected screen triangle. */
#define RMODE_GOURAUD 0         /* smooth Gouraud shaded material */
#define RMODE_TERRAIN_TEX 1     /* Gouraud + 16x16 procedural micro-texture */
#define RMODE_TRANSLUCENT 2     /* 50% additive/alpha forcefield & glass (no Z write) */

/* Projected, clipped screen-space triangle ready for band rasterization.
 * Size is 32 bytes (8 words) for word-aligned shared-memory copies. */
struct ScreenTri {
  short x0;
  short y0;
  short x1;
  short y1;
  short x2;
  short y2;
  unsigned short z0;
  unsigned short z1;
  unsigned short z2;
  unsigned char l0;
  unsigned char l1;
  unsigned char l2;
  unsigned char mat;
  unsigned char mode;
  unsigned char fog_tier;
  unsigned char u0;
  unsigned char v0;
  unsigned char u1;
  unsigned char v1;
  unsigned char u2;
  unsigned char v2;
  unsigned short pad;
};

#define FX_ORB_GLOW 0           /* bright core + soft outer halo */
#define FX_SMOKE 1              /* darkened / grey dithered puff */
#define FX_SPARK 2              /* crisp hot pixel / diamond */
#define FX_RING_H 3             /* horizontal perspective ellipse ring */
#define FX_ENEMY_BOLT 4         /* opaque crimson-magenta core + dark rim */

/* Z-tested glowing 3D particle / plasma orb / explosion / beam node.
 * Drawn after solid geometry in each band without overwriting inv_z. */
struct ScreenFx {
  short cx;
  short cy;
  short rx;
  short ry;
  unsigned short inv_z;
  unsigned short inner_col;
  unsigned short outer_col;
  unsigned char kind;
  unsigned char pad;
};

#define MAX_POINT_LIGHTS 16

/* Dynamic 3D point light in world space (plasma bolts, explosions, crystals). */
struct PointLight {
  int x;
  int y;
  int z;
  int inv_rad_sq;               /* scaling factor for squared distance falloff */
  int radius;
  int intensity;                /* 0..16 extra light levels */
};

#define RENDER_WORKERS 2

/* Shared frame state mapped with MMAP_SHARED across main + 2 worker processes.
 * Every field is 4-byte aligned so atomic operations and copy_words are safe. */
struct RenderShare {
  int frame_seq;                /* published by game process to start rasterizing */
  int next_band;                /* atomically incremented (0..NUM_BANDS-1) */
  int done_seq[RENDER_WORKERS]; /* set to frame_seq when worker sees all bands done */
  int quit;                     /* 1 when exiting cleanly */
  int heartbeat;                /* refreshed VGA frame counter */

  /* Sky & horizon parameters for this frame */
  int horizon_y;                /* horizon scanline at center X */
  int roll_slope;               /* dy/dx of horizon in 8.8 fixed point */
  int cam_yaw;
  int sky_flash;                /* 0..15 lightning / ion-strike flash */
  int biome_id;
  unsigned short sky_rows[SKY_ROWS_LEN]; /* precomputed vertical sky/ground gradient */
  short mountain_h[VIEW_W];     /* panoramic mountain height per X column */
  short col_horizon_y[VIEW_W];  /* precomputed tilted horizon Y per X column */
  short col_mtn_top[VIEW_W];    /* precomputed mountain ridge top Y per X column */
  int sky_flat_top_y;           /* scanlines < this have pure uniform sky color */
  int sky_flat_bot_y;           /* scanlines >= this have pure uniform ground fog */
  unsigned short mountain_col;
  unsigned short mountain_lit;

  /* Star/moon backdrop */
  int moon_x;
  int moon_y;
  int moon_r;
  unsigned short moon_col;
  unsigned short moon_pad;

  /* Binned triangles */
  int tri_count;
  int band_tri_start[NUM_BANDS];
  int band_tri_count[NUM_BANDS];
  unsigned short band_tri_idx[MAX_BIN_INDICES];
  struct ScreenTri tris[MAX_SCREEN_TRIS];

  /* Binned Z-tested volumetric FX */
  int fx_count;
  int band_fx_start[NUM_BANDS];
  int band_fx_count[NUM_BANDS];
  unsigned short band_fx_idx[MAX_FX_BIN_INDICES];
  struct ScreenFx fx[MAX_SCREEN_FX];

  /* Shared shading & texture tables so workers use identical biome fog ramps */
  unsigned short shade_lut[SHADE_LUT_LEN];
  unsigned char textures[TEX_STORAGE_LEN];
};

/* ---- Gameplay & World Entities ---- */
#define MAX_UNITS 48
#define MAX_PROJS 96
#define MAX_PARTICLES 160
#define MAX_SCRAP 40

/* Faction allegiance for units and projectiles. */
enum TeamId {
  TEAM_ALLY = 0,
  TEAM_ENEMY = 1,
  TEAM_NEUTRAL = 2
};

/* Entity archetypes in the 3D battlefield. */
enum UnitKind {
  UNIT_NONE = 0,
  UNIT_PLAYER = 1,
  UNIT_SCOUT = 2,
  UNIT_GOLIATH = 3,
  UNIT_STRIDER = 4,
  UNIT_GUNSHIP = 5,
  UNIT_TURRET = 6,
  UNIT_RADAR = 7,
  UNIT_SHIELD_PYLON = 8,
  UNIT_HAULER = 9,
  UNIT_EXTRACTOR = 10,
  UNIT_WINGMAN = 11,
  UNIT_SENTINEL = 12,
  UNIT_REPAIR_BEACON = 13,
  UNIT_BOSS_LEVIATHAN = 14,
  UNIT_ROCK_SPIRE = 15,
  UNIT_WARP_GATE = 16
};

/* Selectable heavy ordnance slots for the player hover-tank. */
enum HeavyWeaponId {
  HWEAP_MORTAR = 0,
  HWEAP_RAILGUN = 1,
  HWEAP_SWARM = 2
};
#define HWEAP_COUNT 3

/* Tactical wingman command stances toggled during combat. */
enum WingmanOrder {
  ORDER_ESCORT = 0,
  ORDER_ATTACK = 1,
  ORDER_DEFEND = 2
};

/* Active 3D entity in the world (vehicles, mechs, structures, boss). */
struct Unit {
  int kind;
  int team;
  int spawn_gen;
  struct Vec3 pos;
  struct Vec3 vel;
  int yaw;
  int pitch;
  int roll;
  int turret_yaw;
  int turret_pitch;
  int hp;
  int max_hp;
  int shield;
  int max_shield;
  int shield_delay;
  int radius;
  int cooldown1;
  int cooldown2;
  int ai_state;
  int ai_timer;
  int anim_phase;
  int hit_flash;
  int target_idx;
  int waypoint_idx;
  int objective_flag;           /* 1 = primary mission target */
  /* Boss destructible subsystem HP & hit flash (Left Wing, Right Wing, Belly, Dorsal) */
  int sub_hp[4];
  int sub_flash[4];
  int sub_max_hp;
};

/* Ballistic, energy, and homing ordnance types. */
enum ProjKind {
  PROJ_NONE = 0,
  PROJ_AUTOCANNON = 1,
  PROJ_ENEMY_PULSE = 2,
  PROJ_PLASMA_MORTAR = 3,
  PROJ_HOMING_MISSILE = 4,
  PROJ_STRIDER_LASER = 5,
  PROJ_RAIL_SLUG = 6,
  PROJ_ION_STRIKE = 7
};

/* In-flight ballistic bolt, plasma shell, laser lance, or homing missile. */
struct Projectile {
  int kind;
  int team;
  int owner_idx;
  struct Vec3 pos;
  struct Vec3 vel;
  int target_idx;
  int damage;
  int splash_rad;
  int ttl;
  int smoke_tick;
};

/* Volumetric 3D particle, tumbling armor plate, or shockwave ring. */
struct Particle3D {
  int active;
  int kind;                     /* 0=fireball, 1=smoke, 2=spark, 3=debris3d, 4=shockring, 5=ionbeam */
  struct Vec3 pos;
  struct Vec3 vel;
  int rot_yaw;
  int rot_pitch;
  int size;
  int ttl;
  int max_ttl;
  unsigned short col_inner;
  unsigned short col_outer;
  int mat;
};

/* Collectible salvage crystal dropped by destroyed hostiles. */
struct ScrapOrb {
  int active;
  struct Vec3 pos;
  struct Vec3 vel;
  int value;
  int spin;
  int ttl;
};

/* Biome themes for the 6 Campaign Sectors & Skirmish Mode. */
enum BiomeId {
  BIOME_EMERALD = 0,
  BIOME_ASHFALL = 1,
  BIOME_FROSTBITE = 2,
  BIOME_OBSIDIAN = 3,
  BIOME_CALDERA = 4,
  BIOME_CITADEL = 5,
  BIOME_COUNT = 6
};

/* Persistent save & high-score record written to /ironclad/ironclad.dat. */
#define SAVE_MAGIC 0x4952434C   /* "IRCL" */
#define HIGH_SCORE_SLOTS 6

struct SaveData {
  unsigned magic;
  int unlocked_sector;          /* 0..5 */
  int sector_medal[6];          /* 0=none, 1=C, 2=B, 3=A, 4=S */
  int mouse_sens;               /* 1..9, default 5 */
  int hull_paint;               /* 0=Emerald, 1=Cobalt, 2=Silver, 3=Gold */
  int high_scores[HIGH_SCORE_SLOTS];
  int high_sectors[HIGH_SCORE_SLOTS];
};

/* Player rig upgrades & live tactical state. */
struct PlayerState {
  int unit_idx;
  int score;
  int scrap;
  int kills;
  int heavy_weap;
  int heat;                     /* 0..1000 */
  int overheated;
  int boost_fuel;               /* 0..1000 */
  int jump_cd;
  int barrel_toggle;
  int recoil_l;
  int recoil_r;
  int hurt_flash;
  int hurt_dir_yaw;
  int hit_confirm;              /* >0 hitmarker flash, <0 shield deflect */
  int wingman_order;

  /* Aiming reticle in 640x480 screen coordinates */
  int ret_x;
  int ret_y;
  int hovered_unit;
  struct Vec3 aim_world;        /* 3D world point under reticle */

  /* 4-slot homing missile lock-on tracker */
  int lock_targets[4];
  int lock_gens[4];
  int lock_progress[4];         /* 0..30 frames to lock */
  int lock_count;

  /* Campaign rig upgrade levels (0..3 each) */
  int upg_armor;
  int upg_shield;
  int upg_cooling;
  int upg_cannon;
  int upg_thruster;
};

/* ---- Audio Command Protocol (4th Core Synthesizer) ---- */

/* Inter-process command opcodes sent to the Core 3 audio synthesizer. */
enum AudioCmd {
  AUD_CMD_NONE = 0,
  AUD_CMD_SONG = 1,             /* arg = song index 0..6 */
  AUD_CMD_SFX = 2,              /* arg = SfxId */
  AUD_CMD_VOLUME = 3,           /* arg = 0..16 */
  AUD_CMD_QUIT = 4
};

/* Procedural FM/wavetable soundtrack identifiers. */
enum SongId {
  SONG_SILENCE = 0,
  SONG_TITLE = 1,
  SONG_RECON = 2,
  SONG_CONVOY = 3,
  SONG_GLACIER = 4,
  SONG_BOSS = 5,
  SONG_VICTORY = 6
};

/* Combat, UI, and environmental sound effect identifiers. */
enum SfxId {
  SFX_CANNON = 1,
  SFX_MORTAR_FIRE = 2,
  SFX_EXPLODE_SM = 3,
  SFX_EXPLODE_LG = 4,
  SFX_RAILGUN = 5,
  SFX_LOCK_BEEP = 6,
  SFX_LOCK_TONE = 7,
  SFX_MISSILE_LAUNCH = 8,
  SFX_SHIELD_HIT = 9,
  SFX_HULL_HIT = 10,
  SFX_SCRAP_PICKUP = 11,
  SFX_JUMP_JET = 12,
  SFX_DEPLOY = 13,
  SFX_ION_WARN = 14,
  SFX_ION_BLAST = 15,
  SFX_UI_MOVE = 16,
  SFX_UI_SELECT = 17,
  SFX_OVERHEAT = 18
};

/* ---- Fixed-Point Inline-Friendly Helpers (math3d.c) ---- */

/* Signed 16.16 fixed-point multiply using hardware mulh + mul. */
int fixmul(int a, int b);
int fixdiv(int a, int b);
int isin(int angle);
int icos(int angle);
int iatan2(int y, int x);
int isqrt32(unsigned x);
int vec3_len(int dx, int dy, int dz);
void vec3_normalize(struct Vec3* v);
void mat3_from_euler(struct Mat3* out, int yaw, int pitch, int roll);
void mat3_transpose(struct Mat3* out, const struct Mat3* in);
void mat3_mul(struct Mat3* out, const struct Mat3* a, const struct Mat3* b);
struct Vec3 mat3_mul_vec(const struct Mat3* m, struct Vec3 v);
void math3d_init(void);
unsigned rng_next(unsigned* state);
int rng_range(unsigned* state, int lo, int hi);

/* Arguments for Z-buffered micro-textured Gouraud scanline spans (gfx3d.s). */
struct TexSpanArgs {
  unsigned short* cbuf_ptr;
  unsigned short* zbuf_ptr;
  int count;
  int bayer_init;
  int z_cur;
  int dz_dx;
  int l_cur;
  int dl_dx;
  int u_cur;
  int du_dx;
  int v_cur;
  int dv_dx;
  const unsigned char* tex_base;
  const unsigned short* shade_lut_fog; /* &shade_lut[fog_tier * 16] */
};

/* ---- Assembly Primitives (gfx3d.s) ---- */
void clear_band_zbuf(unsigned short* zbuf);
void raster_span_gouraud_z(unsigned short* cbuf_ptr, unsigned short* zbuf_ptr,
                           int count_and_bayer,
                           int z_cur, int dz_dx,
                           int l_cur, int dl_dx,
                           const unsigned short* shade_row);
void raster_span_tex_z(const struct TexSpanArgs* args);
void blit_band_words(volatile short* fb_dst, const unsigned short* cbuf, int words);
void copy_words_fast(void* dst, const void* src, int words);
void fill_words_fast(void* dst, unsigned word_val, int words);

/* ---- Mesh & Material Setup (models.c) ---- */
extern struct Mesh g_meshes[MESH_COUNT];
void models_init(void);
void build_biome_palette(struct RenderShare* share, int biome_id);

/* ---- 3D Renderer & Parallel Scheduler (render3d.c, parallel.c) ---- */
extern struct RenderShare* g_share;
extern short g_terrain_h[TERRAIN_CELLS];
extern unsigned char g_terrain_tex[TERRAIN_CELLS];
extern unsigned char g_terrain_light[TERRAIN_CELLS];
extern short g_terrain_nx[TERRAIN_CELLS];
extern short g_terrain_nz[TERRAIN_CELLS];

int parallel_init(volatile short* pixel_fb);
void parallel_shutdown(void);
void parallel_touch_heartbeat(void);
void parallel_render_bands(volatile short* pixel_fb, bool use_workers);
void parallel_set_enabled(bool en);
bool parallel_is_enabled(void);
int parallel_worker_count(void);

void render3d_begin_frame(const struct Camera* cam, int biome_id, int sky_flash);
void render3d_add_light(int x, int y, int z, int radius, int intensity);
void render3d_emit_terrain(const struct Camera* cam);
void render3d_emit_mesh(const struct Camera* cam, int mesh_id,
                        struct Vec3 pos, int yaw, int pitch, int roll,
                        int scale_fix, int tint_mat, int flash_white, int mode);
void render3d_emit_fx_orb(const struct Camera* cam, struct Vec3 pos,
                          int radius_fix, unsigned short inner_col,
                          unsigned short outer_col, int kind);
void render3d_emit_beam(const struct Camera* cam, struct Vec3 a, struct Vec3 b,
                        int thickness_fix, unsigned short inner_col,
                        unsigned short outer_col, int steps);
void render3d_emit_ground_ring(const struct Camera* cam, struct Vec3 center,
                               int radius_fix, unsigned short col);
bool render3d_project_point(const struct Camera* cam, struct Vec3 world,
                            int* out_sx, int* out_sy, int* out_vz);
struct Vec3 render3d_unproject_ray(const struct Camera* cam, int sx640, int sy480);
void render3d_finalize_bins(void);
void rasterize_one_band(const struct RenderShare* sh, int band_idx,
                        unsigned short* cbuf, unsigned short* zbuf,
                        volatile short* pixel_fb);

/* ---- World, Terrain, Combat & AI (world.c) ---- */
#define BTN_FIRE_PRI   1u
#define BTN_FIRE_HEAVY 2u
#define BTN_STRAFE_L   4u
#define BTN_STRAFE_R   8u

/* Tactical Scrap Fabricator & wingman command actions (world_trigger_action). */
#define ACT_DEPLOY_BEACON   1   /* 25 Scrap: Field Repair & Cooling Beacon */
#define ACT_DEPLOY_SENTINEL 2   /* 35 Scrap: Sentinel Auto-Turret */
#define ACT_DEPLOY_WINGMAN  3   /* 50 Scrap: Lancer Hover-Tank Wingman */
#define ACT_CYCLE_ORDER     4   /* Toggle Wingman Escort / Attack / Defend */
#define ACT_ORBITAL_ION     5   /* 75 Scrap: Orbital Ion Cannon Strike */

#define COST_BEACON   25
#define COST_SENTINEL 35
#define COST_WINGMAN  50
#define COST_ION      75

extern struct Unit g_units[MAX_UNITS];
extern struct Projectile g_projs[MAX_PROJS];
extern struct Particle3D g_parts[MAX_PARTICLES];
extern struct ScrapOrb g_scraps[MAX_SCRAP];
extern struct PlayerState g_player;
extern int g_sector_idx;
extern int g_biome_id;
extern int g_sky_flash;
extern int g_heavy_cd;
extern int g_skirmish_mode;
extern int g_skirmish_wave;
extern int g_mission_timer;
extern int g_mission_state;     /* 0=active, 1=won, 2=lost */
extern int g_objectives_left;
extern int g_objectives_total;
extern char g_comms_speaker[16];
extern char g_comms_text[64];
extern int g_comms_timer;
extern int g_ion_active;
extern int g_ion_timer;
extern struct Vec3 g_ion_target;
extern int g_lead_valid;
extern struct Vec3 g_lead_world;
extern int g_hull_paint_mat;
extern int g_rail_beam_ttl;
extern struct Vec3 g_rail_beam_a;
extern struct Vec3 g_rail_beam_b;
extern int g_mouse_turn_step;

int terrain_height_at(int wx, int wz);
void terrain_normal_at(int wx, int wz, struct Vec3* out_n);
void terrain_recompute_normals(int cx0, int cz0, int cx1, int cz1);
void terrain_deform_crater(int wx, int wz, int radius_fix, int depth_fix);
void world_generate_sector(int sector_idx, int biome_override, unsigned seed, bool attract);
void world_update_reticle_aim(const struct Camera* cam);
void world_step(int dt_frames, unsigned input_buttons, int move_fwd, int move_turn,
                bool boost_held, bool jump_pressed, bool attract_ai);
void world_emit_scene(const struct Camera* cam, bool first_person, int frame_tick);
void world_trigger_action(int action_id);
void world_push_comms(const char* speaker, const char* msg, int duration);

/* ---- HUD, Sprites, Cockpit & Menus (hud.c) ---- */
void hud_init(volatile short* pixel_fb, volatile short* tile_fb,
              volatile short* tilemap, volatile short* spritemap);
void hud_hide_all_sprites(void);
void hud_clear_tiles(void);
void hud_clear_dashboard_strip(volatile short* pixel_fb);
void hud_draw_dashboard(volatile short* pixel_fb, const struct Camera* cam, int tick);
void hud_update_combat_overlay(const struct Camera* cam, int tick,
                               bool show_fps, int fps, int tris, int cores);
void hud_draw_tactical_map(volatile short* pixel_fb, int tick);
void hud_draw_title_overlay(int menu_sel, const struct SaveData* save, int tick);
void hud_draw_hangar_overlay(int tab, int sel_model, int sel_sector,
                             const struct SaveData* save, int tick);
void hud_draw_upgrade_overlay(int sel_upg, const struct SaveData* save);
void hud_draw_pause_overlay(int sel);
void hud_draw_how_to_play(void);
void hud_draw_high_scores(const struct SaveData* save);
void hud_draw_sector_banner(int sector_idx, bool victory, bool game_over,
                            int medal, int bonus_scrap);
void hud_draw_bottom_trim(void);

/* ---- 4th-Core FM/Wavetable Audio Engine (audio.c) ---- */
void audio_init(bool silent);
void audio_shutdown(void);
void audio_play_song(int song_id);
void audio_play_sfx(int sfx_id);
void audio_tick_heartbeat(void);

#endif /* IRONCLAD_H */
