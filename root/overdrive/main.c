/*
 * OVERDRIVE -- 3D Arcade Drift GP for Dioptase (created by gemini-4-neon).
 *
 * Entry point, CLI option parsing (--demo, --silent, --bench, --selftest),
 * VGA display ownership, raw keyboard & PS/2 mouse input polling, 60 Hz
 * fixed-timestep loop, and game state machine.
 */

#include "overdrive.h"
#include "../crt/sys.h"
#include "../crt/print.h"
#include "../crt/unistd.h"
#include "../crt/ps2.h"
#include "../crt/mouse.h"
#include "../crt/terminal.h"

volatile short* g_tilemap = NULL;
volatile short* g_tile_fb = NULL;
volatile short* g_spritemap = NULL;
volatile short* g_pixel_fb = NULL;
struct RenderScene g_scene;

int g_state = STATE_TITLE;
int g_mode = MODE_DEMO;
int g_biome = BIOME_EMERALD;
int g_stage_num = 1;
int g_lap = 1;
int g_total_laps = 1;
int g_score = 0;
int g_time_left = 0;
int g_race_ticks = 0;
int g_countdown = 0;
int g_go_timer = 0;
int g_ta_new_pb = 0;
int g_position = 1;
int g_total_cars = 8;
int g_radio_station = 0;
int g_muted = 0;
int g_mirror_on = 1;
int g_cam_mode = CAM_CHASE;
int g_menu_sel = 0;
int g_garage_car = 0;
int g_track_sel = 0;
int g_autopilot = 1;
int g_fps = 60;
int g_tour_route[3] = { 0, -1, -1 };
int g_gp_points = 0;
int g_near_misses = 0;
int g_max_drift_score = 0;
int g_fork_left_biome = BIOME_NEON;
int g_fork_right_biome = BIOME_CANYON;
int g_next_biome = BIOME_NEON;
int g_stage_saved_time = 60 * 60;
int g_stage_saved_ticks = 0;
int g_stage_saved_nitro = 500;
struct Popup g_popup;

static bool g_running = true;
static bool g_key_down[256];
static int g_raw_kbd = 0;
static int g_pending_code = -1;
static int g_mouse_buttons = 0;
static int g_prev_mouse_buttons = 0;
static int g_mouse_dx = 0;
static int g_silent = 0;

static int str_eq(const char* a, const char* b) {
  while (*a && *b) {
    if (*a != *b) return 0;
    ++a; ++b;
  }
  return *a == 0 && *b == 0;
}

static void clear_held_keys(void) {
  int i;
  for (i = 0; i < 256; ++i) g_key_down[i] = false;
}

static void start_title_attract(void) {
  clear_held_keys();
  g_state = STATE_TITLE;
  g_autopilot = 1;
  g_menu_sel = 0;
  race_init_stage(BIOME_EMERALD, MODE_DEMO, CAR_CLASS_GTR, 1);
}

static void launch_selected_race(void) {
  int start_biome = (g_mode == MODE_TOUR) ? BIOME_EMERALD : g_track_sel;
  clear_held_keys();
  g_autopilot = (g_mode == MODE_DEMO) ? 1 : 0;
  race_init_stage(start_biome, g_mode, g_garage_car, 1);
  if (g_mode == MODE_DEMO) {
    g_state = STATE_RACE;
  } else {
    g_state = STATE_COUNTDOWN;
    g_countdown = 180;
  }
}

