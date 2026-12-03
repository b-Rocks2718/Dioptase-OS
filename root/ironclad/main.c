#include "ironclad.h"
#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/fcntl.h"
#include "../crt/ps2.h"
#include "../crt/mouse.h"
#include "../crt/terminal.h"
#include "../crt/print.h"
#include "../crt/stdlib.h"
#include "../crt/string.h"

/*
 * IRONCLAD: Bastion of the Shard -- Main Entry Point & State Machine
 * Signed by gemini-4-carbon
 *
 * Orchestrates display ownership, raw PS/2 keyboard & mouse aiming/slewing,
 * camera rigs (first-person cockpit, chase cam, dramatic orbital attract cam,
 * and 3D Armory turntable), persistent save/high-score storage, and clean
 * multi-process shutdown.
 */

#define SAVE_PATH "/ironclad/ironclad.dat"

/* Application state machine identifiers. */
enum AppState {
  ST_TITLE = 0,
  ST_PLAY = 1,
  ST_PAUSE = 2,
  ST_HANGAR = 3,
  ST_UPGRADE = 4,
  ST_BANNER = 5,
  ST_HELP = 6,
  ST_SCORES = 7
};

static volatile short* g_pixel_fb;
static volatile short* g_tile_fb;
static volatile short* g_tilemap;
static volatile short* g_spritemap;

static struct SaveData g_save;
static struct Camera g_cam;

static int g_state = ST_TITLE;
static int g_menu_sel;
static int g_pause_sel;
static int g_upg_sel;
static int g_hangar_model;
static int g_hangar_sector;
static int g_banner_medal;
static int g_banner_bonus;

static bool g_running = true;
static bool g_show_map;
static bool g_show_fps;
static bool g_chase_cam = true;
static bool g_god_mode;
static bool g_autopilot;
static bool g_silent_arg;
static bool g_bench_arg;
static int g_start_sector_arg = -1;
static bool g_start_hangar_arg;

/* Raw keyboard state & PS/2 mouse accumulator. */
static bool key_held[256];
static int raw_pending = -1;
static int mouse_btn_mask;
static bool mouse_pri_latch;
static bool mouse_hvy_latch;
static bool menu_fire_guard;
static bool jump_edge;
static int cam_pitch_look;      /* camera vertical pitch (-220..+220) */

/* ---- Save File & High-Score Persistence ---- */

/* Initialize default save profile and Hall of Valor leaderboard. */
static void save_defaults(void) {
  memset(&g_save, 0, sizeof(struct SaveData));
  g_save.magic = SAVE_MAGIC;
  g_save.unlocked_sector = 5;   /* All sectors inspectable in Armory; campaign starts at 1 */
  g_save.mouse_sens = 5;
  g_save.hull_paint = 0;
  static const int def_scores[HIGH_SCORE_SLOTS] = { 6400, 4800, 3200, 2100, 1200, 600 };
  for (int i = 0; i < HIGH_SCORE_SLOTS; ++i) {
    g_save.high_scores[i] = def_scores[i];
    g_save.high_sectors[i] = 5 - i;
  }
}

/* Load `/ironclad/ironclad.dat` if present and valid. */
static void save_load(void) {
  save_defaults();
  int fd = open_existing(SAVE_PATH);
  if (fd < 0) return;
  struct SaveData tmp;
  int n = read(fd, &tmp, sizeof(struct SaveData));
  close(fd);
  if (n == (int)sizeof(struct SaveData) && tmp.magic == SAVE_MAGIC) {
    g_save = tmp;
    if (g_save.mouse_sens < 1 || g_save.mouse_sens > 9) g_save.mouse_sens = 5;
  }
}

/* Persist `g_save` to `/ironclad/ironclad.dat`. */
static void save_write(void) {
  int fd = open(SAVE_PATH);
  if (fd < 0) return;
  truncate(fd, 0);
  write(fd, &g_save, sizeof(struct SaveData));
  close(fd);
}

/* Insert `score` and `sector` into the sorted 6-slot Hall of Valor table. */
static void record_high_score(int score, int sector) {
  if (score <= 0) return;
  for (int i = 0; i < HIGH_SCORE_SLOTS; ++i) {
    if (score > g_save.high_scores[i]) {
      for (int j = HIGH_SCORE_SLOTS - 1; j > i; --j) {
        g_save.high_scores[j] = g_save.high_scores[j - 1];
        g_save.high_sectors[j] = g_save.high_sectors[j - 1];
      }
      g_save.high_scores[i] = score;
      g_save.high_sectors[i] = sector;
      save_write();
      return;
    }
  }
}

/* Sync `g_hull_paint_mat` from `g_save.hull_paint`. */
static void apply_hull_paint(void) {
  int p = g_save.hull_paint & 3;
  if (p == 0) g_hull_paint_mat = MAT_PLAYER_HULL;
  else if (p == 1) g_hull_paint_mat = MAT_ALLY_COBALT;
  else if (p == 2) g_hull_paint_mat = MAT_STEEL_LIGHT;
  else g_hull_paint_mat = MAT_BOSS_GOLD;
}

