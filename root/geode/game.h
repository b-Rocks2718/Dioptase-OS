#ifndef GEODE_GAME_H
#define GEODE_GAME_H

#include "geode.h"
#include "hud.h"

/*
 * The game side of GEODE: everything above the renderer and the world
 * storage. Only the Dioptase build includes this (the host harness tests the
 * renderer alone).
 */

/* ---- Cores ----
 * Four cores, and four processes render. The game process and two workers
 * have a core each. The third worker shares the remaining core with the
 * synthesizer and the system (the terminal that feeds the keyboard, the
 * shell), which sleep between short bursts of work. It runs at low priority,
 * so that they run when they wake (docs/scheduling.md: six of every seven
 * scheduling choices go to them first), and it takes what they leave: over
 * half the core. parallel.c keeps it from holding up a frame.
 *
 * This pays only where core 0 is about as fast as the others. In the
 * emulator it ran at a third of their speed until the emulator stopped
 * locking both SD cards on every device tick, and a renderer there held
 * every frame up (15 frames a second where three renderers gave 34). The
 * shared worker therefore measures its speed against the others' and exits
 * if it is too slow to help (parallel.c). */
#define CORE_SYNTH 0
#define CORE_GAME 1
#define CORE_WORKER0 2

/* ---- parallel.c: render workers and shared frame state ----
 *
 * The world arrays are private to each process (fork copies them), so every
 * block change goes through the edit log: the game process applies it at
 * once and appends it, and each worker replays the log before it renders
 * the next frame. Relighting is deterministic, so all copies stay equal.
 */
#define WORKERS 3

/* Fork the workers. Call after the world is generated and lit: they start
 * with a copy of it. Returns how many started (0: the game renders alone). */
int parallel_start(void);
/* Dismiss the workers and wait the few milliseconds they take to exit. */
void parallel_stop(void);
/* Publish a frame of `cam`, with g_view as its view (the one built for the
 * camera's height and pitch), and render the game process's share of it.
 * Returns while the workers are still drawing; they put the finished frame
 * on the screen. */
void parallel_frame(struct Camera* cam);
/* Wait until the last frame is on the screen. Call before changing anything
 * the workers must not see change (tables.c lists what), and before the next
 * frame. */
void parallel_finish(void);

/* Change a block in every process's world and relight around it. */
void edit_block(int x, int y, int z, int type);
/* Change a block without relighting; follow a batch with edit_relight. */
void edit_set(int x, int y, int z, int type);
/* Relight the columns in [x0, x1] x [z0, z1] in every process. */
void edit_relight(int x0, int z0, int x1, int z1);

/* Frame-wide values every renderer needs besides the camera. */
struct FrameInfo {
  int time_of_day;                  /* 0..DAY_LENGTH - 1 */
  int daylight;                     /* 0..256 */
  int anim;                         /* animation clock: display frames since boot */
  int target_on;                    /* the block the player aims at, to outline */
  int target_x;
  int target_y;
  int target_z;
  int dry;                          /* the eye is in water: render_set_dry */
};
/* Tell the workers the game is still running, when no frame is published
 * for a while (the game is paused). */
void parallel_alive(void);
/* Set the values the next parallel_frame publishes. */
void parallel_set_info(struct FrameInfo* info);
/* Set the display list the next parallel_frame draws over the view (ui.h).
 * It is read when that frame is published, not before. */
void parallel_set_ui(struct UiList* ui);
/* Draw a display list over the sky gradient last set (tables_set_sky) and
 * put the result on the screen at once. For screens shown while nothing is
 * being rendered (loading): there must be no workers. */
void parallel_show(struct UiList* ui);