/* Handle single-press discrete key edges for menus, camera, radio & pause. */
static void handle_key_press(int code) {
  /* Global hotkeys available anywhere */
  if (code == 'm' || code == 'M') {
    g_muted = !g_muted;
    audio_set_mute(g_muted);
    return;
  }
  if (code == 'r' || code == 'R') {
    g_radio_station = (g_radio_station + 1) % 5;
    audio_set_song(g_radio_station);
    audio_play_sfx(SFX_MENU_MOVE);
    return;
  }

  if (g_state == STATE_TITLE) {
    if (code == KEY_UP || code == 'w' || code == 'W') {
      g_menu_sel = (g_menu_sel + 5) % 6;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if (code == KEY_DOWN || code == 's' || code == 'S') {
      g_menu_sel = (g_menu_sel + 1) % 6;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if (code == KEY_ENTER || code == ' ') {
      audio_play_sfx(SFX_MENU_OK);
      if (g_menu_sel == 0) { g_mode = MODE_TOUR; g_state = STATE_GARAGE; }
      else if (g_menu_sel == 1) { g_mode = MODE_GP; g_state = STATE_GARAGE; }
      else if (g_menu_sel == 2) { g_mode = MODE_TIME_ATTACK; g_state = STATE_GARAGE; }
      else if (g_menu_sel == 3) { g_mode = MODE_DEMO; launch_selected_race(); }
      else if (g_menu_sel == 4) { g_state = STATE_HELP; }
      else { g_running = false; }
    } else if (code == 'q' || code == 'Q' || code == 0x1B) {
      g_running = false;
    } else if (code >= '1' && code <= '6') {
      g_menu_sel = code - '1';
      handle_key_press(KEY_ENTER);
    }
  } else if (g_state == STATE_GARAGE) {
    if (code == KEY_LEFT || code == 'a' || code == 'A') {
      g_garage_car = (g_garage_car + 2) % 3;
      g_scene.garage_angle = 320;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if (code == KEY_RIGHT || code == 'd' || code == 'D') {
      g_garage_car = (g_garage_car + 1) % 3;
      g_scene.garage_angle = 320;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if ((code == KEY_UP || code == 'w' || code == 'W') && g_mode != MODE_TOUR) {
      g_track_sel = (g_track_sel + NUM_BIOMES - 1) % NUM_BIOMES;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if ((code == KEY_DOWN || code == 's' || code == 'S') && g_mode != MODE_TOUR) {
      g_track_sel = (g_track_sel + 1) % NUM_BIOMES;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if (code == KEY_ENTER || code == ' ') {
      audio_play_sfx(SFX_MENU_OK);
      launch_selected_race();
    } else if (code == KEY_BACKSPACE || code == 'q' || code == 'Q') {
      audio_play_sfx(SFX_MENU_MOVE);
      start_title_attract();
    }
  } else if (g_state == STATE_RACE || g_state == STATE_COUNTDOWN) {
    if (g_mode == MODE_DEMO && (code == KEY_ENTER || code == ' ' || code == 0x1B)) {
      start_title_attract();
      return;
    }
    if (code == 'p' || code == 'P' || code == 0x1B) {
      g_state = STATE_PAUSE;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if (code == 'v' || code == 'V') {
      g_cam_mode = (g_cam_mode + 1) % 3;
      audio_play_sfx(SFX_MENU_MOVE);
    } else if (code == 'n' || code == 'N') {
      g_mirror_on = !g_mirror_on;
      audio_play_sfx(SFX_MENU_MOVE);
    }
  } else if (g_state == STATE_PAUSE) {
    if (code == 'p' || code == 'P' || code == KEY_ENTER || code == ' ') {
      clear_held_keys();
      g_state = (g_countdown > 0) ? STATE_COUNTDOWN : STATE_RACE;
      audio_play_sfx(SFX_MENU_OK);
    } else if (code == 'v' || code == 'V') {
      g_cam_mode = (g_cam_mode + 1) % 3;
    } else if (code == 0x1B || code == 'q' || code == 'Q') {
      start_title_attract();
    }
  } else if (g_state == STATE_STAGE_DONE) {
    if (code == KEY_ENTER || code == ' ') {
      clear_held_keys();
      audio_play_sfx(SFX_MENU_OK);
      race_start_next_stage();
    } else if (code == 'q' || code == 'Q') {
      audio_play_sfx(SFX_MENU_MOVE);
      start_title_attract();
    }
  } else if (g_state == STATE_RESULTS) {
    if (code == KEY_ENTER || code == ' ') {
      audio_play_sfx(SFX_MENU_OK);
      launch_selected_race();
    } else if (code == 0x1B || code == 'q' || code == 'Q') {
      audio_play_sfx(SFX_MENU_MOVE);
      start_title_attract();
    }
  } else if (g_state == STATE_HELP) {
    if (code == KEY_ENTER || code == ' ' || code == 0x1B || code == 'q' || code == 'Q') {
      audio_play_sfx(SFX_MENU_MOVE);
      g_state = STATE_TITLE;
    }
  }
}

/* Poll raw terminal key records (with getkey() fallback) and PS/2 mouse events. */
static void poll_input(void) {
  if (g_raw_kbd) {
    unsigned char buf[32];
    int avail = fd_bytes_available(STDIN);
    while (avail > 0) {
      int n = read(STDIN, buf, avail < 32 ? avail : 32);
      int i;
      if (n <= 0) break;
      avail -= n;
      for (i = 0; i < n; ++i) {
        if (g_pending_code < 0) {
          g_pending_code = buf[i];
          continue;
        }
        {
          int code = g_pending_code;
          g_pending_code = -1;
          if (buf[i] == TERMINAL_RAW_RELEASE) {
            g_key_down[code & 255] = false;
          } else if (!g_key_down[code & 255]) {
            g_key_down[code & 255] = true;
            handle_key_press(code & 255);
          }
        }
      }
    }
  } else {
    unsigned ev;
    while ((ev = getkey()) != 0) {
      int code = (int)(ev & 0xFF);
      int rel = (int)((ev >> 8) & 1);
      if (rel) {
        g_key_down[code] = false;
      } else if (!g_key_down[code]) {
        g_key_down[code] = true;
        handle_key_press(code);
      }
    }
  }

  /* Poll PS/2 mouse for click-to-confirm and optional mouse drift/nitro */
  {
    int mev;
    g_prev_mouse_buttons = g_mouse_buttons;
    g_mouse_dx = 0;
    while ((mev = getmouse()) != 0) {
      g_mouse_dx += MOUSE_DX(mev);
      g_mouse_buttons = MOUSE_BUTTONS(mev);
    }
    if ((g_mouse_buttons & MOUSE_BUTTON_LEFT) && !(g_prev_mouse_buttons & MOUSE_BUTTON_LEFT)) {
      if (g_state == STATE_TITLE || g_state == STATE_GARAGE || g_state == STATE_STAGE_DONE || g_state == STATE_RESULTS || g_state == STATE_HELP) {
        handle_key_press(KEY_ENTER);
      }
    }
  }
}

/* ---- Deterministic Guest Self-Test (--selftest) ---- */
static int run_selftest(void) {
  int b, t, non_zero = 0;
  puts("OVERDRIVE guest selftest starting...\n");

  /* 1. Verify hardware fixmul (fable/isa-arith mulh + mul) */
  if (fixmul(FIX_ONE * 3, FIX_HALF) != (FIX_ONE * 3) / 2) {
    puts("***FAIL fixmul positive\n");
    return 1;
  }
  if (fixmul(-FIX_ONE * 4, FIX_HALF) != -FIX_ONE * 2) {
    puts("***FAIL fixmul negative\n");
    return 1;
  }

  /* 2. Verify all 6 biomes generate valid tracks & Y-forks */
  for (b = 0; b < NUM_BIOMES; ++b) {
    track_generate(b, MODE_TOUR);
    if (g_seg_count < 800 || g_seg_count > MAX_SEGS) {
      puts("***FAIL track_generate seg_count\n");
      return 1;
    }
  }

  /* 3. Verify VGA MMIO mappings, 3-core parallel pool, physics & 3D rendering */
  g_tilemap = get_tilemap();
  g_tile_fb = get_tile_fb();
  g_spritemap = get_spritemap();
  g_pixel_fb = get_pixel_fb();
  if ((int)g_pixel_fb == -1 || (int)g_tile_fb == -1) {
    puts("***FAIL VGA MMIO map\n");
    return 1;
  }
  hud_init_tiles_and_sprites();
  parallel_init();

  /* Run 45 ticks of AI autopilot racing + render 6 frames across Emerald & Neon */
  race_init_stage(BIOME_EMERALD, MODE_TOUR, CAR_CLASS_GTR, 1);
  g_state = STATE_RACE;
  for (t = 0; t < 45; ++t) {
    int a, br, st, dr, ni;
    autopilot_compute(&a, &br, &st, &dr, &ni);
    race_tick(a, br, st, dr, ni);
    if ((t % 8) == 0) {
      render_prepare_scene();
      parallel_render_frame(&g_scene, 0);
      hud_draw_frame();
    }
  }
  if (g_scene.player.speed < 5000 || g_scene.player.z <= 6 * SEG_LEN) {
    puts("***FAIL physics did not advance player\n");
    parallel_shutdown();
    return 1;
  }
  for (t = 0; t < VIEW_PIXELS; t += 17) {
    if (g_backbuf[t] != 0) non_zero++;
  }
  if (non_zero < 1000) {
    puts("***FAIL framebuffer mostly blank\n");
    parallel_shutdown();
    return 1;
  }

  /* 4. Render Spinning 3D Garage frame */
  g_scene.garage_car = CAR_CLASS_F1;
  g_scene.garage_angle = 360;
  parallel_render_frame(&g_scene, 1);

  /* 5. Verify persistent records save/load */
  records_load();
  records_submit_score(31337, MODE_TOUR, CAR_CLASS_KITSUNE, BIOME_NEON, 0);
  records_load();
  if (g_save.scores[0].score < 31337) {
    puts("***FAIL records persistence\n");
    parallel_shutdown();
    return 1;
  }

  /* 6. Brief audio process startup/shutdown check */
  audio_start(0);
  audio_set_song(0);
  audio_play_sfx(SFX_GO);
  audio_update_engine(6400, 24000, 4, 2, 1, 0, 0, 1);
  sleep(3);
  audio_stop();

  parallel_shutdown();
  puts("***PASS overdrive guest selftest\n");
  return 0;
}

/* ---- Deterministic 60-Frame 3D Benchmark (--bench) ---- */
static int run_bench(void) {
  int f;
  unsigned j0, j1, vf0, vf1;
  g_tilemap = get_tilemap();
  g_tile_fb = get_tile_fb();
  g_spritemap = get_spritemap();
  g_pixel_fb = get_pixel_fb();
  hud_init_tiles_and_sprites();
  parallel_init();
  race_init_stage(BIOME_EMERALD, MODE_DEMO, CAR_CLASS_GTR, 1);
  g_state = STATE_RACE;
  g_scene.player.speed = 28500;
  g_scene.player.drift_dir = 1;
  g_scene.player.drift_tier = 2;
  g_scene.player.boost_timer = 60;
  g_scene.player.boost_tier = 2;

  /* Warmup 2 frames */
  for (f = 0; f < 2; ++f) {
    render_prepare_scene();
    parallel_render_frame(&g_scene, 0);
  }

  j0 = get_current_jiffies();
  vf0 = get_vga_frame_counter();
  for (f = 0; f < 60; ++f) {
    int a, br, st, dr, ni;
    autopilot_compute(&a, &br, &st, &dr, &ni);
    race_tick(a, br, st, dr, ni);
    render_prepare_scene();
    parallel_render_frame(&g_scene, 0);
    hud_draw_frame();
  }
  j1 = get_current_jiffies();
  vf1 = get_vga_frame_counter();

  {
    int was_par = g_parallel_active;
    parallel_shutdown();
    puts("OVERDRIVE bench (60 frames, ");
    puts(was_par ? "3-core" : "1-core");
    puts("): jiffies=");
    print_unsigned(j1 - j0);
    puts(" vga_frames=");
    print_unsigned(vf1 - vf0);
    puts("\n");
  }
  return 0;
}

int main(int argc, char** argv) {
  int i;
  int start_demo = 0;
  int start_stage = -1;
  unsigned last_vf, fps_vf;
  int fps_frames = 0;

  for (i = 1; i < argc; ++i) {
    if (str_eq(argv[i], "--selftest")) return run_selftest();
    if (str_eq(argv[i], "--bench")) return run_bench();
    if (str_eq(argv[i], "--demo")) start_demo = 1;
    if (str_eq(argv[i], "--silent")) g_silent = 1;
    if (argv[i][0] == 's' && argv[i][1] == 't' && argv[i][2] == 'a' &&
        argv[i][3] == 'g' && argv[i][4] == 'e' && argv[i][5] == '=') {
      start_stage = argv[i][6] - '0';
    }
  }

  /* Take ownership of terminal & display cleanly (docs/terminal.md). */
  write(STDOUT, "\x1b[?25l", 6);
  g_raw_kbd = (set_keyboard_raw(1) == 0) ? 1 : 0;

  g_tilemap = get_tilemap();
  g_tile_fb = get_tile_fb();
  g_spritemap = get_spritemap();
  g_pixel_fb = get_pixel_fb();
  if ((int)g_pixel_fb == -1 || (int)g_tile_fb == -1) {
    puts("OVERDRIVE: failed to map VGA display\n");
    return 1;
  }

  records_load();
  hud_init_tiles_and_sprites();
  parallel_init();
  audio_start(g_silent);

  if (start_demo) {
    g_mode = MODE_DEMO;
    g_autopilot = 1;
    g_state = STATE_RACE;
    race_init_stage(start_stage >= 0 ? start_stage : BIOME_EMERALD, MODE_DEMO, CAR_CLASS_GTR, 1);
  } else if (start_stage >= 0) {
    g_mode = MODE_GP;
    g_track_sel = clamp_i(start_stage, 0, NUM_BIOMES - 1);
    launch_selected_race();
  } else {
    start_title_attract();
  }

  last_vf = get_vga_frame_counter();
  fps_vf = last_vf;

  while (g_running) {
    unsigned now_vf = get_vga_frame_counter();
    int ticks, t, wait_spins = 0;
    /* Lock fast frames cleanly to 60 Hz VGA VBlank instead of running physics >60 Hz! */
    while (now_vf == last_vf && wait_spins < 200) {
      yield();
      now_vf = get_vga_frame_counter();
      wait_spins++;
    }
    ticks = (int)(now_vf - last_vf);
    if (ticks < 1) ticks = 1;
    if (ticks > 4) ticks = 4; /* Cap catch-up ticks on slow frames */
    last_vf = now_vf;

    poll_input();

    for (t = 0; t < ticks; ++t) {
      if (g_state == STATE_TITLE) {
        int a, br, st, dr, ni;
        autopilot_compute(&a, &br, &st, &dr, &ni);
        race_tick(a, br, st, dr, ni);
      } else if (g_state == STATE_GARAGE) {
        g_scene.garage_angle = (g_scene.garage_angle + 2) & TRIG_MASK;
        g_scene.frame++;
      } else if (g_state == STATE_RACE || g_state == STATE_COUNTDOWN) {
        int a = 0, br = 0, st = 0, dr = 0, ni = 0;
        if (g_autopilot || g_mode == MODE_DEMO) {
          autopilot_compute(&a, &br, &st, &dr, &ni);
        } else {
          /* Pure deterministic keyboard driving controls (no stray mouse auto-steer or auto-gas!) */
          a = (g_key_down['w'] || g_key_down['W'] || g_key_down[KEY_UP]) ? 1 : 0;
          br = (g_key_down['s'] || g_key_down['S'] || g_key_down[KEY_DOWN]) ? 1 : 0;
          if (g_key_down['a'] || g_key_down['A'] || g_key_down[KEY_LEFT]) st -= 1;
          if (g_key_down['d'] || g_key_down['D'] || g_key_down[KEY_RIGHT]) st += 1;
          dr = (g_key_down[' '] || g_key_down[KEY_LEFT_SHIFT] || g_key_down[KEY_RIGHT_SHIFT]) ? 1 : 0;
          ni = (g_key_down['e'] || g_key_down['E'] || g_key_down['x'] || g_key_down['X']) ? 1 : 0;
        }
        race_tick(a, br, st, dr, ni);
      } else if (g_state == STATE_RESULTS || g_state == STATE_STAGE_DONE) {
        g_scene.frame++;
      }
    }

    /* Update 4th-core automotive engine DSP & heartbeat */
    {
      struct PlayerCar* pl = &g_scene.player;
      int eng_on = (g_state == STATE_RACE || g_state == STATE_COUNTDOWN);
      audio_update_engine(pl->rpm, pl->speed, pl->gear, pl->drift_tier,
                          pl->boost_timer > 0 ? pl->boost_tier : 0,
                          pl->offroad, pl->in_tunnel, eng_on);
      if ((fps_frames & 7) == 0) audio_heartbeat(now_vf);
    }

    /* Render 3D scene in parallel across 3 cores + flush crisp 640x480 tile HUD */
    if (g_state == STATE_GARAGE) {
      g_scene.garage_car = g_garage_car;
      parallel_render_frame(&g_scene, 1);
    } else {
      render_prepare_scene();
      parallel_render_frame(&g_scene, 0);
    }
    hud_draw_frame();

    /* Track real wall-clock FPS via 60 Hz VGA frame counter */
    fps_frames++;
    if ((int)(now_vf - fps_vf) >= 30) {
      int elapsed = (int)(now_vf - fps_vf);
      g_fps = (fps_frames * 60) / (elapsed > 0 ? elapsed : 1);
      if (g_fps > 60) g_fps = 60;
      fps_frames = 0;
      fps_vf = now_vf;
    }
  }

  hud_hide_all_sprites();
  audio_stop();
  parallel_shutdown();
  if (g_raw_kbd) set_keyboard_raw(0);
  write(STDOUT, "\x1b[?25h", 6);
  return 0;
}