/* ---- State Transitions & Song Selection ---- */

/* Choose the background music track matching `sector_idx`. */
static int song_for_sector(int sector_idx) {
  if (sector_idx == 1) return SONG_CONVOY;
  if (sector_idx == 2) return SONG_GLACIER;
  if (sector_idx >= 5) return SONG_BOSS;
  return SONG_RECON;
}

/* Enter the Title Screen with a live autonomous 3D hover-tank battle behind it. */
static void enter_title_state(void) {
  g_state = ST_TITLE;
  g_show_map = false;
  g_skirmish_mode = 0;
  apply_hull_paint();
  world_generate_sector(0, BIOME_EMERALD, 0x77C0FFEEu, true);
  audio_play_song(SONG_TITLE);
}

/* Start a playable Campaign Sector or Endless Skirmish mission. */
static void start_mission(int sector_idx, bool skirmish, bool reset_campaign) {
  if (reset_campaign) {
    memset(&g_player, 0, sizeof(struct PlayerState));
    g_player.scrap = 50;
  }
  g_skirmish_mode = skirmish ? 1 : 0;
  apply_hull_paint();
  world_generate_sector(sector_idx, skirmish ? (sector_idx % 6) : -1,
                        get_vga_frame_counter() ^ 0x5A17C3u, false);
  g_player.ret_x = SCREEN_W / 2;
  g_player.ret_y = 192;
  cam_pitch_look = g_chase_cam ? -68 : -24;
  mouse_pri_latch = false;
  mouse_hvy_latch = false;
  menu_fire_guard = true;
  g_show_map = false;
  g_state = ST_PLAY;
  audio_play_song(song_for_sector(sector_idx));
}

/* Terminate handler for Ctrl-C so worker & synth children never leak. */
static void on_terminate_signal(void) {
  parallel_shutdown();
  audio_shutdown();
  exit(0);
}

/* ---- Input Handling (Raw PS/2 Keyboard + Non-Grabbed Mouse) ---- */