/* ---- player.c ---- */
#define EYE_HEIGHT 106168           /* 1.62 blocks */
#define PLAYER_HEIGHT 117965        /* 1.8 blocks */
#define PLAYER_HALF_WIDTH 19661     /* 0.3 blocks */
#define REACH 327680                /* 5 blocks */
/* The highest the player's feet go: the world's own height and half as much
 * again. The renderer's tables are made for an eye near the world, and
 * `geode_host truth` finds its pictures right up to here; from a few hundred
 * blocks up they are not (distances along the steepest rays outgrow what the
 * tables' precision was chosen for). There is nothing to see from higher
 * anyway: the fog begins 32 blocks from the eye. */
#define FLY_CEILING 6291456         /* 96 blocks */
/* How far up or down the player can aim. The view cannot tilt past PITCH_MAX
 * (geode.h, "View"); tilted that far, its middle rests on the ground more
 * than a block ahead of a player standing on it, while the ground at the
 * player's feet is in the picture's last rows. So from there the aim goes on
 * alone: the picture stays as it is, and the crosshair leaves the middle of
 * the view for the row the aim's ray shows on (player_aim_row). That puts
 * the block underfoot and the block overhead within aim. The aim stops where
 * the crosshair, 7 pixels long each way, still just fits in the view: under
 * 97 rows from the middle, which is atan(97 / FOCAL) = 355 angle units past
 * the tilt. */
#define AIM_MAX 955                 /* PITCH_MAX + 355: 83.9 degrees up or down */

/* The player's body: where it is, how it is moving, and where it looks. */
struct Player {
  int x;                            /* feet position, 16.16 */
  int y;
  int z;
  int vx;                           /* velocity, 16.16 blocks per tick (1/60 s) */
  int vy;
  int vz;
  int yaw;                          /* 0..ANGLE_MASK */
  int pitch;                        /* the aim: -AIM_MAX..AIM_MAX; positive looks up */
  int on_ground;
  int flying;
  int in_water;                     /* the body is in water */
  int eye_in_water;
};

/* What the player wants this tick. */
struct Controls {
  int forward;                      /* -1, 0, 1 */
  int strafe;                       /* -1 left, 1 right */
  int jump;                         /* held */
  int sneak;                        /* held: descend when flying or swimming */
  int sprint;
};

/* Whether a block type stops the player (water and air do not). */
int block_blocks_player(int type);
/* Advance the player one tick. */
void player_tick(struct Player* p, struct Controls* c);
/* Put the player on the ground at column (x, z). */
void player_spawn(struct Player* p, int x, int z);
/* The camera at the player's eye, tilted the way the player aims as far as
 * the view tilts. */
void player_camera(struct Player* p, struct Camera* cam);
/* The row of that camera's view the player's aim shows on, on the line down
 * its middle: VIEW_H / 2 until the aim passes the view's tilt. */
int player_aim_row(struct Player* p);

/* The block the player aims at, and the empty space in front of the face
 * hit, where a new block would go. */
struct Target {
  int hit;                          /* nonzero if a block is within reach */
  int x;
  int y;
  int z;
  int place_x;
  int place_y;
  int place_z;
};
/* Find what the player's aim rests on, out to REACH. */
void player_aim(struct Player* p, struct Target* out);
/* Whether a block at (x, y, z) would overlap the player's body. */
int player_overlaps(struct Player* p, int x, int y, int z);

/* ---- save.c ----
 * A saved game is the world's seed plus every block that differs from what
 * that seed generates, so the file stays small. */
struct SaveState {
  unsigned seed;
  int time_of_day;
  struct Player player;
  unsigned char hotbar[HOTBAR_SLOTS];
  int selected;
  unsigned char found[GEODE_TOTAL];     /* which geodes have been found */
};
/* Remember that block (x, y, z) is now `type` (the game process only). */
void save_note(int x, int y, int z, int type);
/* Note that the player has done something a save would keep: changed a
 * block, flipped a switch, lit a fuse, found a geode. This, not save_note,
 * is what leaving without saving asks about: circuits change blocks by
 * themselves all the time. */
void save_touch(void);
/* Forget every remembered change: a new world. */
void save_reset(void);
/* Whether the world has changes that did not fit in the table and so will
 * be missing from a save. */
