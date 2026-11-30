#ifndef OVERDRIVE_H
#define OVERDRIVE_H

/*
 * OVERDRIVE -- 3D Arcade Drift GP for Dioptase (created by gemini-4-neon).
 *
 * Architecture:
 *   - 320x236 12-bit RGB (0x0BGR) pixel layer: full-screen 3D perspective
 *     highway, rolling hills, vaulted tunnels, physical 3D Y-forks, dithered
 *     skybox + 3-layer parallax horizon, Z-clipped roadside props, 3D particle
 *     effects, rearview mirror, and true 3D shaded polygonal supercars.
 *   - 80x60 (640x480) tile layer (scale 0): crisp drop-shadowed arcade HUD,
 *     tachometer/drift gauges, FM radio ticker, minimap frame, menus, and
 *     opaque bottom bar (tile row 59) covering unmapped pixel rows 236..239.
 *   - Hardware 32x32 sprites: mouse pointer, hairpin arrows, 3-2-1-GO emblems.
 *   - 3-core parallel horizontal-band rasterization (parallel.c) + 4th-core
 *     25 kHz PCM music tracker & real-time engine/tire/reverb DSP (audio.c).
 */

#ifdef HOST_TEST
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#else
#include "../crt/stdbool.h"
#include "../crt/stddef.h"
#endif

#include "assets_data.h"

/* ---- Display dimensions ---- */
#define VIEW_W 320
#define VIEW_H 236
#define VIEW_PIXELS 75520
#define VIEW_WORDS 37760
#define FB_W 320
#define TILE_W 80
#define TILE_H 60

/* Rearview mirror inset in pixel coordinates (top-center of 320x236 view). */
#define MIRROR_X 116
#define MIRROR_Y 4
#define MIRROR_W 88
#define MIRROR_H 22

/* ---- Fixed-point 16.16 & trig ---- */
#define FIX_SHIFT 16
#define FIX_ONE 65536
#define FIX_HALF 32768
#define TRIG_N 1024
#define TRIG_MASK 1023

#ifdef HOST_TEST
static int fixmul(int a, int b) {
  return (int)(((long long)a * (long long)b) >> 16);
}
#else
/* Hardware 64-bit signed multiply using fable/isa-arith mulh + mul. */
static int fixmul(int a, int b) {
  return (int)(((unsigned)__builtin_mulh(a, b) << 16) | (((unsigned)a * (unsigned)b) >> 16));
}
#endif

#define fast_sin(ang) (g_sin_lut[(ang) & TRIG_MASK])
#define fast_cos(ang) (g_sin_lut[((ang) + 256) & TRIG_MASK])