/* Process single-edge key presses across menus and tactical hotkeys. */
static void on_key_press(int key) {
  /* Global performance & multi-core toggles */
  if (key == 'f' || key == '`') {
    g_show_fps = !g_show_fps;
    return;
  }
  if (key == '[') {
    parallel_set_enabled(!parallel_is_enabled());
    audio_play_sfx(SFX_UI_SELECT);
    return;
  }

  switch (g_state) {
    case ST_TITLE:
      if (key == 'w' || key == KEY_UP) {
        g_menu_sel = (g_menu_sel + 5) % 6;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 's' || key == KEY_DOWN) {
        g_menu_sel = (g_menu_sel + 1) % 6;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == KEY_ENTER || key == ' ') {
        audio_play_sfx(SFX_UI_SELECT);
        if (g_menu_sel == 0) start_mission(0, false, true);
        else if (g_menu_sel == 1) start_mission(0, true, true);
        else if (g_menu_sel == 2) { g_state = ST_HANGAR; }
        else if (g_menu_sel == 3) { g_state = ST_HELP; }
        else if (g_menu_sel == 4) { g_state = ST_SCORES; }
        else { g_running = false; }
      } else if (key == KEY_BACKSPACE) {
        g_running = false;
      }
      break;

    case ST_HANGAR:
      if (key == 'a' || key == KEY_LEFT) {
        g_hangar_model = (g_hangar_model + 7) & 7;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 'd' || key == KEY_RIGHT) {
        g_hangar_model = (g_hangar_model + 1) & 7;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 'w' || key == KEY_UP) {
        g_hangar_sector = (g_hangar_sector + 5) % 6;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 's' || key == KEY_DOWN) {
        g_hangar_sector = (g_hangar_sector + 1) % 6;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 'c') {
        g_save.hull_paint = (g_save.hull_paint + 1) & 3;
        apply_hull_paint();
        save_write();
        audio_play_sfx(SFX_UI_SELECT);
      } else if (key == '-' && g_save.mouse_sens > 1) {
        g_save.mouse_sens--;
        save_write();
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == '=' && g_save.mouse_sens < 9) {
        g_save.mouse_sens++;
        save_write();
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == KEY_ENTER || key == ' ') {
        audio_play_sfx(SFX_UI_SELECT);
        start_mission(g_hangar_sector, false, true);
        g_player.scrap = 60 + g_hangar_sector * 35;
      } else if (key == KEY_BACKSPACE) {
        audio_play_sfx(SFX_UI_SELECT);
        enter_title_state();
      }
      break;

    case ST_HELP:
    case ST_SCORES:
      if (key == KEY_ENTER || key == ' ' || key == KEY_BACKSPACE) {
        audio_play_sfx(SFX_UI_SELECT);
        enter_title_state();
      }
      break;

    case ST_PLAY:
      if (key == 'p') {
        g_state = ST_PAUSE;
        g_pause_sel = 0;
        audio_play_sfx(SFX_UI_SELECT);
      } else if (key == '\t' || key == 'm') {
        g_show_map = !g_show_map;
        audio_play_sfx(SFX_UI_SELECT);
      } else if (key == '1') {
        g_player.heavy_weap = HWEAP_MORTAR;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == '2') {
        g_player.heavy_weap = HWEAP_RAILGUN;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == '3') {
        g_player.heavy_weap = HWEAP_SWARM;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 'j' || key == KEY_LEFT_ALT || key == KEY_RIGHT_ALT) {
        jump_edge = true;
      } else if (key == 'r') {
        mouse_hvy_latch = true;
      } else if (key == 'z') {
        world_trigger_action(ACT_DEPLOY_BEACON);
      } else if (key == 'x') {
        world_trigger_action(ACT_DEPLOY_SENTINEL);
      } else if (key == 'c') {
        world_trigger_action(ACT_DEPLOY_WINGMAN);
      } else if (key == 'v') {
        world_trigger_action(ACT_CYCLE_ORDER);
      } else if (key == 'b') {
        world_trigger_action(ACT_ORBITAL_ION);
      } else if (key == 'g') {
        if (key_held[KEY_LEFT_SHIFT] || key_held[KEY_RIGHT_SHIFT]) {
          g_god_mode = !g_god_mode;
          world_push_comms("DEV", g_god_mode ? "INVULNERABILITY ACTIVE" : "INVULNERABILITY OFF", 180);
        } else {
          g_chase_cam = !g_chase_cam;
          cam_pitch_look = g_chase_cam ? -68 : -24;
          audio_play_sfx(SFX_UI_SELECT);
        }
      } else if (key == '\\') {
        g_autopilot = !g_autopilot;
        world_push_comms("TAC-AI", g_autopilot ? "AUTOPILOT ENGAGED" : "MANUAL CONTROL", 180);
      } else if (key == '=' && (key_held[KEY_LEFT_SHIFT] || key_held[KEY_RIGHT_SHIFT])) {
        /* Quick sector-skip cheat for rapid testing */
        g_mission_state = 1;
      }
      break;

    case ST_PAUSE:
      if (key == 'p' || key == KEY_BACKSPACE) {
        g_state = ST_PLAY;
        menu_fire_guard = true;
        audio_play_sfx(SFX_UI_SELECT);
      } else if (key == 'w' || key == KEY_UP) {
        g_pause_sel = (g_pause_sel + 3) & 3;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 's' || key == KEY_DOWN) {
        g_pause_sel = (g_pause_sel + 1) & 3;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == KEY_ENTER || key == ' ') {
        audio_play_sfx(SFX_UI_SELECT);
        if (g_pause_sel == 0) {
          g_state = ST_PLAY;
          menu_fire_guard = true;
        }
        else if (g_pause_sel == 1) start_mission(g_sector_idx, g_skirmish_mode != 0, false);
        else if (g_pause_sel == 2) parallel_set_enabled(!parallel_is_enabled());
        else {
          record_high_score(g_player.score, g_sector_idx);
          enter_title_state();
        }
      }
      break;

    case ST_BANNER:
      if (key == KEY_ENTER || key == ' ') {
        audio_play_sfx(SFX_UI_SELECT);
        if (g_mission_state == 2 || g_sector_idx >= 5) {
          record_high_score(g_player.score, g_sector_idx);
          enter_title_state();
        } else {
          g_state = ST_UPGRADE;
          g_upg_sel = 0;
        }
      }
      break;

    case ST_UPGRADE:
      if (key == 'w' || key == KEY_UP) {
        g_upg_sel = (g_upg_sel + 5) % 6;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == 's' || key == KEY_DOWN) {
        g_upg_sel = (g_upg_sel + 1) % 6;
        audio_play_sfx(SFX_UI_MOVE);
      } else if (key == KEY_ENTER || key == ' ') {
        if (g_upg_sel == 5) {
          audio_play_sfx(SFX_UI_SELECT);
          start_mission(g_sector_idx + 1, false, false);
        } else {
          int* ptrs[5];
          ptrs[0] = &g_player.upg_armor;
          ptrs[1] = &g_player.upg_shield;
          ptrs[2] = &g_player.upg_cooling;
          ptrs[3] = &g_player.upg_cannon;
          ptrs[4] = &g_player.upg_thruster;
          int lvl = *ptrs[g_upg_sel];
          int cost = 35 + lvl * 25;
          if (lvl < 3 && g_player.scrap >= cost) {
            g_player.scrap -= cost;
            (*ptrs[g_upg_sel])++;
            audio_play_sfx(SFX_DEPLOY);
          } else {
            audio_play_sfx(SFX_OVERHEAT);
          }
        }
      }
      break;
  }
}