int save_incomplete(void);
/* Whether the player has done anything a save would keep (save_touch) since
 * the game was last saved, loaded, or declared clean. */
int save_unsaved(void);
/* Count the world as saved as it stands (a new island, once it is built). */
void save_mark_clean(void);
/* Write the game to the save file. Returns 0, or -1 if it could not be
 * written. */
int save_write(struct SaveState* state);
/* Read the save file's header into `state`, and check that the rest of the
 * file can be read, without touching the remembered changes: the island
 * being played is still the one they belong to. Returns 0, or -1 if there
 * is no usable save. */
int save_read(struct SaveState* state);
/* Replace the remembered changes with the save file's. For when the saved
 * island is about to be rebuilt in place of the present one, whose changes
 * are given up either way. Returns 0, or -1 if the file could not be read to
 * the end: the changes read are kept, and save_incomplete() says so. */
int save_load_changes(void);
/* Whether a save file exists. */
int save_exists(void);
/* Put every remembered change into the world (world_set, no relighting). */
void save_apply(void);

/* ---- circuit.c: switches, wires, inverters, lamps ---- */
/* Game ticks between circuit steps: six steps a second. */
#define CIRCUIT_TICKS 10
/* Forget every part (the world is about to be replaced). */
void circuit_reset(void);
/* Find the circuit parts of a world whose blocks were set without edit_set
 * (a loaded save). */
void circuit_scan(void);
/* Block (x, y, z) was set to `type`: keep the list of parts in step. Called
 * by edit_set for every edit. */
void circuit_changed(int x, int y, int z, int type);
/* Flip the switch at (x, y, z). Returns 0 if there is none there. */
int circuit_toggle(int x, int y, int z);
/* Advance every circuit one step. */
void circuit_tick(void);
/* Whether a part was placed since the last call that the list had no room
 * for (it stays in the world, inert). */
int circuit_overflowed(void);

/* ---- events.c: blast charges and geodes ---- */
/* Put out every fuse (the world is about to be replaced). */
void events_reset(void);
/* Light the fuse of the blast charge at (x, y, z). */
void blast_ignite(int x, int y, int z);
/* Whether the charge at (x, y, z) has been lit and has not gone off yet. */
int blast_burning(int x, int y, int z);
/* Advance fuses, and the shake after a blast, one tick. Returns 1 on a tick
 * when a charge went off. */
int events_tick(void);
/* How hard the view shakes now, in angle units: 16 right after a blast,
 * falling to 0 over the next 0.4 seconds. */
int events_shake(void);
/* The geode centers the generator buried (gen.c). */
extern int g_geode_x[GEODE_TOTAL];
extern int g_geode_y[GEODE_TOTAL];
extern int g_geode_z[GEODE_TOTAL];
extern unsigned char g_geode_found[GEODE_TOTAL];
/* Mark the geode the player is standing inside as found. Returns its index
 * when that just happened, else -1. */
int geodes_visit(struct Player* p);
int geodes_found(void);
/* The nearest geode not yet found: its index (g_geode_x and so on), with
 * the distance to it in blocks, measured level, in `distance`; or -1 when
 * all are found. */
int geodes_nearest(struct Player* p, int* distance);

/* ---- audio.c: the synthesizer process ----
 * Sound effects the game can ask for. */
#define SND_DIG 1
#define SND_PLACE 2
#define SND_STEP 3
#define SND_BLAST 4
#define SND_CHIME 5
#define SND_FUSE 6
#define SND_SELECT 7
#define SND_SPLASH 8
/* Fork the synthesizer. Call before the world is allocated, so the fork
 * copies little, and after the first plat_shared_alloc is possible. */
void audio_start(void);
/* Dismiss the synthesizer. */
void audio_stop(void);
/* Queue a sound effect. */
void audio_event(int kind);
/* Tell the synthesizer what the music should follow: the time of day, how
 * deep underground the player is (0 on the surface), and whether the game is
 * showing its title. Also its sign of life: the synthesizer exits when these
 * stop coming. */