static int clamp_i(int v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

static int abs_i(int v) { return v < 0 ? -v : v; }

/* ---- Track & Biomes ---- */
#define BIOME_EMERALD  0   /* Stage 1: Emerald Coast (sunset beach + ocean) */
#define BIOME_NEON     1   /* Stage 2A: Neon Metropolis (cyber city + tunnels) */
#define BIOME_CANYON   2   /* Stage 2B: Red Rock Canyon (mesas + arches) */
#define BIOME_ALPINE   3   /* Stage 3A: Alpine Midnight (aurora + snow + headlights) */
#define BIOME_VOLCANIC 4   /* Stage 3B: Volcanic Caldera (obsidian + lava rivers) */
#define BIOME_STARLIGHT 5  /* Stage 3C: Starlight Skyway (orbital rainbow highway) */

#define SEG_LEN 200        /* World Z units per track segment */
#define MAX_SEGS 1600      /* Up to 320,000 world units (~55-65s per stage) */
#define DRAW_DIST 115
#define PROJ_MAX 117      /* Segments projected ahead of camera */
#define ROAD_HALF_W 2000   /* Standard road half-width in world X units */

/* Segment flags */
#define SEG_F_TUNNEL     0x01  /* Vaulted illuminated tunnel */
#define SEG_F_BRIDGE     0x02  /* Suspension bridge / elevated viaduct */
#define SEG_F_BOOST_L    0x04  /* Turbo boost pad on left lane */
#define SEG_F_BOOST_C    0x08  /* Turbo boost pad on center lane */
#define SEG_F_BOOST_R    0x10  /* Turbo boost pad on right lane */
#define SEG_F_CHECKPOINT 0x20  /* Checkpoint / Start-Finish gantry */
#define SEG_F_WET        0x40  /* Reflective wet asphalt shimmer */
#define SEG_F_FORK_SIGN  0x80  /* Overhead Y-Fork directional gantry */

/* Roadside prop attached to a segment (up to 2 per segment: left & right) */
struct TrackProp {
  short offset_x;          /* Lateral offset in world units (negative=left, pos=right) */
  unsigned char spr_id;    /* SPR_* index, 255 = none */
  unsigned char scale;     /* 16 = 1.0x, 24 = 1.5x, etc. */
};

/* One segment of the 3D highway. */
struct Segment {
  short curve;             /* Curvature delta per segment (fixed-point scaled) */
  short bank;              /* Road camber bank angle */
  int world_y;             /* Elevation Y at segment start */
  short fork_gap;          /* 0 = single road; >0 = Y-fork half-gap between left & right roads */
  short width_scale;       /* 256 = standard width */
  unsigned char flags;     /* SEG_F_* bitmask */
  unsigned char light;     /* Extra baked light (tunnel lamps, streetlamps) */
  unsigned char skid_l;    /* Dynamic player tire skidmark intensity left (0..15) */
  unsigned char skid_r;    /* Dynamic player tire skidmark intensity right (0..15) */
  struct TrackProp prop_l; /* Left roadside landmark */
  struct TrackProp prop_r; /* Right roadside landmark */
};

/* Compact 2D minimap point for HUD course display. */
#define MINIMAP_PTS 64
struct MinimapPt {
  signed char x;           /* -18..+18 pixel offset */
  signed char y;           /* -18..+18 pixel offset */
};

/* Biome visual configuration. */
struct BiomeDesc {
  const char* name;
  const char* subtitle;
  int default_song;
  /* Sky gradient stops (12-bit 0x0BGR): zenith, mid, horizon */
  unsigned short sky_top;
  unsigned short sky_mid;
  unsigned short sky_bot;
  unsigned short sun_col_a;
  unsigned short sun_col_b;
  unsigned short horizon_far;
  unsigned short horizon_near;
  /* Palette indices (0..255) for road/terrain features */
  unsigned char road_a;
  unsigned char road_b;
  unsigned char rumble_a;
  unsigned char rumble_b;
  unsigned char lane_col;
  unsigned char grass_a;
  unsigned char grass_b;
  unsigned char shoulder_r_a; /* Optional distinct right-side terrain (ocean/lava!) */
  unsigned char shoulder_r_b;
  unsigned char tunnel_wall;
  unsigned char tunnel_lamp;
  unsigned char weather;      /* 0=clear, 1=ocean_shimmer, 2=neon_rain, 3=snow, 4=embers, 5=stars */
  unsigned char is_night;     /* 1 = headlights cast bright cone forward */
  /* Directional sun light vector (8.8 fixed point, unit length) */
  short sun_lx;
  short sun_ly;
  short sun_lz;
};

/* ---- Vehicles & 3D Mesh Materials ---- */
#define MAX_RIVALS 7
#define MAX_PARTICLES 96
#define MAX_GHOST_FRAMES 480  /* 480 samples @ 5 Hz = 96 seconds per stage */

#define CAR_CLASS_GTR     0   /* NEON GT-R: balanced all-rounder */
#define CAR_CLASS_F1      1   /* SOLARIS F1: blistering top speed */
#define CAR_CLASS_KITSUNE 2   /* KITSUNE RS: drift boost monster */

/* 3D supercar mesh material indices matching tools/gen_assets.py. */
#define MAT_BODY       0
#define MAT_BODY_DARK  1
#define MAT_STRIPE     2
#define MAT_CANOPY     3
#define MAT_WING       4
#define MAT_WHEEL      5
#define MAT_TAILLIGHT  6
#define MAT_HEADLIGHT  7
#define MAT_EXHAUST    8
#define MAT_DIFFUSER   9

struct CarSpec {
  const char* name;
  const char* tagline;
  int model_id;
  int max_speed;           /* Internal units (~32000 = 320 km/h) */
  int accel;               /* Acceleration power */
  int grip;                /* Cornering grip */
  int drift_charge;        /* Drift boost charge rate */
  unsigned char mat_pal[10]; /* Palette color index per MAT_* */
};

/* Player vehicle state. */
struct PlayerCar {
  int z;                   /* Distance along track (world units) */
  int x;                   /* Lateral offset from road center (-4000..+4000) */
  int y;                   /* World elevation (matches road + jump air) */
  int vy;                  /* Vertical velocity (crest hops) */
  int speed;               /* Forward speed (0..38000; speed/100 = km/h) */
  int steer;               /* Smoothed steering (-1024..+1024) */
  int yaw;                 /* Visual 3D yaw angle in TRIG_N units (-128..+128) */
  int roll;                /* Suspension body roll (-48..+48) */
  int pitch;               /* Hill pitch + accel squat (-64..+64) */
  int rpm;                 /* 0..10000 RPM */
  int gear;                /* 1..6 */
  int drift_dir;           /* -1 left, 0 none, +1 right */
  int drift_timer;         /* Ticks spent drifting continuously */
  int drift_tier;          /* 0..3 charged drift boost tier */
  int boost_timer;         /* Active boost surge ticks remaining */
  int boost_tier;          /* 1..3 strength of active boost */
  int nitro;               /* Manual nitro charge (0..1000) */
  int slipstream;          /* 0..100 slipstream draft buildup */
  int shake;               /* Camera impact/boost shake timer */
  int spin_timer;          /* Collision recoil/wobble timer */
  int offroad;             /* 1 if wheels on shoulder */
  int in_tunnel;           /* 1 if currently inside tunnel */
  int fork_choice;         /* 0 = left branch, 1 = right branch */
  int car_class;           /* 0..2 */
  int braking;             /* 1 if braking */
};

/* Rival AI car state. */
struct RivalCar {
  int active;
  int z;
  int x;
  int target_x;
  int speed;
  int base_speed;
  int yaw;
  int roll;
  int color_set;           /* 0..6 livery index */
  int model_id;
  int ai_timer;
  int near_miss_cd;        /* Prevents double-triggering near-miss bonus */
  const char* name;
};

/* 3D world-space particle (sparks, tire smoke, exhaust flames, snow, fireworks). */
#define PART_SPARK   0
#define PART_SMOKE   1
#define PART_FLAME   2
#define PART_WEATHER 3
#define PART_FIREWK  4

struct Particle {
  unsigned char active;
  unsigned char kind;
  unsigned char col;       /* Palette index */
  unsigned char life;      /* Remaining ticks */
  int x;                   /* Screen-relative or world X */
  int y;                   /* World/screen Y */
  int z;                   /* World Z */
  short vx;
  short vy;
  short vz;
};

/* Compact 5 Hz ghost frame recorded for Time Attack. */
struct GhostFrame {
  int z;
  short x;
  short yaw;
};

/* Game states */
#define STATE_TITLE      0
#define STATE_GARAGE     1
#define STATE_COUNTDOWN  2
#define STATE_RACE       3
#define STATE_PAUSE      4
#define STATE_STAGE_DONE 5
#define STATE_RESULTS    6
#define STATE_HELP       7

/* Game modes */
#define MODE_TOUR        0   /* OutRun 3-tier branching Grand Tour */
#define MODE_GP          1   /* 4-stage Championship GP vs 7 named rivals */
#define MODE_TIME_ATTACK 2   /* Solo Time Attack vs saved 3D Ghost Car */
#define MODE_DEMO        3   /* Autonomous AI Showcase */

/* Camera modes */
#define CAM_CHASE        0
#define CAM_BUMPER       1
#define CAM_WIDE         2

/* Floating arcade popup banner ("DRIFT +1250!", "SLIPSTREAM!", etc.). */
struct Popup {
  char text[32];
  unsigned char color;     /* RGB332 tile color */
  int timer;               /* Remaining ticks */
};

/* Persistent high scores & Time Attack records saved to /overdrive/records.dat. */
#define REC_MAGIC 0x4F564431 /* 'OVD1' */
#define MAX_HIGHSCORES 6
struct HighScoreEntry {
  char tag[4];
  int score;
  unsigned char mode;
  unsigned char car_class;
  unsigned char biome;
  unsigned char grade;
};

struct SaveData {
  unsigned magic;
  int best_time_ticks[NUM_BIOMES]; /* Best Time Attack ticks (0 = unset) */
  struct HighScoreEntry scores[MAX_HIGHSCORES];
  int ghost_len[NUM_BIOMES];
  struct GhostFrame ghosts[NUM_BIOMES][MAX_GHOST_FRAMES];
};

/* ---- Shared Render State for 3-Core Parallel Band Workers ---- */
/* Projected screen geometry of one visible road segment (computed once/frame). */
struct ProjSeg {
  int seg_idx;
  int sx_l;                /* Left road center screen X (or single road center X) */
  int sx_r;                /* Right road center screen X (differs during Y-fork!) */
  int sy;                  /* Screen Y of segment base */
  int half_w;              /* Half-width of road in screen pixels */
  int scale;               /* Projection scale (16.16) for props & height */
  int clip_y;              /* Horizon occlusion top Y at this segment */
  int fork_px;             /* Fork half-gap in screen pixels (0 if single road) */
  unsigned char shade;     /* Fog/light shade index 0..15 */
  unsigned char flags;     /* Segment flags */
  unsigned char tunnel_lit;/* 1 if tunnel overhead lamp strip */
  unsigned char pad;
};

/* Snapshot of everything a parallel worker needs to render its horizontal band. */
struct RenderScene {
  int biome;
  int frame;
  int cam_x;
  int cam_y;
  int cam_z;
  int cam_fov;             /* Dynamic FOV (widens slightly during Overdrive boost!) */
  int cam_roll;            /* Subtle camera bank in turns */
  int horizon_y;           /* Dynamic horizon scanline (pitches on hills!) */
  int sky_scroll;          /* Parallax horizontal scroll from track heading */
  int cam_mode;
  int state;
  int garage_angle;        /* Turntable rotation in Garage mode */
  int garage_car;          /* Selected car class in Garage mode */
  int mirror_on;
  int proj_count;          /* Number of projected segments (0..DRAW_DIST) */
  int base_seg;            /* First segment index */
  struct ProjSeg proj[PROJ_MAX];
  struct PlayerCar player;
  struct RivalCar rivals[MAX_RIVALS];
  int ghost_active;
  int ghost_x;
  int ghost_z;
  int ghost_yaw;
  int particle_count;
  struct Particle particles[MAX_PARTICLES];
  int speed_lines;         /* 0..15 intensity of anime/arcade speed lines */
  int flash_timer;         /* White/cyan screen edge flash on boost/checkpoint */
  int countdown;           /* 180..0 ticks for glowing 3-2-1 countdown lights */
  int go_timer;            /* 45..0 ticks for glowing GO! banner */
};

/* ---- Global State ---- */
extern volatile short* g_tilemap;
extern volatile short* g_tile_fb;
extern volatile short* g_spritemap;
extern volatile short* g_pixel_fb;
extern unsigned short* g_backbuf;
extern struct Segment* g_segs;
extern int g_seg_count;
extern struct MinimapPt g_minimap[MINIMAP_PTS];
extern struct RenderScene g_scene;
extern struct SaveData g_save;
extern const struct BiomeDesc g_biomes[NUM_BIOMES];
extern const struct CarSpec g_car_specs[3];
extern const unsigned char g_rival_mats[7][10];

/* Game session state */
extern int g_state;
extern int g_mode;
extern int g_biome;
extern int g_stage_num;      /* 1..3 in Tour, 1..4 in GP */
extern int g_lap;
extern int g_total_laps;
extern int g_score;
extern int g_time_left;      /* Checkpoint timer in 60Hz ticks */
extern int g_race_ticks;     /* Elapsed race time in 60Hz ticks */
extern int g_countdown;      /* 180..0 ticks for 3-2-1-GO */
extern int g_go_timer;       /* 45..0 ticks after GO! */
extern int g_ta_new_pb;      /* 1 if last Time Attack run beat personal best */
extern int g_position;       /* 1..8 race rank */
extern int g_total_cars;
extern int g_radio_station;  /* 0..4 */
extern int g_muted;
extern int g_mirror_on;
extern int g_cam_mode;
extern int g_menu_sel;
extern int g_garage_car;
extern int g_track_sel;
extern int g_autopilot;
extern int g_fps;
extern int g_parallel_active;
extern int g_tour_route[3];  /* Biomes visited in current Grand Tour */
extern int g_gp_points;
extern int g_near_misses;
extern int g_max_drift_score;
extern int g_fork_left_biome;
extern int g_fork_right_biome;
extern int g_next_biome;
extern int g_stage_saved_time;
extern int g_stage_saved_ticks;
extern int g_stage_saved_nitro;
extern struct Popup g_popup;
extern struct GhostFrame g_rec_ghost[MAX_GHOST_FRAMES];
extern int g_rec_ghost_len;

/* ---- Assembly / Low-level Graphics & Audio Routines (gfx.s) ---- */
void blit_band(volatile short* fb, unsigned short* back, int y0, int y1);
void fill_span_u16(unsigned short* row, int x0, int x1, unsigned short col);
void draw_dither_sky_row(unsigned short* row, int y, unsigned short c0, unsigned short c1, int dither_step);
void draw_sprite_row_asm(unsigned short* dst_row, unsigned char* src_row,
                         unsigned short* shade_pal, int x0, int count, int u_start, int du);
void copy_words(void* dst, const void* src, int word_count);
int audio_mix_voice_asm(int* mix, unsigned char* sample, short* vol_row,
                         int count, int phase, int step);
void audio_reverb_asm(int* mix, short* out, int count, int* delay_buf, int* reverb_state);

/* ---- Track module (track.c) ---- */
void track_generate(int biome, int mode);
void track_get_fork_targets(int biome, int* left_b, int* right_b);
int track_interp_y(int z);

/* ---- Physics & AI module (physics.c) ---- */
void race_init_stage(int biome, int mode, int car_class, int reset_score);
void race_start_next_stage(void);
void race_tick(int inp_accel, int inp_brake, int inp_steer, int inp_drift, int inp_nitro);
void autopilot_compute(int* out_accel, int* out_brake, int* out_steer, int* out_drift, int* out_nitro);
void spawn_particle(int kind, int x, int y, int z, int vx, int vy, int vz, int col, int life);
void set_popup(const char* text, unsigned char col, int ticks);

/* ---- 3D Renderer module (render3d.c) ---- */
void render_prepare_scene(void);
void render_band(struct RenderScene* sc, unsigned short* buf, int y0, int y1);
void render_overlays(struct RenderScene* sc, unsigned short* buf);
void render_garage_band(struct RenderScene* sc, unsigned short* buf, int y0, int y1);

/* ---- Parallel 3-Core Worker Pool (parallel.c) ---- */
void parallel_init(void);
void parallel_render_frame(struct RenderScene* sc, int is_garage);
void parallel_shutdown(void);

/* ---- HUD & Menus module (hud.c) ---- */
void hud_init_tiles_and_sprites(void);
void hud_clear(void);
void hud_draw_frame(void);
void hud_hide_all_sprites(void);

/* ---- Audio 4th-Core Process (audio.c) ---- */
#define SFX_COUNTDOWN   1
#define SFX_GO          2
#define SFX_DRIFT_T1    3
#define SFX_DRIFT_T2    4
#define SFX_DRIFT_T3    5
#define SFX_BOOST       6
#define SFX_BOOST_PAD   7
#define SFX_CHECKPOINT  8
#define SFX_NEAR_MISS   9
#define SFX_CRASH       10
#define SFX_MENU_MOVE   11
#define SFX_MENU_OK     12
#define SFX_FORK        13

void audio_start(int silent);
void audio_stop(void);
void audio_set_song(int song_id);
void audio_play_sfx(int sfx_id);
void audio_set_mute(int muted);
void audio_update_engine(int rpm, int speed, int gear, int drift_tier, int boost, int offroad, int tunnel, int active);
void audio_heartbeat(unsigned vga_frame);

/* ---- Persistence (records.c) ---- */
void records_load(void);
void records_save(void);
int records_submit_score(int score, int mode, int car_class, int biome, int grade);
int records_submit_time(int biome, int ticks, struct GhostFrame* ghost, int len);

#endif