/* Drain non-blocking 2-byte raw keyboard records and PS/2 mouse deltas. */
static void poll_inputs(void) {
  unsigned char buf[32];
  int avail = fd_bytes_available(STDIN);
  while (avail > 0) {
    int n = read(STDIN, buf, avail < 32 ? (unsigned)avail : 32u);
    if (n <= 0) break;
    avail -= n;
    for (int i = 0; i < n; ++i) {
      if (raw_pending < 0) {
        raw_pending = buf[i];
        continue;
      }
      int code = raw_pending;
      raw_pending = -1;
      if (buf[i] == TERMINAL_RAW_RELEASE) {
        key_held[code & 255] = false;
      } else if (!key_held[code & 255]) {
        key_held[code & 255] = true;
        on_key_press(code & 255);
      }
    }
  }

  int ev;
  int mdx = 0, mdy = 0, wheel = 0;
  while ((ev = getmouse()) != 0) {
    mdx += MOUSE_DX(ev);
    mdy += MOUSE_DY(ev);
    wheel += MOUSE_WHEEL(ev);
    int b = MOUSE_BUTTONS(ev);
    if ((b & MOUSE_BUTTON_LEFT) && !(mouse_btn_mask & MOUSE_BUTTON_LEFT)) {
      mouse_pri_latch = true;
    }
    if ((b & MOUSE_BUTTON_RIGHT) && !(mouse_btn_mask & MOUSE_BUTTON_RIGHT)) {
      mouse_hvy_latch = true;
    }
    mouse_btn_mask = b;
  }

  if (menu_fire_guard && !key_held[' '] && !key_held[KEY_ENTER] &&
      !(mouse_btn_mask & MOUSE_BUTTON_LEFT)) {
    menu_fire_guard = false;
  }

  if (g_state == ST_PLAY && !g_show_map && !g_autopilot) {
    int sens = g_save.mouse_sens;
    /* Unified steering: horizontal mouse turns hull & camera together (no edge spin) */
    int turn_add = (mdx * (2 + sens)) >> 2;
    if (turn_add > 64) turn_add = 64;
    if (turn_add < -64) turn_add = -64;
    g_mouse_turn_step += turn_add;
    if (g_mouse_turn_step > 72) g_mouse_turn_step = 72;
    if (g_mouse_turn_step < -72) g_mouse_turn_step = -72;

    cam_pitch_look -= (mdy * (1 + sens)) >> 3;
    if (cam_pitch_look > 200) cam_pitch_look = 200;
    if (cam_pitch_look < -220) cam_pitch_look = -220;

    g_player.ret_x = SCREEN_W / 2;
    g_player.ret_y = 192;

    if (wheel > 0) g_player.heavy_weap = (g_player.heavy_weap + 1) % 3;
    if (wheel < 0) g_player.heavy_weap = (g_player.heavy_weap + 2) % 3;
  }
}

/* ---- Camera Rig Builders ---- */

/* Update `g_cam` for active gameplay (3rd-person chase default or 1P cockpit). */
static void update_play_camera(void) {
  struct Unit* pl = &g_units[0];
  if (g_god_mode && pl->kind == UNIT_PLAYER) {
    pl->hp = pl->max_hp;
    pl->shield = pl->max_shield;
  }

  if (key_held[KEY_UP])   cam_pitch_look += 6;
  if (key_held[KEY_DOWN]) cam_pitch_look -= 6;
  if (cam_pitch_look > 200) cam_pitch_look = 200;
  if (cam_pitch_look < -220) cam_pitch_look = -220;

  if (g_autopilot && pl->kind == UNIT_PLAYER) {
    cam_pitch_look = g_chase_cam ? -64 : -20;
  }

  g_cam.yaw = g_autopilot ? pl->turret_yaw : pl->yaw;
  g_cam.pitch = (cam_pitch_look + (g_chase_cam ? (pl->pitch >> 2) : (pl->pitch >> 1))) & ANGLE_MASK;
  g_cam.roll = g_chase_cam ? 0 : ((pl->roll >> 3) & ANGLE_MASK);
  g_cam.fov_focal = FOCAL_PX;
  mat3_from_euler(&g_cam.inv_view, g_cam.yaw, g_cam.pitch, g_cam.roll);
  mat3_transpose(&g_cam.view, &g_cam.inv_view);

  if (g_chase_cam) {
    int fx = isin(g_cam.yaw);
    int fz = icos(g_cam.yaw);
    g_cam.pos.x = pl->pos.x - fx * 10;
    g_cam.pos.z = pl->pos.z - fz * 10;
    int gh = terrain_height_at(g_cam.pos.x, g_cam.pos.z);
    g_cam.pos.y = pl->pos.y + ((9 * FIX_ONE) >> 1);
    if (g_cam.pos.y < gh + ((5 * FIX_ONE) >> 1)) {
      g_cam.pos.y = gh + ((5 * FIX_ONE) >> 1);
    }
  } else {
    g_cam.pos = pl->pos;
    g_cam.pos.y += (7 * FIX_ONE) >> 2;
  }
}