void audio_frame(int time_of_day, int depth, int title);
/* Tell the synthesizer the game is still running, during work too long to
 * call audio_frame in. */
void audio_alive(void);
/* Set how loud the music and the effects are, each 0 (silent) to 10. */
void audio_volume(int music, int sound);

/* ---- sky.c: things added to the picture of the view ---- */
/* Where a point offset (dx, dy, dz) from `cam` (16.16) shows on the view.
 * Returns 0, leaving `col` and `row` alone, if it is behind the camera or
 * far out to one side; otherwise 1, with a position that may still be
 * outside the view. */
int camera_project(struct Camera* cam, int dx, int dy, int dz, int* col, int* row);
/* Work out where the sun, the moon, and the stars are for a frame. Each
 * process that presents the frame calls this first. */
void sky_set_frame(struct Camera* cam, int time_of_day, int daylight);
/* Draw them for view rows [row0, row1): into the fan, wherever it is
 * unfilled, for rows that will be presented from it (once the frame is
 * rendered, before those rows are presented); or onto `out`, a picture of
 * the view, for rows render_present has just filled with sky alone. */
void sky_to_fan(int row0, int row1);
void sky_to_rows(unsigned short* out, int row0, int row1);
/* Set rows[y] to 1 for every view row y above row `below` that the sun,
 * the moon, or a star is on. `rows` has VIEW_H entries. */
void sky_cover(unsigned char* rows, int below);
/* The outline of the block the player aims at: the edges of its faces that
 * face the camera, in black, or in light grey where the block is too dark
 * for black to show. outline_set works it out for the frame being presented
 * (or outline_clear says there is none), and outline_to_rows draws its part
 * in view rows [row0, row1) onto `out`, a picture of the view whose rows
 * render_present has filled. */
void outline_set(struct Camera* cam, int x, int y, int z);
void outline_clear(void);
void outline_to_rows(unsigned short* out, int row0, int row1);

/* ---- settings.c: the player's preferences ---- */
#define SET_SENSITIVITY 0           /* 1..SENSITIVITY_LEVELS: how far the mouse turns the view */
#define SET_INVERT 1                /* 1: moving the mouse away looks down instead of up */
#define SET_KEY_LOOK 2              /* 1..10: how fast the arrow keys turn the view */
#define SET_MUSIC 3                 /* 0..10 */
#define SET_SOUND 4                 /* 0..10 */
#define SET_DAY 5                   /* 0..3: a day lasts 5, 10, 20, or 40 minutes */
#define SET_FPS 6                   /* 1: the bar shows the frame rate */
#define SET_COORDS 7                /* 1: the bar shows where the player stands */
#define SET_MARKER 8                /* 1: the view marks the nearest geode */
#define SET_COUNT 9
#define SENSITIVITY_LEVELS 20
#define SENSITIVITY_DEFAULT 10
/* The value of setting `id` (SET_*). */
int setting(int id);
/* Eighths of an angle unit the view turns for one pixel of mouse travel, at
 * the sensitivity set. */
int settings_turn_eighths(void);
/* Move setting `id` one step up (`step` 1) or down (-1): a level stops at
 * its ends, a choice goes round. Returns whether the value changed. */
int settings_step(int id, int step);
/* Describe setting `id` as a row of the settings screen, and in a sentence. */
void settings_row(int id, struct HudSettingRow* row);
char* settings_hint(int id);
/* Read the settings file, if there is one. Values it does not give, or gives
 * out of range, keep their defaults. */
void settings_load(void);
/* Whether a value has changed since the file was read or written. */
int settings_changed(void);
/* Write the settings file. Returns 0, or -1 if it could not be written. */
int settings_save(void);

/* ---- display.c ---- */
/* Take over the display. Returns 0, or -1 if the framebuffer cannot be
 * mapped (the terminal is then left alone). */
int display_init(void);
/* Give the display back to the terminal. */
void display_shutdown(void);
extern volatile short* g_pixel_fb;

#endif