/* Update calm, sweeping orbital camera over the live Title Screen battle. */
static void update_attract_camera(int tick) {
  struct Unit* pl = &g_units[0];
  int ang = (tick * 2) & ANGLE_MASK;
  g_cam.pos.x = pl->pos.x - isin(ang) * 15;
  g_cam.pos.z = pl->pos.z - icos(ang) * 15;
  int gh = terrain_height_at(g_cam.pos.x, g_cam.pos.z);
  g_cam.pos.y = gh + ((13 * FIX_ONE) >> 1);
  g_cam.yaw = iatan2(pl->pos.x - g_cam.pos.x, pl->pos.z - g_cam.pos.z);
  g_cam.pitch = (-88) & ANGLE_MASK;
  g_cam.roll = 0;
  g_cam.fov_focal = FOCAL_PX;
  mat3_from_euler(&g_cam.inv_view, g_cam.yaw, g_cam.pitch, g_cam.roll);
  mat3_transpose(&g_cam.view, &g_cam.inv_view);
}

/* Render the interactive 3D Armory / Hangar turntable showcase scene. */
static void render_hangar_scene(int tick) {
  struct Vec3 ped;
  ped.x = 32 << CELL_SHIFT;
  ped.z = 16 << CELL_SHIFT;
  ped.y = terrain_height_at(ped.x, ped.z);

  g_cam.pos.x = ped.x;
  g_cam.pos.z = ped.z - (11 * FIX_ONE);
  g_cam.pos.y = ped.y + (9 * FIX_ONE >> 1);
  g_cam.yaw = 0;
  g_cam.pitch = (-110) & ANGLE_MASK;
  g_cam.roll = 0;
  g_cam.fov_focal = FOCAL_PX;
  mat3_from_euler(&g_cam.inv_view, g_cam.yaw, g_cam.pitch, g_cam.roll);
  mat3_transpose(&g_cam.view, &g_cam.inv_view);

  render3d_begin_frame(&g_cam, g_hangar_sector % 6, 0);
  render3d_add_light(ped.x + 4 * FIX_ONE, ped.y + 5 * FIX_ONE, ped.z - 4 * FIX_ONE,
                     16 * FIX_ONE, 10);
  render3d_emit_terrain(&g_cam);
  render3d_emit_ground_ring(&g_cam, ped, 4 * FIX_ONE, RGB12(3, 15, 11));

  int spin = (tick * 9) & ANGLE_MASK;
  struct Vec3 mpos = ped;
  mpos.y += FIX_HALF;

  switch (g_hangar_model & 7) {
    case 0: {
      render3d_emit_mesh(&g_cam, MESH_TANK_HULL, mpos, spin, 0, 0,
                         (5 * FIX_ONE) >> 2, g_hull_paint_mat, 0, RMODE_GOURAUD);
      struct Vec3 tp = mpos; tp.y += 0xC600;
      render3d_emit_mesh(&g_cam, MESH_TANK_TURRET, tp, (spin + 220) & ANGLE_MASK, 0, 0,
                         (5 * FIX_ONE) >> 2, g_hull_paint_mat, 0, RMODE_GOURAUD);
      render3d_emit_mesh(&g_cam, MESH_TANK_BARRELS, tp, (spin + 220) & ANGLE_MASK, 0, 0,
                         (5 * FIX_ONE) >> 2, -1, 0, RMODE_GOURAUD);
      break;
    }
    case 1:
      mpos.y += FIX_HALF;
      render3d_emit_mesh(&g_cam, MESH_SCOUT, mpos, spin, 0, 120,
                         (3 * FIX_ONE) >> 1, -1, 0, RMODE_GOURAUD);
      break;
    case 2: {
      render3d_emit_mesh(&g_cam, MESH_GOLIATH_HULL, mpos, spin, 0, 0,
                         (5 * FIX_ONE) >> 2, -1, 0, RMODE_GOURAUD);
      struct Vec3 tp = mpos; tp.y += 0xE000;
      render3d_emit_mesh(&g_cam, MESH_GOLIATH_TURRET, tp, (spin - 180) & ANGLE_MASK, 0, 0,
                         (5 * FIX_ONE) >> 2, -1, 0, RMODE_GOURAUD);
      break;
    }
    case 3: {
      struct Vec3 pel = mpos; pel.y += 2 * FIX_ONE;
      render3d_emit_mesh(&g_cam, MESH_STRIDER_PELVIS, pel, spin, 0, 0, FIX_ONE, -1, 0, RMODE_GOURAUD);
      int rx = icos(spin), rz = -isin(spin), fx = isin(spin), fz = icos(spin);
      for (int leg = 0; leg < 2; ++leg) {
        int side = leg == 0 ? -1 : 1;
        int ph = (tick * 48 + (leg ? ANGLE_HALF : 0)) & ANGLE_MASK;
        int tp_a = (isin(ph) * 300) >> 16;
        struct Vec3 hip = pel;
        hip.x += fixmul(rx, 0x8800 * side);
        hip.z += fixmul(rz, 0x8800 * side);
        render3d_emit_mesh(&g_cam, MESH_STRIDER_THIGH, hip, spin, tp_a & ANGLE_MASK, 0,
                           FIX_ONE, -1, 0, RMODE_GOURAUD);
        struct Vec3 knee = hip;
        knee.x += fixmul(fx, fixmul(isin(tp_a), 0xDC00));
        knee.z += fixmul(fz, fixmul(isin(tp_a), 0xDC00));
        knee.y -= fixmul(icos(tp_a), 0xDC00);
        render3d_emit_mesh(&g_cam, MESH_STRIDER_SHIN, knee, spin, (tp_a - 200) & ANGLE_MASK, 0,
                           FIX_ONE, -1, 0, RMODE_GOURAUD);
      }
      struct Vec3 tor = pel; tor.y += 0x2800;
      render3d_emit_mesh(&g_cam, MESH_STRIDER_TORSO, tor, spin, 0, 0, FIX_ONE, -1, 0, RMODE_GOURAUD);
      break;
    }
    case 4:
      mpos.y += (3 * FIX_ONE) >> 1;
      render3d_emit_mesh(&g_cam, MESH_GUNSHIP, mpos, spin, 0, 160,
                         (5 * FIX_ONE) >> 2, -1, 0, RMODE_GOURAUD);
      break;
    case 5: {
      render3d_emit_mesh(&g_cam, MESH_RADAR_BASE, mpos, 0, 0, 0, FIX_ONE, -1, 0, RMODE_GOURAUD);
      struct Vec3 dp = mpos; dp.y += 0x1A400;
      render3d_emit_mesh(&g_cam, MESH_RADAR_DISH, dp, spin * 2, 0, 0, FIX_ONE, -1, 0, RMODE_GOURAUD);
      render3d_emit_mesh(&g_cam, MESH_SHIELD_DOME, mpos, spin, 0, 0,
                         3 * FIX_ONE, -1, 0, RMODE_TRANSLUCENT);
      break;
    }
    case 6:
      render3d_emit_mesh(&g_cam, MESH_EXTRACTOR, mpos, spin, 0, 0, FIX_ONE, -1, 0, RMODE_GOURAUD);
      break;
    default: {
      mpos.y += 2 * FIX_ONE;
      int sc = (7 * FIX_ONE) >> 3;
      render3d_emit_mesh(&g_cam, MESH_BOSS_CORE, mpos, spin, 0, 0, sc, -1, 0, RMODE_GOURAUD);
      render3d_emit_mesh(&g_cam, MESH_BOSS_WING_L, mpos, spin, 0, 0, sc, -1, 0, RMODE_GOURAUD);
      render3d_emit_mesh(&g_cam, MESH_BOSS_WING_R, mpos, spin, 0, 0, sc, -1, 0, RMODE_GOURAUD);
      render3d_emit_mesh(&g_cam, MESH_BOSS_BELLY, mpos, spin, 0, 0, sc, -1, 0, RMODE_GOURAUD);
      render3d_emit_mesh(&g_cam, MESH_BOSS_DORSAL, mpos, spin, 0, 0, sc, -1, 0, RMODE_GOURAUD);
      break;
    }
  }

  parallel_render_bands(g_pixel_fb, true);
  hud_clear_dashboard_strip(g_pixel_fb);
}

/* ---- CLI Parsing & Benchmark Runner ---- */

/* Parse a non-negative decimal integer from ASCII string `s`. */
static int parse_int(const char* s) {
  int v = 0;
  while (*s >= '0' && *s <= '9') {
    v = v * 10 + (*s - '0');
    ++s;
  }
  return v;
}

/* Parse optional command-line flags (`bench`, `silent`, `hangar`, `cockpit`, `sector=N`). */
static void parse_cli(int argc, char** argv) {
  for (int i = 1; i < argc; ++i) {
    char* a = argv[i];
    if (strcmp(a, "bench") == 0) g_bench_arg = true;
    else if (strcmp(a, "silent") == 0) g_silent_arg = true;
    else if (strcmp(a, "hangar") == 0) g_start_hangar_arg = true;
    else if (strcmp(a, "cockpit") == 0) g_chase_cam = false;
    else if (strncmp(a, "sector=", 7) == 0) {
      int s = parse_int(a + 7);
      if (s >= 1 && s <= 6) g_start_sector_arg = s - 1;
    }
  }
}

/* Run deterministic 120-frame 3D multi-core combat benchmark and print stats. */
static int run_benchmark(void) {
  g_state = ST_PLAY;
  world_generate_sector(0, BIOME_EMERALD, 0x12345678u, true);
  update_attract_camera(0);
  int cores = parallel_worker_count();
  unsigned f0 = get_vga_frame_counter();
  int total_tris = 0;
  for (int f = 0; f < 120; ++f) {
    world_step(1, 0, 0, 0, false, false, true);
    update_attract_camera(f);
    render3d_begin_frame(&g_cam, g_biome_id, g_sky_flash);
    world_emit_scene(&g_cam, false, f);
    parallel_render_bands(g_pixel_fb, true);
    hud_draw_dashboard(g_pixel_fb, &g_cam, f);
    total_tris += g_share->tri_count;
    if ((f & 15) == 15) {
      unsigned el = get_vga_frame_counter() - f0;
      if (el < 1u) el = 1u;
      int cur_fps = (int)(((unsigned)(f + 1) * 60u) / el);
      hud_update_combat_overlay(&g_cam, f, true, cur_fps, g_share->tri_count, cores);
    }
  }
  unsigned elapsed_vga = get_vga_frame_counter() - f0;
  if (elapsed_vga < 1u) elapsed_vga = 1u;
  int avg_fps = (int)((120u * 60u) / elapsed_vga);
  int avg_tris = total_tris / 120;

  strncpy(g_comms_speaker, "BENCHMARK:", 15);
  strncpy(g_comms_text, "120 FRAMES COMPLETE - SEE TELEMETRY BELOW (gemini-4-carbon)", 63);
  g_comms_timer = 90;
  hud_update_combat_overlay(&g_cam, 120, true, avg_fps, avg_tris, cores);

  unsigned hold_f = get_vga_frame_counter();
  unsigned hold_j = get_current_jiffies();
  while (get_vga_frame_counter() - hold_f < 60u && get_current_jiffies() - hold_j < 2000u) {
    sleep(2);
  }

  hud_hide_all_sprites();
  parallel_shutdown();
  audio_shutdown();
  int pargs[3];
  pargs[0] = avg_fps;
  pargs[1] = avg_tris;
  pargs[2] = cores;
  printf("IRONCLAD 3D Benchmark (gemini-4-carbon): %d FPS avg (%d tris/frame, %d render cores)\n",
         pargs);
  return 0;
}

/* Main entry point for `/sbin/ironclad`. */
int main(int argc, char** argv) {
  parse_cli(argc, argv);

  g_pixel_fb = get_pixel_fb();
  if ((int)g_pixel_fb == -1 || g_pixel_fb == NULL) {
    puts("ironclad: get_pixel_fb() failed\n");
    return 1;
  }

  /* Clear terminal text & hide blinking cursor, then let terminal flush it */
  puts("\x1b[?25l\x1b[2J");
  unsigned hf = get_vga_frame_counter();
  unsigned hj = get_current_jiffies();
  while (get_vga_frame_counter() - hf < 6u && get_current_jiffies() - hj < 1200u) {
    sleep(1);
  }

  g_tilemap = get_tilemap();
  g_tile_fb = get_tile_fb();
  g_spritemap = get_spritemap();

  math3d_init();
  models_init();
  save_load();
  apply_hull_paint();

  register_handler(SIGNAL_TERMINATE, (void*)on_terminate_signal);
  audio_init(g_silent_arg || g_bench_arg);

  if (parallel_init(g_pixel_fb) < 0) {
    audio_shutdown();
    puts("ironclad: failed to map 3D band buffers\n");
    return 1;
  }

  hud_init(g_pixel_fb, g_tile_fb, g_tilemap, g_spritemap);

  if (g_bench_arg) {
    return run_benchmark();
  }

  set_keyboard_raw(1);

  if (g_start_sector_arg >= 0) {
    start_mission(g_start_sector_arg, false, true);
  } else if (g_start_hangar_arg) {
    enter_title_state();
    g_state = ST_HANGAR;
  } else {
    enter_title_state();
  }

  unsigned last_vga = get_vga_frame_counter();
  unsigned fps_ref = last_vga;
  int fps_cnt = 0;
  int fps_val = 60;
  int render_tick = 0;

  while (g_running) {
    poll_inputs();
    audio_tick_heartbeat();
    parallel_touch_heartbeat();

    unsigned now_vga = get_vga_frame_counter();
    int dt = (int)(now_vga - last_vga);
    if (dt < 1) dt = 1;
    last_vga = now_vga;
    render_tick += dt;

    if (g_state == ST_TITLE || g_state == ST_HELP || g_state == ST_SCORES) {
      world_step(dt, 0, 0, 0, false, false, true);
      update_attract_camera(render_tick);
      render3d_begin_frame(&g_cam, g_biome_id, g_sky_flash);
      world_emit_scene(&g_cam, false, render_tick);
      parallel_render_bands(g_pixel_fb, true);
      hud_clear_dashboard_strip(g_pixel_fb);

      if (g_state == ST_TITLE) hud_draw_title_overlay(g_menu_sel, &g_save, render_tick);
      else if (g_state == ST_HELP) hud_draw_how_to_play();
      else hud_draw_high_scores(&g_save);
    } else if (g_state == ST_HANGAR) {
      render_hangar_scene(render_tick);
      hud_draw_hangar_overlay(0, g_hangar_model, g_hangar_sector, &g_save, render_tick);
    } else if (g_state == ST_PLAY) {
      if (g_show_map) {
        /* Pause simulation while tactical satellite map is open */
        g_mouse_turn_step = 0;
        jump_edge = false;
        mouse_pri_latch = false;
        mouse_hvy_latch = false;
        hud_draw_dashboard(g_pixel_fb, &g_cam, render_tick);
        hud_draw_tactical_map(g_pixel_fb, render_tick);
      } else {
        int fwd = (key_held['w'] ? 1 : 0) - (key_held['s'] ? 1 : 0);
        int turn = ((key_held['d'] || key_held[KEY_RIGHT]) ? 1 : 0) -
                   ((key_held['a'] || key_held[KEY_LEFT]) ? 1 : 0);
        bool boost = key_held[KEY_LEFT_SHIFT] || key_held[KEY_RIGHT_SHIFT];
        unsigned btns = 0;
        if (!menu_fire_guard &&
            ((mouse_btn_mask & MOUSE_BUTTON_LEFT) || mouse_pri_latch ||
             key_held[' '] || key_held[KEY_ENTER])) {
          btns |= BTN_FIRE_PRI;
        }
        if ((mouse_btn_mask & MOUSE_BUTTON_RIGHT) || mouse_hvy_latch || key_held['r']) {
          btns |= BTN_FIRE_HEAVY;
        }
        mouse_pri_latch = false;
        mouse_hvy_latch = false;
        if (key_held['q']) btns |= BTN_STRAFE_L;
        if (key_held['e']) btns |= BTN_STRAFE_R;

        update_play_camera();
        world_update_reticle_aim(&g_cam);
        world_step(dt, btns, fwd, turn, boost, jump_edge, g_autopilot);
        jump_edge = false;
        update_play_camera();

        if (g_mission_state != 0) {
          g_state = ST_BANNER;
          if (g_mission_state == 1) {
            int hp_pct = (g_units[0].hp * 100) / (g_units[0].max_hp > 0 ? g_units[0].max_hp : 1);
            g_banner_medal = hp_pct >= 80 ? 4 : (hp_pct >= 55 ? 3 : (hp_pct >= 30 ? 2 : 1));
            g_banner_bonus = 40 + g_banner_medal * 15;
            g_player.scrap += g_banner_bonus;
            g_player.score += 500 + g_banner_medal * 200;
            audio_play_song(SONG_VICTORY);
          } else {
            g_banner_medal = 0;
            g_banner_bonus = 0;
            audio_play_song(SONG_SILENCE);
          }
        }

        render3d_begin_frame(&g_cam, g_biome_id, g_sky_flash);
        world_emit_scene(&g_cam, !g_chase_cam, render_tick);
        parallel_render_bands(g_pixel_fb, true);
        hud_draw_dashboard(g_pixel_fb, &g_cam, render_tick);
        hud_update_combat_overlay(&g_cam, render_tick, g_show_fps,
                                  fps_val, g_share->tri_count, parallel_worker_count());
      }
    } else if (g_state == ST_PAUSE) {
      render3d_begin_frame(&g_cam, g_biome_id, 0);
      world_emit_scene(&g_cam, !g_chase_cam, render_tick);
      parallel_render_bands(g_pixel_fb, true);
      hud_draw_dashboard(g_pixel_fb, &g_cam, render_tick);
      hud_draw_pause_overlay(g_pause_sel);
    } else if (g_state == ST_BANNER) {
      update_attract_camera(render_tick);
      render3d_begin_frame(&g_cam, g_biome_id, g_sky_flash);
      world_emit_scene(&g_cam, false, render_tick);
      parallel_render_bands(g_pixel_fb, true);
      hud_clear_dashboard_strip(g_pixel_fb);
      hud_draw_sector_banner(g_sector_idx, g_mission_state == 1, g_mission_state == 2,
                             g_banner_medal, g_banner_bonus);
    } else if (g_state == ST_UPGRADE) {
      update_attract_camera(render_tick);
      render3d_begin_frame(&g_cam, g_biome_id, 0);
      world_emit_scene(&g_cam, false, render_tick);
      parallel_render_bands(g_pixel_fb, true);
      hud_clear_dashboard_strip(g_pixel_fb);
      hud_draw_upgrade_overlay(g_upg_sel, &g_save);
    }

    fps_cnt++;
    if ((int)(now_vga - fps_ref) >= 60) {
      fps_val = (fps_cnt * 60) / (int)(now_vga - fps_ref);
      fps_cnt = 0;
      fps_ref = now_vga;
    }
  }

  hud_hide_all_sprites();
  parallel_shutdown();
  audio_shutdown();
  set_keyboard_raw(0);
  return 0;
}
