#include "../crt/sys.h"
#include "../crt/print.h"
#include "../crt/string.h"
#include "../crt/unistd.h"
#include "../crt/mouse.h"
#include "../crt/ps2.h"
#include "../crt/terminal.h"
#include "game.h"
#include "plat.h"

/*
 * GEODE's main loop: input, game ticks at 60 Hz, one rendered frame per
 * pass, and the screens around the game (title, pause, settings).
 * `geode selftest` and `geode bench` run the renderer checks instead of the
 * game.
 *
 * Keys: the emulator closes its window on ESC, so no screen uses it. P
 * pauses and resumes, and BACKSPACE goes back from any menu.
 */

#define STATE_TITLE 0
#define STATE_PLAY 1
#define STATE_PAUSE 2
#define STATE_PICK 3                /* choosing a block for the hotbar */
#define STATE_SETTINGS 4            /* the settings screen, over the title or the pause screen */
static int state;
static int running = 1;

/* Time of day advances DAY_LENGTH units a day. At 60 ticks a second that is
 * 20 / (3 * minutes) units a tick for a day of `minutes` minutes: these are
 * that fraction for each value of the day-length setting. */
static unsigned char day_step_num[4] = {4, 2, 1, 1};
static unsigned char day_step_den[4] = {3, 3, 3, 6};
/* The shade tables are rebuilt for the current time, a few rows a frame,
 * whenever it has moved this many units since the last rebuild began. */
#define LIGHT_STEP 30
#define START_TIME 1500             /* 7:30 in the morning */

static struct Player player;
static struct Target target;
static unsigned world_seed;
static int time_of_day = START_TIME;
static int time_frac;
static int lit_time;                /* the time the last shade-table pass began at */
static int lighting;                /* a shade-table pass is under way */
static unsigned frame_count;

/* ---- Blocks the player can build with ---- */
/* Water is not among them: the aim passes through it, so a block of water,
 * once put down, could never be picked up again. */
#define PALETTE_COUNT 41
static unsigned char palette[PALETTE_COUNT] = {
  BLOCK_GRASS, BLOCK_DIRT, BLOCK_STONE, BLOCK_COBBLE, BLOCK_PLANKS, BLOCK_LOG,
  BLOCK_GLASS, BLOCK_BRICK, BLOCK_STONE_BRICK, BLOCK_MOSSY_STONE, BLOCK_SAND,
  BLOCK_SANDSTONE, BLOCK_GRAVEL, BLOCK_CLAY, BLOCK_SNOW, BLOCK_ICE, BLOCK_LEAVES,
  BLOCK_PINE_LEAVES, BLOCK_CACTUS, BLOCK_BOOKSHELF, BLOCK_CRATE, BLOCK_LANTERN,
  BLOCK_BLAST, BLOCK_SWITCH, BLOCK_WIRE, BLOCK_LAMP, BLOCK_INVERTER,
  BLOCK_OBSIDIAN, BLOCK_DIOPTASE, BLOCK_COAL_ORE, BLOCK_IRON_ORE,
  BLOCK_GOLD_ORE, BLOCK_WOOL, BLOCK_WOOL + 1, BLOCK_WOOL + 2,
  BLOCK_WOOL + 3, BLOCK_WOOL + 4, BLOCK_WOOL + 5, BLOCK_WOOL + 6, BLOCK_WOOL + 7,
  BLOCK_WOOL + 8
};
static char* palette_name[PALETTE_COUNT] = {
  "Grass", "Dirt", "Stone", "Cobblestone", "Planks", "Log",
  "Glass", "Brick", "Stone brick", "Mossy stone", "Sand",
  "Sandstone", "Gravel", "Clay", "Snow", "Ice", "Leaves",
  "Pine needles", "Cactus", "Bookshelf", "Crate", "Lantern",
  "Blast charge", "Switch", "Wire", "Lamp", "Inverter",
  "Obsidian", "Dioptase", "Coal ore", "Iron ore",
  "Gold ore", "White wool", "Red wool", "Orange wool",
  "Yellow wool", "Green wool", "Cyan wool", "Blue wool", "Purple wool",
  "Black wool"
};

static unsigned char hotbar[HOTBAR_SLOTS] = {
  BLOCK_GRASS, BLOCK_STONE, BLOCK_PLANKS, BLOCK_GLASS, BLOCK_LANTERN,
  BLOCK_SWITCH, BLOCK_WIRE, BLOCK_LAMP, BLOCK_BLAST
};
static int selected;

/* Index of a block type in the palette (0 if it is not there). */
static int palette_index(int type){
  for (int i = 0; i < PALETTE_COUNT; ++i){
    if (palette[i] == type) return i;
  }
  return 0;
}

/* ---- What the interface shows ----
 * The layouts are in hud.c; this is the state they are drawn from. */
static struct UiList view_ui;       /* the display list for the view, rebuilt every frame */
static char* toast_text;            /* a line across the top of the view */
static int toast_color;
static int toast_ticks;             /* ticks it stays */
static int name_ticks;              /* ticks the selected block's name stays over the hotbar */
static int fps_shown;               /* frames drawn in the last second */

/* Show a line across the top of the view for four seconds. `text` is kept,
 * not copied: pass a literal. */
static void message(char* text, int color){
  toast_text = text;
  toast_color = color;
  toast_ticks = 240;
}

/* Show the name of the block in the selected slot over the hotbar, briefly. */
static void show_block_name(void){
  name_ticks = 100;
}

/* Make hotbar slot `slot` the one the player builds with. */
static void select_slot(int slot){
  selected = slot;
  show_block_name();
  audio_event(SND_SELECT);
}

/* Change the block in the selected slot to the next or previous one. */
static void cycle_block(int step){
  int index = (palette_index(hotbar[selected]) + step + PALETTE_COUNT) % PALETTE_COUNT;
  hotbar[selected] = palette[index];
  show_block_name();
  audio_event(SND_SELECT);
}

/* ---- World lifecycle ---- */

/* The sky behind the loading screen: dusk, looking up, the horizon low. */
#define LOADING_SKY_TIME 12500
#define LOADING_PITCH 322

#define TIP_COUNT 7
static char* tips[TIP_COUNT] = {
  "Tip: the gem on the view marks the nearest geode.",
  "Tip: right click a switch to flip it.",
  "Tip: an inverter is on unless the block under it has power.",
  "Tip: a powered wire lights the fuse of a blast charge.",
  "Tip: press F to fly, and T to skip an hour.",
  "Tip: the mouse turns faster or slower in Settings.",
  "Tip: look down past the view's stop to aim at your feet."
};
static char* loading_tip;
static int loading_shown;           /* the percentage the loading screen last drew */

/* What is being made when the island is `percent` done (gen_world reports
 * the start of each of its passes; build_world the rest). */
static char* loading_stage(int percent){
  if (percent < 30) return "Shaping the land";
  if (percent < 45) return "Laying down rock and soil";
  if (percent < 60) return "Carving caves";
  if (percent < 70) return "Seeding ore and geodes";
  if (percent < 80) return "Growing forests";
  if (percent < 88) return "Surveying the island";
  if (percent < 100) return "Lighting the world";
  return "Waking the render workers";
}

/* Draw the loading screen at `percent`. There are no render workers while an
 * island is built, so this process puts it on the screen itself. */
static void loading_progress(int percent){
  audio_alive();
  if (percent == loading_shown) return;
  loading_shown = percent;
  ui_begin(&view_ui, get_vga_frame_counter());
  hud_loading(percent, loading_stage(percent), loading_tip);
  parallel_show(&view_ui);
}

/* Whether the player can start on top of column (x, z): open ground above
 * the sea, not a treetop. */
static int can_spawn(int x, int z){
  unsigned rec = g_cmap[CELL(x, z)];
  int type = COL_TYPE(rec);
  if (COL_TOP(rec) < 22 || COL_GAP(rec) != 0) return 0;
  return type == BLOCK_GRASS || type == BLOCK_SAND || type == BLOCK_SNOWY_GRASS ||
         type == BLOCK_STONE || type == BLOCK_DIRT || type == BLOCK_SNOW;
}

/* Whether (x, z) is the middle of a clearing: open ground for two columns
 * every way, level to within a block. */
static int is_clearing(int x, int z){
  if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_W - 2 || !can_spawn(x, z)) return 0;
  int top = COL_TOP(g_cmap[CELL(x, z)]);
  for (int dz = -2; dz <= 2; ++dz){
    for (int dx = -2; dx <= 2; ++dx){
      if (!can_spawn(x + dx, z + dz)) return 0;
      int step = COL_TOP(g_cmap[CELL(x + dx, z + dz)]) - top;
      if (step < -1 || step > 1) return 0;
    }
  }
  return 1;
}

/* Put the player in the clearing nearest the middle of the island, or
 * failing that on the nearest open ground. */
static void spawn_player(void){
  int center = WORLD_W / 2;
  player.yaw = 0;
  player.pitch = 0;
  player.flying = 0;
  for (int pass = 0; pass < 2; ++pass){
    for (int radius = 0; radius < 60; ++radius){
      for (int dz = -radius; dz <= radius; ++dz){
        for (int dx = -radius; dx <= radius; ++dx){
          int edge = dx == radius || dx == -radius || dz == radius || dz == -radius;
          if (!edge) continue;
          int x = center + dx;
          int z = center + dz;
          if (pass == 0 ? is_clearing(x, z) : can_spawn(x, z)){
            player_spawn(&player, x, z);
            return;
          }
        }
      }
    }
  }
  player_spawn(&player, center, center);
}

/* Stand a lamp on a switch two blocks from where the player starts: a mark
 * to find the way back to at night, and a first circuit to try. */
static void place_beacon(void){
  /* The player starts facing +x. The first places tried are ahead and to
   * one side: in view from the first frame, and not in the middle of it,
   * where a lamp two blocks away hid the island behind it. */
  static signed char step_x[6] = {3, 2, 2, 0, -2, 0};
  static signed char step_z[6] = {1, 1, -1, 2, 0, -2};
  int px = player.x >> FIX_SHIFT;
  int pz = player.z >> FIX_SHIFT;
  for (int i = 0; i < 6; ++i){
    int x = px + step_x[i];
    int z = pz + step_z[i];
    if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_W - 1 || !can_spawn(x, z)) continue;
    int top = COL_TOP(g_cmap[CELL(x, z)]);
    edit_set(x, top, z, BLOCK_SWITCH);
    edit_set(x, top + 1, z, BLOCK_LAMP);
    edit_relight(x - LIGHT_MAX, z - LIGHT_MAX, x + LIGHT_MAX, z + LIGHT_MAX);
    return;
  }
}

/* Build the island of `seed` and start rendering it. With `saved` not NULL
 * the island is the saved game's: the changes save_read left are applied
 * and the player put back where the save says. */
static void build_world(unsigned seed, struct SaveState* saved){
  parallel_stop();
  tables_set_time(LOADING_SKY_TIME);
  tables_set_sky(tables_build_view(0, LOADING_PITCH));
  hud_bar_blank();
  loading_tip = tips[(seed + get_vga_frame_counter()) % TIP_COUNT];
  loading_shown = -1;
  loading_progress(0);
  world_seed = seed;
  events_reset();
  circuit_reset();
  gen_world(seed, loading_progress);
  if (saved != NULL){
    /* Only now: until the island in play was given up, its changes were
     * still its own (save_read leaves them alone). */
    save_load_changes();
    save_apply();
    circuit_scan();
  } else {
    save_reset();
  }
  world_rebuild_all();
  loading_progress(88);
  light_init_world();
  loading_progress(100);
  if (saved != NULL){
    player = saved->player;
    time_of_day = saved->time_of_day;
    selected = saved->selected;
    /* Through the palette: a damaged save, or one from a build with other
     * blocks to offer, must not put something unbuildable in the hotbar. */
    for (int i = 0; i < HOTBAR_SLOTS; ++i) hotbar[i] = palette[palette_index(saved->hotbar[i])];
    for (int i = 0; i < GEODE_TOTAL; ++i) g_geode_found[i] = saved->found[i];
    save_mark_clean();
  } else {
    spawn_player();
    place_beacon();
    /* The beacon is part of a new island, not a change to save. */
    save_mark_clean();
    time_of_day = START_TIME;
    for (int i = 0; i < GEODE_TOTAL; ++i) g_geode_found[i] = 0;
  }
  tables_set_time(time_of_day);
  lit_time = time_of_day;
  lighting = 0;
  audio_alive();
  parallel_start();
  audio_alive();
}

/* ---- Screens ---- */

/* Input state that changing screens resets; the rest of the input is
 * further down. key_down[code] is 1 while that key is held. A held dig or
 * build button acts again every ACTION_REPEAT_TICKS ticks: dig_wait and
 * place_wait count down to the next time. */
static unsigned char key_down[256];
#define ACTION_REPEAT_TICKS 14
static int dig_wait;
static int place_wait;
static int entered_play;            /* play was entered since poll_input last finished */

static int title_choice;            /* TITLE_*: where the title menu's cursor is */
static int title_has_save;          /* a save file exists */
static char* title_note;            /* a line under the menu, or NULL */
static int title_asked = -1;        /* the choice waiting to be confirmed, or -1 */
static int pause_choice;            /* PAUSE_* */
static char* pause_note;
static int pause_note_color;
static int pick_cursor;             /* the palette entry the block picker's cursor is on */
static int hinted;                  /* the first-time hint has been shown */
static int settings_choice;         /* the settings row the cursor is on; SET_COUNT is "Back" */
static int settings_from;           /* the state the settings screen was opened from */
static char* settings_note;         /* a line in place of the row's hint (the file could not be written) */
/* The screen on the display is as it should be. Nothing moves while the game
 * is stopped (frozen() below), so the main loop then stops rendering until a
 * key changes something. */
static int still_shown;

/* Whether the title screen's flight over the island is what the view shows. */
static int on_title(void){
  return state == STATE_TITLE || (state == STATE_SETTINGS && settings_from == STATE_TITLE);
}

/* Whether the game is stopped on a still picture: paused, picking a block,
 * or in the settings opened from the pause menu. */
static int frozen(void){
  return state == STATE_PAUSE || state == STATE_PICK || (state == STATE_SETTINGS && settings_from == STATE_PAUSE);
}

/* Write the save file and say on the pause screen whether it worked. The
 * workers are idle while the game process is blocked in the file system. */
static void save_game(void){
  struct SaveState s;
  s.seed = world_seed;
  s.time_of_day = time_of_day;
  s.player = player;
  s.selected = selected;
  for (int i = 0; i < HOTBAR_SLOTS; ++i) s.hotbar[i] = hotbar[i];
  for (int i = 0; i < GEODE_TOTAL; ++i) s.found[i] = g_geode_found[i];
  parallel_finish();
  if (save_write(&s) != 0){
    pause_note = "Could not write geode.sav.";
    pause_note_color = UI_RED;
  } else if (save_incomplete()){
    pause_note = "Saved, but not all changes.";
    pause_note_color = UI_GOLD;
  } else {
    pause_note = "Game saved.";
    pause_note_color = UI_GREEN;
  }
}

/* Show the title screen. */
static void enter_title(void){
  state = STATE_TITLE;
  title_choice = TITLE_EXPLORE;
  title_has_save = save_exists();
  title_note = NULL;
  title_asked = -1;
}

/* Switch to the game itself, from the title or from a pause. What the keys
 * and the mouse did on the way in belongs to the screen being left: SPACE
 * chose the menu's row and must not also be a jump, and the mouse may have
 * moved and clicked through all the seconds an island took to load
 * (poll_input drops that when it sees `entered_play`). A button still held
 * waits a repeat before it digs or builds. */
static void enter_play(void){
  state = STATE_PLAY;
  entered_play = 1;
  key_down[' '] = 0;
  dig_wait = ACTION_REPEAT_TICKS;
  place_wait = ACTION_REPEAT_TICKS;
}

/* Stop the game and show the pause menu and the controls. The world keeps
 * being drawn behind them. */
static void enter_pause(void){
  state = STATE_PAUSE;
  pause_choice = PAUSE_RESUME;
  pause_note = NULL;
  still_shown = 0;
}

/* Stop the game and show every block, to choose one for the selected slot. */
static void enter_picker(void){
  state = STATE_PICK;
  pick_cursor = palette_index(hotbar[selected]);
  still_shown = 0;
}

/* Show the settings over the screen they were asked for from. */
static void enter_settings(void){
  settings_from = state;
  state = STATE_SETTINGS;
  settings_choice = 0;
  settings_note = NULL;
  still_shown = 0;
}

/* Put the settings that other modules hold copies of into effect. */
static void apply_settings(void){
  audio_volume(setting(SET_MUSIC), setting(SET_SOUND));
}

/* Leave the settings for the screen they were opened from, writing the file
 * if anything changed. If it cannot be written the settings still hold for
 * this run, and the screen stays up once to say so. */
static void leave_settings(void){
  if (settings_changed() && settings_note == NULL){
    parallel_finish();
    if (settings_save() != 0){
      settings_note = "Could not write geode.cfg: kept for this run only.";
      still_shown = 0;
      return;
    }
  }
  state = settings_from;
  still_shown = 0;
}

/* ---- Input ----
 * The terminal forwards raw two-byte key records (root/crt/terminal.h), a
 * press and a release for every key, so movement follows the keys held
 * (key_down, declared with the screens above). */
static int pending_code = -1;
static int mouse_dx;
static int mouse_dy;
static int mouse_buttons;
static int mouse_wheel;
/* Dig and build presses since act() last ran. A click or key tap can begin
 * and end between two frames, so the state of the button when the frame
 * comes round is not enough. */
static int dig_pressed;
static int place_pressed;
/* Looking around is worked out in eighths of an angle unit; these carry
 * what is left over from one frame to the next. */
static int yaw_frac;
static int pitch_frac;

/* A seed for a new island, 1..99999 so it can be read off the title screen.
 * It mixes the display's frame counter with the frames this run has drawn:
 * how long the player took to choose is the only randomness there is. */
static unsigned random_seed(void){
  unsigned mix = get_vga_frame_counter() * 2654435761u + frame_count * 40503u;
  return ((mix >> 12) % 99999u) + 1;
}

/* Whether to go ahead with a title choice that throws unsaved changes away.
 * The first time it asks, under the menu; choosing the same thing again is
 * the answer. */
static int title_confirmed(int item){
  if (!save_unsaved() || title_asked == item) return 1;
  title_asked = item;
  title_note = "Unsaved changes will be lost. Press ENTER again.";
  return 0;
}

/* Carry out a choice from the title menu. */
static void title_choose(int item){
  title_choice = item;
  if (item == TITLE_EXPLORE){
    enter_play();
    if (!hinted) message("P pauses and lists the controls. E picks blocks.", UI_TEXT);
    hinted = 1;
  } else if (item == TITLE_SETTINGS){
    enter_settings();
  } else if (item == TITLE_NEW){
    if (title_confirmed(item)){
      build_world(random_seed(), NULL);
      enter_title();
    }
  } else if (item == TITLE_LOAD){
    struct SaveState saved;
    if (!title_has_save || !title_confirmed(item)) return;
    if (save_read(&saved) == 0){
      build_world(saved.seed, &saved);
      enter_play();
      if (save_incomplete()) message("The save was damaged: some changes are missing.", UI_RED);
      else message("Welcome back.", UI_GREEN);
    } else {
      title_note = "geode.sav could not be read.";
    }
  } else if (title_confirmed(item)){
    running = 0;
  }
}

/* Carry out a choice from the pause menu. */
static void pause_choose(int item){
  if (item == PAUSE_RESUME) enter_play();
  else if (item == PAUSE_SAVE) save_game();
  else if (item == PAUSE_SETTINGS) enter_settings();
  else enter_title();
}

/* A key went down on the settings screen: `step` is -1 or 1 for up or down,
 * `turn` likewise for left or right. */
static void settings_key(int key, int step, int turn, int choose){
  still_shown = 0;
  if (key == KEY_BACKSPACE || key == 'p' || (choose && settings_choice == SET_COUNT)){
    leave_settings();
    return;
  }
  if (step != 0){
    settings_choice = (settings_choice + step + SET_COUNT + 1) % (SET_COUNT + 1);
    settings_note = NULL;
    audio_event(SND_SELECT);
    return;
  }
  if (settings_choice == SET_COUNT) return;
  /* ENTER moves a value on like the right arrow does. */
  if (choose) turn = 1;
  if (turn != 0 && settings_step(settings_choice, turn)){
    settings_note = NULL;
    apply_settings();
    audio_event(SND_SELECT);
  }
}

/* A key went down. */
static void handle_key(int key){
  /* The menus answer to the arrow keys or W A S D, and ENTER or SPACE. */
  int step = key == KEY_UP || key == 'w' ? -1 : (key == KEY_DOWN || key == 's' ? 1 : 0);
  int turn = key == KEY_LEFT || key == 'a' ? -1 : (key == KEY_RIGHT || key == 'd' ? 1 : 0);
  int choose = key == KEY_ENTER || key == ' ';
  if (state == STATE_SETTINGS){
    settings_key(key, step, turn, choose);
    return;
  }
  if (state == STATE_TITLE){
    if (step != 0){
      do {
        title_choice = (title_choice + step + TITLE_ITEMS) % TITLE_ITEMS;
      } while (title_choice == TITLE_LOAD && !title_has_save);
      title_note = NULL;
      title_asked = -1;
      audio_event(SND_SELECT);
    } else if (choose){
      title_choose(title_choice);
    }
    return;
  }
  if (state == STATE_PICK){
    /* The cursor moves over a grid; the columns wrap, and so do the rows. */
    int col = pick_cursor % PICK_COLS;
    int row = pick_cursor / PICK_COLS;
    still_shown = 0;
    if (choose){
      hotbar[selected] = palette[pick_cursor];
      show_block_name();
      audio_event(SND_PLACE);
      enter_play();
      return;
    }
    if (key == KEY_BACKSPACE || key == 'e' || key == 'p'){
      enter_play();
      return;
    }
    if (key >= '1' && key <= '9'){
      selected = key - '1';
      pick_cursor = palette_index(hotbar[selected]);
      audio_event(SND_SELECT);
      return;
    }
    if (turn != 0) col = (col + turn + PICK_COLS) % PICK_COLS;
    else if (step != 0) row = (row + step + PICK_ROWS) % PICK_ROWS;
    else return;
    pick_cursor = row * PICK_COLS + col;
    if (pick_cursor >= PALETTE_COUNT) pick_cursor = PALETTE_COUNT - 1;
    audio_event(SND_SELECT);
    return;
  }
  if (state == STATE_PAUSE){
    still_shown = 0;
    if (step != 0){
      pause_choice = (pause_choice + step + PAUSE_ITEMS) % PAUSE_ITEMS;
      pause_note = NULL;
      audio_event(SND_SELECT);
    } else if (choose){
      pause_choose(pause_choice);
    } else if (key == 'p' || key == KEY_BACKSPACE){
      enter_play();
    }
    return;
  }
  if (key == 'z') dig_pressed = 1;
  if (key == 'x') place_pressed = 1;
  if (key >= '1' && key <= '9'){
    select_slot(key - '1');
  } else if (key == '['){
    cycle_block(-1);
  } else if (key == ']'){
    cycle_block(1);
  } else if (key == 'e'){
    enter_picker();
  } else if (key == 'f'){
    player.flying = !player.flying;
  } else if (key == 't'){
    time_of_day = (time_of_day + DAY_LENGTH / 24) % DAY_LENGTH;
    /* An hour is too far for the light to follow a few shade rows a frame
     * (render_frame): for a second the ground would be lit half by the old
     * hour and half by the new. Rebuild it whole, with the workers idle. */
    parallel_finish();
    tables_set_time(time_of_day);
    lit_time = time_of_day;
    lighting = 0;
  } else if (key == 'p' || key == KEY_BACKSPACE){
    enter_pause();
  }
}

/* Take in what the keyboard and the mouse did since the last frame: key
 * state and presses (handle_key), mouse motion, wheel, and buttons. */
static void poll_input(void){
  unsigned char buf[32];
  int avail = fd_bytes_available(STDIN);
  while (avail > 0){
    int n = read(STDIN, buf, avail < 32 ? avail : 32);
    if (n <= 0) break;
    avail -= n;
    for (int i = 0; i < n; ++i){
      if (pending_code < 0){
        pending_code = buf[i];
        continue;
      }
      int code = pending_code;
      pending_code = -1;
      if (buf[i] == TERMINAL_RAW_RELEASE){
        key_down[code] = 0;
      } else if (!key_down[code]){
        key_down[code] = 1;
        handle_key(code);
      }
    }
  }
  int event;
  while ((event = getmouse()) != 0){
    mouse_dx += MOUSE_DX(event);
    mouse_dy += MOUSE_DY(event);
    mouse_wheel += MOUSE_WHEEL(event);
    int buttons = MOUSE_BUTTONS(event);
    int went_down = buttons & ~mouse_buttons;
    if (went_down & MOUSE_BUTTON_LEFT) dig_pressed = 1;
    if (went_down & MOUSE_BUTTON_RIGHT) place_pressed = 1;
    mouse_buttons = buttons;
  }
  if (state != STATE_PLAY || entered_play){
    mouse_dx = 0;
    mouse_dy = 0;
    mouse_wheel = 0;
    dig_pressed = 0;
    place_pressed = 0;
  }
  entered_play = 0;
}

/* Turn the mouse motion since the last frame, and the arrow keys held over
 * `ticks` ticks, into yaw and pitch, as fast as the settings say. The pitch
 * is the player's aim, which goes further up and down than the view tilts
 * (game.h, AIM_MAX). */
static void look(int ticks){
  int per_pixel = settings_turn_eighths();
  /* At level 5 the arrow keys turn 36 angle units a tick: half a turn a
   * second. Up and down there is less far to go, so a third of that. */
  int per_tick = (58 * setting(SET_KEY_LOOK)) * ticks;
  int turn = mouse_dx * per_pixel + yaw_frac;
  int tilt = -mouse_dy * per_pixel * (setting(SET_INVERT) ? -1 : 1) + pitch_frac;
  mouse_dx = 0;
  mouse_dy = 0;
  if (key_down[KEY_LEFT]) turn -= per_tick;
  if (key_down[KEY_RIGHT]) turn += per_tick;
  if (key_down[KEY_UP]) tilt += per_tick / 3;
  if (key_down[KEY_DOWN]) tilt -= per_tick / 3;
  /* The shifts round down for motion either way, so the fractions carried
   * are never negative. */
  player.yaw = (player.yaw + (turn >> 3)) & ANGLE_MASK;
  yaw_frac = turn & 7;
  player.pitch += tilt >> 3;
  pitch_frac = tilt & 7;
  if (player.pitch > AIM_MAX) player.pitch = AIM_MAX;
  if (player.pitch < -AIM_MAX) player.pitch = -AIM_MAX;
}

/* ---- Digging and building ---- */

/* Dig, build, or use the block the player aims at, as the buttons ask. */
static void act(int ticks){
  int dig = dig_pressed || (mouse_buttons & MOUSE_BUTTON_LEFT) != 0 || key_down['z'];
  int place = place_pressed || (mouse_buttons & MOUSE_BUTTON_RIGHT) != 0 || key_down['x'];
  int place_fresh = place_pressed;
  /* A fresh press acts at once; a held button repeats. */
  dig_wait = dig && !dig_pressed ? dig_wait - ticks : 0;
  place_wait = place && !place_pressed ? place_wait - ticks : 0;
  dig_pressed = 0;
  place_pressed = 0;
  if (mouse_wheel != 0){
    select_slot((selected + (mouse_wheel > 0 ? 1 : HOTBAR_SLOTS - 1)) % HOTBAR_SLOTS);
    mouse_wheel = 0;
  }
  if (!target.hit) return;
  int aimed = world_get(target.x, target.y, target.z);
  /* A switch or a blast charge is used by the build button, not built on,
   * unless SHIFT is held: that is how a lamp is stood on a switch. */
  int used = (aimed == BLOCK_BLAST || aimed == BLOCK_SWITCH || aimed == BLOCK_SWITCH_ON) &&
             !key_down[KEY_LEFT_SHIFT] && !key_down[KEY_RIGHT_SHIFT];
  /* The waits are added to, not set, so that what a slow frame overshot
   * comes off the next wait and a held button keeps its pace at any frame
   * rate; unless the button was held on nothing for longer than one wait,
   * when there is no pace to keep. */
  if (dig && dig_wait <= 0){
    dig_wait += ACTION_REPEAT_TICKS;
    if (dig_wait <= 0) dig_wait = ACTION_REPEAT_TICKS;
    if (aimed != BLOCK_BEDROCK){
      edit_block(target.x, target.y, target.z, world_hole(target.x, target.y, target.z));
      audio_event(SND_DIG);
      save_touch();
    }
  } else if (used){
    /* Once for each press. A button held on it does nothing more, and does
     * not go on to build against it. */
    if (place_fresh){
      if (aimed == BLOCK_BLAST){
        blast_ignite(target.x, target.y, target.z);
        audio_event(SND_FUSE);
      } else {
        circuit_toggle(target.x, target.y, target.z);
        audio_event(SND_SELECT);
      }
      save_touch();
    }
    place_wait = ACTION_REPEAT_TICKS * 2;
  } else if (place && place_wait <= 0){
    place_wait += ACTION_REPEAT_TICKS;
    if (place_wait <= 0) place_wait = ACTION_REPEAT_TICKS;
    if (target.place_y < WORLD_TOP_MAX - 1 &&
        !player_overlaps(&player, target.place_x, target.place_y, target.place_z)){
      edit_block(target.place_x, target.place_y, target.place_z, hotbar[selected]);
      audio_event(SND_PLACE);
      save_touch();
    }
  }
}

/* ---- The interface ---- */

/* The marker never sits closer than this to the view's sides, and stays
 * between these rows: clear of the geode count above and of the block name
 * and the hotbar below. */
#define WAY_MARGIN 10
#define WAY_TOP 24
#define WAY_BOTTOM 176
/* Standing within this many blocks of a geode's column counts as over it:
 * the marker then says how far down it is. */
#define WAY_OVER 3

/* Work out the view's marker for the nearest geode not yet found: where its
 * center falls on the view of `cam`, or the edge to turn toward when it is
 * out of view. */
static void find_waypoint(struct Camera* cam, struct HudPlay* h){
  int distance = 0;
  int target = geodes_nearest(&player, &distance);
  h->waypoint = WAY_NONE;
  if (target < 0 || !setting(SET_MARKER)) return;
  int dx = (g_geode_x[target] << FIX_SHIFT) + FIX_HALF - cam->x;
  int dy = (g_geode_y[target] << FIX_SHIFT) + FIX_HALF - cam->y;
  int dz = (g_geode_z[target] << FIX_SHIFT) + FIX_HALF - cam->z;
  h->way_distance = distance;
  h->way_over = distance <= WAY_OVER;
  h->way_below = -(dy >> FIX_SHIFT);
  if (h->way_over){
    /* Straight down (or up): nothing to turn toward. */
    h->waypoint = dy <= 0 ? WAY_DOWN : WAY_UP;
    h->way_x = VIEW_W / 2;
    h->way_y = dy <= 0 ? WAY_BOTTOM : WAY_TOP;
    return;
  }
  int col;
  int row;
  if (!camera_project(cam, dx, dy, dz, &col, &row)){
    /* Behind the player, or far out to one side: turn toward its side. */
    int sin_yaw = g_sin[cam->yaw & ANGLE_MASK] << SIN_TO_FIX;
    int cos_yaw = g_sin[(cam->yaw + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX;
    int side = fx_mul(dz, cos_yaw) - fx_mul(dx, sin_yaw);
    h->waypoint = side < 0 ? WAY_LEFT : WAY_RIGHT;
    h->way_x = side < 0 ? WAY_MARGIN : VIEW_W - WAY_MARGIN;
    h->way_y = VIEW_H / 2;
    return;
  }
  h->waypoint = WAY_HERE;
  if (col < WAY_MARGIN){
    h->waypoint = WAY_LEFT;
    col = WAY_MARGIN;
  } else if (col > VIEW_W - WAY_MARGIN){
    h->waypoint = WAY_RIGHT;
    col = VIEW_W - WAY_MARGIN;
  }
  if (row < WAY_TOP){
    if (h->waypoint == WAY_HERE) h->waypoint = WAY_UP;
    row = WAY_TOP;
  } else if (row > WAY_BOTTOM){
    if (h->waypoint == WAY_HERE) h->waypoint = WAY_DOWN;
    row = WAY_BOTTOM;
  }
  h->way_x = col;
  h->way_y = row;
}

/* Build this frame's display list for the view of `cam`, and bring the bar
 * under the view up to date. */
static void build_interface(struct Camera* cam){
  ui_begin(&view_ui, get_vga_frame_counter());
  if (state == STATE_TITLE){
    struct HudTitle title;
    title.selected = title_choice;
    title.has_save = title_has_save;
    title.seed = world_seed;
    title.note = title_note;
    hud_title(&title);
    hud_bar_menu(BAR_KEYS_TITLE, setting(SET_FPS) ? fps_shown : -1);
    return;
  }
  if (state == STATE_PAUSE){
    struct HudPause pause;
    pause.selected = pause_choice;
    pause.note = pause_note;
    pause.note_color = pause_note_color;
    hud_pause(&pause);
    /* No frames are drawn while paused, so there is no rate to show. */
    hud_bar_menu(BAR_KEYS_PAUSE, -1);
    return;
  }
  if (state == STATE_SETTINGS){
    struct HudSettings set;
    set.selected = settings_choice;
    set.count = SET_COUNT + 1;
    for (int i = 0; i < SET_COUNT; ++i) settings_row(i, &set.row[i]);
    set.row[SET_COUNT].label = "Back";
    set.row[SET_COUNT].kind = SETTING_ACTION;
    set.hint = settings_choice < SET_COUNT ? settings_hint(settings_choice) : NULL;
    set.hint_color = UI_GREY;
    if (settings_note != NULL){
      set.hint = settings_note;
      set.hint_color = UI_RED;
    }
    hud_settings(&set);
    hud_bar_menu(BAR_KEYS_SETTINGS, on_title() && setting(SET_FPS) ? fps_shown : -1);
    return;
  }
  if (state == STATE_PICK){
    struct HudPicker picker;
    picker.blocks = palette;
    picker.count = PALETTE_COUNT;
    picker.cursor = pick_cursor;
    picker.name = palette_name[pick_cursor];
    picker.slot = selected;
    hud_picker(&picker);
  } else {
    struct HudPlay play;
    for (int i = 0; i < GEODE_TOTAL; ++i) play.found[i] = g_geode_found[i];
    find_waypoint(cam, &play);
    play.toast = toast_ticks > 0 ? toast_text : NULL;
    play.toast_color = toast_color;
    play.block_name = name_ticks > 0 ? palette_name[palette_index(hotbar[selected])] : NULL;
    /* What a right click would do, when it would not build. */
    int aimed = target.hit ? world_get(target.x, target.y, target.z) : BLOCK_AIR;
    play.prompt = NULL;
    if (aimed == BLOCK_SWITCH || aimed == BLOCK_SWITCH_ON){
      play.prompt = "Right click: flip the switch";
    } else if (aimed == BLOCK_BLAST){
      /* The charge looks the same lit as unlit: say that the click took. */
      play.prompt = blast_burning(target.x, target.y, target.z) ? "The fuse is burning" : "Right click: light the fuse";
    }
    play.underwater = world_get(cam->x >> FIX_SHIFT, cam->y >> FIX_SHIFT, cam->z >> FIX_SHIFT) == BLOCK_WATER;
    /* From the player, not from `cam`: a blast shakes the camera, and the
     * crosshair keeps still. */
    play.aim_row = player_aim_row(&player);
    hud_play(&play);
  }
  struct BarPlay bar;
  for (int i = 0; i < HOTBAR_SLOTS; ++i) bar.hotbar[i] = hotbar[i];
  bar.selected = selected;
  /* Time of day as a 24-hour clock: unit 0 is 06:00. */
  bar.minutes = ((time_of_day * 1440) / DAY_LENGTH + 360) % 1440;
  bar.x = player.x >> FIX_SHIFT;
  bar.y = player.y >> FIX_SHIFT;
  bar.z = player.z >> FIX_SHIFT;
  bar.fps = fps_shown;
  bar.flying = player.flying;
  bar.show_position = setting(SET_COORDS);
  bar.show_fps = setting(SET_FPS);
  hud_bar_play(&bar);
}

/* ---- Frame ---- */

/* The camera circling the island on the title screen. */
#define TITLE_RADIUS 70             /* blocks from the middle of the island */
#define TITLE_CLEARANCE 13          /* blocks kept above the ground ahead */
#define TITLE_FLOOR 40              /* lowest flying height */
static int title_height = 52 << FIX_SHIFT;
static unsigned title_clock;        /* display frames spent on the title screen */

/* The point of the title orbit at `angle`, as block coordinates. */
static void title_point(int angle, int* x, int* z){
  int center = (WORLD_W / 2) << FIX_SHIFT;
  *x = (center + (g_sin[(angle + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX) * TITLE_RADIUS) >> FIX_SHIFT;
  *z = (center + (g_sin[angle & ANGLE_MASK] << SIN_TO_FIX) * TITLE_RADIUS) >> FIX_SHIFT;
}

/* Where the title screen's camera is now: on its circle around the island,
 * above the ground ahead, looking in toward the middle. */
static void title_camera(struct Camera* cam){
  /* A turn every 85 seconds, whatever the frame rate. */
  int angle = (int)((title_clock * 13) >> 4) & ANGLE_MASK;
  int center = (WORLD_W / 2) << FIX_SHIFT;
  cam->x = center + (g_sin[(angle + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX) * TITLE_RADIUS;
  cam->z = center + (g_sin[angle] << SIN_TO_FIX) * TITLE_RADIUS;
  /* Clear the highest ground between here and a quarter of a minute ahead,
   * rising early enough that a hillside never fills the view. */
  int ground = 0;
  for (int ahead = 0; ahead <= 720; ahead += 90){
    int x;
    int z;
    title_point(angle + ahead, &x, &z);
    int top = COL_TOP(g_cmap[CELL(x, z)]);
    if (top > ground) ground = top;
  }
  int want = (ground + TITLE_CLEARANCE) << FIX_SHIFT;
  if (want < (TITLE_FLOOR << FIX_SHIFT)) want = TITLE_FLOOR << FIX_SHIFT;
  title_height += (want - title_height) >> 5;
  cam->y = title_height;
  /* Look across the island: toward its middle and a little ahead. */
  cam->yaw = (angle + ANGLE_COUNT / 2 + 420) & ANGLE_MASK;
  cam->pitch = -160;
}

static unsigned shake_rng = 99;

/* Work out the camera and start the next frame rendering. Returns once the
 * game process's own share of it is drawn (parallel.c). */
static void render_frame(void){
  struct Camera cam;
  struct FrameInfo info;
  /* Everything down to parallel_finish overlaps the workers' rendering of
   * the frame before: only what they cannot have change under them (the sky
   * gradient, the view in use) waits until they are done. */
  int moved = time_of_day - lit_time;
  if (moved < 0) moved += DAY_LENGTH;
  if (!lighting && moved >= LIGHT_STEP){
    lighting = 1;
    lit_time = time_of_day;
  }
  if (lighting && tables_step_time(lit_time)) lighting = 0;
  if (on_title()){
    title_camera(&cam);
  } else {
    player_camera(&player, &cam);
    int shake = events_shake();
    if (shake > 0){
      shake_rng = shake_rng * 1664525u + 1013904223u;
      cam.yaw = (cam.yaw + (int)((shake_rng >> 20) % (shake * 2 + 1)) - shake) & ANGLE_MASK;
      cam.pitch += ((int)((shake_rng >> 12) % (shake + 1)) - shake / 2) * 4;
      if (cam.pitch > PITCH_MAX) cam.pitch = PITCH_MAX;
      if (cam.pitch < -PITCH_MAX) cam.pitch = -PITCH_MAX;
    }
  }
  struct View* view = tables_build_view(cam.y, cam.pitch);
  build_interface(&cam);
  parallel_finish();
  g_view = view;
  tables_set_sky(view);
  info.time_of_day = time_of_day;
  info.daylight = g_daylight;
  info.anim = (int)get_vga_frame_counter();
  info.target_on = state == STATE_PLAY && target.hit;
  info.target_x = target.x;
  info.target_y = target.y;
  info.target_z = target.z;
  /* With the eye in water the frame is rendered without the water, so that
   * there is a sea bed to look at instead of the inside of a block. */
  info.dry = !on_title() && world_get(cam.x >> FIX_SHIFT, cam.y >> FIX_SHIFT, cam.z >> FIX_SHIFT) == BLOCK_WATER;
  parallel_set_info(&info);
  parallel_set_ui(&view_ui);
  parallel_frame(&cam);
}

static int step_wait;               /* ticks until the next footstep sounds */
static int at_ceiling;              /* the player is as high as flying goes, and has been told */
static int circuit_wait;            /* ticks until the circuits step again */

/* One pass of the game while playing: ticks, actions, events. */
static void play(int ticks){
  struct Controls controls;
  look(ticks);
  controls.forward = (key_down['w'] ? 1 : 0) - (key_down['s'] ? 1 : 0);
  controls.strafe = (key_down['d'] ? 1 : 0) - (key_down['a'] ? 1 : 0);
  controls.jump = key_down[' '];
  controls.sneak = key_down[KEY_LEFT_SHIFT] || key_down[KEY_RIGHT_SHIFT];
  controls.sprint = key_down[KEY_LEFT_CTRL] || key_down[KEY_RIGHT_CTRL];
  int was_in_water = player.in_water;
  for (int t = 0; t < ticks; ++t){
    player_tick(&player, &controls);
    if (events_tick()) audio_event(SND_BLAST);
  }
  if (player.in_water && !was_in_water) audio_event(SND_SPLASH);
  if (player.on_ground && (controls.forward != 0 || controls.strafe != 0)){
    step_wait -= ticks;
    if (step_wait <= 0){
      step_wait = controls.sprint ? 17 : 23;
      audio_event(SND_STEP);
    }
  }
  if (player.y < FLY_CEILING){
    at_ceiling = 0;
  } else if (!at_ceiling){
    at_ceiling = 1;
    message("This is as high as the air goes.", UI_TEXT);
  }
  player_aim(&player, &target);
  act(ticks);
  circuit_wait -= ticks;
  if (circuit_wait <= 0){
    circuit_wait += CIRCUIT_TICKS;
    circuit_tick();
    if (circuit_overflowed()) message("Too many circuit parts: that one stays dead.", UI_RED);
  }
  int found = geodes_visit(&player);
  if (found >= 0){
    save_touch();
    audio_event(SND_CHIME);
    if (geodes_found() == GEODE_TOTAL) message("The island rings: every geode is found.", UI_GOLD);
    else message("A geode! The crystals hum around you.", UI_TEAL);
  }
  int den = day_step_den[setting(SET_DAY)];
  time_frac += ticks * day_step_num[setting(SET_DAY)];
  time_of_day = (time_of_day + time_frac / den) % DAY_LENGTH;
  time_frac = time_frac % den;
}

/* ---- Renderer checks (no game) ---- */

static unsigned test_rng = 12345;
/* The next value of the self-test's viewpoint generator: 24 bits, from a
 * fixed seed so every run tests the same views. */
static unsigned test_next(void){
  test_rng = test_rng * 1664525u + 1013904223u;
  return test_rng >> 8;
}

/* Build three small circuits in the empty air over the island, step them,
 * and check their lamps: the circuit rules as compiled for Dioptase (the
 * host harness tests the same rules more thoroughly). Prints a line per
 * failure and returns how many failed. */
static int selftest_circuits(void){
  int y = 60;
  int failed = 0;
  circuit_reset();
  /* A switch, two wires, a lamp. */
  edit_set(10, y, 10, BLOCK_SWITCH);
  edit_set(11, y, 10, BLOCK_WIRE);
  edit_set(12, y, 10, BLOCK_WIRE);
  edit_set(13, y, 10, BLOCK_LAMP);
  circuit_toggle(10, y, 10);
  circuit_tick();
  if (world_get(13, y, 10) != BLOCK_LAMP_ON){
    puts("selftest: circuit: a lamp wired to a switch that is on stayed dark\n");
    failed += 1;
  }
  /* An inverter over that wire, with a lamp on it: off one step later. */
  edit_set(12, y + 1, 10, BLOCK_INVERTER);
  edit_set(12, y + 2, 10, BLOCK_LAMP);
  circuit_tick();
  circuit_tick();
  if (world_get(12, y + 2, 10) != BLOCK_LAMP){
    puts("selftest: circuit: an inverter over a powered wire still lit its lamp\n");
    failed += 1;
  }
  /* An inverter fed from its own output blinks. */
  edit_set(20, y, 10, BLOCK_WIRE);
  edit_set(20, y + 1, 10, BLOCK_INVERTER);
  edit_set(21, y + 1, 10, BLOCK_WIRE);
  edit_set(21, y, 10, BLOCK_WIRE);
  edit_set(22, y + 1, 10, BLOCK_LAMP);
  circuit_tick();
  circuit_tick();
  int before = world_get(22, y + 1, 10);
  circuit_tick();
  if (world_get(22, y + 1, 10) == before){
    puts("selftest: circuit: a clock's lamp did not change from one step to the next\n");
    failed += 1;
  }
  return failed;
}

/* Stand a player on a block set alone in the empty air over the island,
 * with another alone over its head, and check what its aim picks as
 * compiled for Dioptase (the host harness checks the aim against a ray
 * tracer at thousands of viewpoints). Tilted as far as the view goes, the
 * aim passes both blocks by, which is why it goes further: at its own
 * limits it must rest on them, with the crosshair at the foot and at the
 * head of the view. Then the same downward aim from above the world's top.
 * Prints a line per failure and returns how many failed. */
static int selftest_aim(void){
  struct Player p;
  struct Target t;
  int failed = 0;
  int x = 30;
  int y = 54;
  int z = 10;
  world_set(x, y, z, BLOCK_STONE);
  world_set(x, y + 4, z, BLOCK_STONE);
  p.x = (x << FIX_SHIFT) + FIX_HALF;
  p.y = (y + 1) << FIX_SHIFT;
  p.z = (z << FIX_SHIFT) + FIX_HALF;
  p.yaw = 300;

  p.pitch = -PITCH_MAX;
  player_aim(&p, &t);
  if (t.hit || player_aim_row(&p) != VIEW_H / 2){
    puts("selftest: aim: at the view's lowest tilt it should miss the block underfoot, from the view's middle\n");
    failed += 1;
  }
  p.pitch = -AIM_MAX;
  player_aim(&p, &t);
  if (!t.hit || t.x != x || t.y != y || t.z != z || t.place_x != x || t.place_y != y + 1 || t.place_z != z){
    puts("selftest: aim: at its lowest it did not pick the block underfoot and the space on top of it\n");
    failed += 1;
  }
  if (player_aim_row(&p) != 200){
    int args[1] = {player_aim_row(&p)};
    printf("selftest: aim: at its lowest the crosshair is on row %d, not row 200 at the view's foot\n", args);
    failed += 1;
  }
  p.pitch = PITCH_MAX;
  player_aim(&p, &t);
  if (t.hit || player_aim_row(&p) != VIEW_H / 2){
    puts("selftest: aim: at the view's highest tilt it should miss the block overhead, from the view's middle\n");
    failed += 1;
  }
  p.pitch = AIM_MAX;
  player_aim(&p, &t);
  if (!t.hit || t.x != x || t.y != y + 4 || t.z != z || t.place_x != x || t.place_y != y + 3 || t.place_z != z){
    puts("selftest: aim: at its highest it did not pick the block overhead and the space under it\n");
    failed += 1;
  }
  if (player_aim_row(&p) != 7){
    int args[1] = {player_aim_row(&p)};
    printf("selftest: aim: at its highest the crosshair is on row %d, not row 7 at the view's head\n", args);
    failed += 1;
  }
  /* From above the world's top, where there is only air, down at the
   * highest block there can be: the aim must carry through that air. It
   * used to stop at once when the eye was two blocks above the top. */
  world_set(x, 62, z + 4, BLOCK_STONE);
  p.z = ((z + 4) << FIX_SHIFT) + FIX_HALF;
  p.y = (64 << FIX_SHIFT) + FIX_HALF;
  p.pitch = -AIM_MAX;
  player_aim(&p, &t);
  if (!t.hit || t.x != x || t.y != 62 || t.z != z + 4 || t.place_y != 63){
    puts("selftest: aim: from above the world's top it did not pick the block within reach below it\n");
    failed += 1;
  }
  return failed;
}

/* Fly a player straight up for ten seconds from just under the ceiling and
 * check where it stops. The renderer's tables are only right for an eye up
 * to there (game.h, FLY_CEILING), so nothing may carry the player past it.
 * Prints a line on failure and returns how many failed. */
static int selftest_ceiling(void){
  struct Player p;
  struct Controls up;
  player_spawn(&p, 30, 10);
  p.y = FLY_CEILING - 4 * FIX_ONE;
  p.yaw = 0;
  p.pitch = 0;
  p.flying = 1;
  up.forward = 0;
  up.strafe = 0;
  up.jump = 1;
  up.sneak = 0;
  up.sprint = 0;
  for (int tick = 0; tick < 600; ++tick) player_tick(&p, &up);
  if (p.y == FLY_CEILING && p.vy == 0) return 0;
  int args[2] = {p.y >> FIX_SHIFT, FLY_CEILING >> FIX_SHIFT};
  printf("selftest: flying: held up for ten seconds the player is at height %d, not stopped at the ceiling %d\n", args);
  return 1;
}

/* The self-test's pictures of one view, and its tally. */
static unsigned short* test_fan_asm;
static unsigned short* test_picture_asm;
static unsigned short* test_picture_c;
static int test_bad_views;
static int test_bad_pixels;

/* Render view `index` of the self-test from `cam` with the assembly
 * renderer and with the C one, present it both ways, and compare every
 * pixel: of the fan (every item's rows), and of the finished picture. A view
 * that differs adds to the tally and prints a line (the first 8 do). */
static void selftest_view(int index, struct Camera* cam){
  tables_set_view(cam->y, cam->pitch);
  tables_set_sky(g_view);
  int sky_from;
  int sky_until;
  g_render_c_only = 0;
  render_frame_all(cam);
  render_unfilled(&sky_from, &sky_until);
  render_present(test_picture_asm, 0, VIEW_H, sky_from, sky_until);
  copy_words(test_fan_asm, g_fan, FAN_BYTES / 4);
  g_render_c_only = 1;
  render_frame_all(cam);
  render_present(test_picture_c, 0, VIEW_H, sky_from, VIEW_H);
  g_render_c_only = 0;
  int fan_differ = 0;
  int first_col = -1;
  int first_row = -1;
  for (int k = 0; k < g_view->item_count; ++k){
    struct Item* item = &g_view->item[k];
    for (int col = item->chunk * 8; col < item->chunk * 8 + 8; ++col){
      for (int row = item->row0; row < item->row1; ++row){
        if (test_fan_asm[(col << (FAN_COL_SHIFT - 1)) + row] != *FAN_PIXEL(col, row)){
          if (fan_differ == 0){
            first_col = col;
            first_row = row;
          }
          fan_differ += 1;
        }
      }
    }
  }
  int picture_differ = 0;
  for (int k = 0; k < VIEW_W * VIEW_H; ++k){
    if (test_picture_asm[k] != test_picture_c[k]) picture_differ += 1;
  }
  if (fan_differ == 0 && picture_differ == 0) return;
  test_bad_views += 1;
  test_bad_pixels += fan_differ + picture_differ;
  if (test_bad_views <= 8){
    int args[8] = {index, fan_differ, first_col, first_row, picture_differ, cam->x, cam->y, cam->z};
    printf("view %d: %d fan pixels differ, first at column %d row %d; %d picture pixels differ (cam %x %x %x", args);
    int more[2] = {cam->yaw, cam->pitch};
    printf(" yaw %d pitch %d)\n", more);
  }
}

/* Where the self-test stands slats, and how many. */
#define TEST_SLATS_X 120
#define TEST_SLATS_Z 120
#define TEST_SLATS 6
#define TEST_SLATS_DRY 4            /* of its eight views, how many are also rendered without water */

/* Views of a column with more runs of blocks than a run list holds. That is
 * the one kind of cell the assembly item loop hands to C (gfx.s,
 * gfx_run_general), and nothing the island grows has it, so the test builds
 * one: slats with air between them, two columns of them side by side. Eight
 * views look at them from all round; views `first` onward are theirs.
 * Returns how many cells went that way, which must not be zero. */
static int selftest_slats(int first){
  /* Where each view stands, relative to the slats, and the way it faces. */
  static signed char stand[8][2] = {{5, 0}, {-5, 0}, {0, 5}, {0, -5}, {4, 4}, {-4, -4}, {4, -4}, {-4, 4}};
  static short facing[8] = {2048, 0, 3072, 1024, 2560, 512, 1536, 3584};
  static short tilt[8] = {0, -200, 200, -400, 100, -100, -300, 300};
  int ground = COL_TOP(g_cmap[CELL(TEST_SLATS_X, TEST_SLATS_Z)]);
  int next_ground = COL_TOP(g_cmap[CELL(TEST_SLATS_X + 1, TEST_SLATS_Z)]);
  if (next_ground > ground) ground = next_ground;
  for (int k = 0; k < TEST_SLATS; ++k){
    edit_block(TEST_SLATS_X, ground + 1 + 2 * k, TEST_SLATS_Z, BLOCK_PLANKS);
    edit_block(TEST_SLATS_X + 1, ground + 2 + 2 * k, TEST_SLATS_Z, BLOCK_STONE_BRICK);
  }
  g_render_overflow_cells = 0;
  for (int i = 0; i < 8; ++i){
    struct Camera cam;
    cam.x = ((TEST_SLATS_X + stand[i][0]) << FIX_SHIFT) + FIX_HALF;
    cam.z = ((TEST_SLATS_Z + stand[i][1]) << FIX_SHIFT) + FIX_HALF;
    cam.y = ((ground + 2 + i) << FIX_SHIFT) + FIX_HALF;
    cam.yaw = facing[i];
    cam.pitch = tilt[i];
    selftest_view(first + i, &cam);
    /* Half of them again as the view from under water renders them, where
     * the scan of such a column lets water through. */
    if (i < TEST_SLATS_DRY){
      render_set_dry(1);
      selftest_view(first + 8 + i, &cam);
      render_set_dry(0);
    }
  }
  return g_render_overflow_cells;
}

/* Views from under water, rendered without the water as the game renders
 * them (render_set_dry): `count` of them, numbered from `first`, each from a
 * random point in open water. Returns how many it found water for, which
 * must not be zero. */
static int selftest_dry(int first, int count){
  int found = 0;
  render_set_dry(1);
  for (int i = 0; i < count; ++i){
    struct Camera cam;
    for (int tries = 0; tries < 400; ++tries){
      int x = 8 + (int)(test_next() % (WORLD_W - 16));
      int z = 8 + (int)(test_next() % (WORLD_W - 16));
      unsigned rec = g_cmap[CELL(x, z)];
      if (COL_TYPE(rec) != BLOCK_WATER) continue;
      int surface = COL_TOP(rec);
      int bed = surface;
      while (bed > 0 && world_get(x, bed - 1, z) == BLOCK_WATER) bed -= 1;
      cam.x = (x << FIX_SHIFT) + (int)(test_next() & FIX_MASK);
      cam.z = (z << FIX_SHIFT) + (int)(test_next() & FIX_MASK);
      cam.y = (bed << FIX_SHIFT) + (int)(test_next() % (unsigned)((surface - bed) << FIX_SHIFT));
      cam.yaw = (int)(test_next() & ANGLE_MASK);
      cam.pitch = (int)(test_next() % (2 * PITCH_MAX + 1)) - PITCH_MAX;
      if ((i & 3) == 3) cam.pitch = (i & 4) ? PITCH_MAX : -PITCH_MAX;
      selftest_view(first + i, &cam);
      found += 1;
      break;
    }
  }
  render_set_dry(0);
  return found;
}

/* Compare the assembly renderer with the C one over `count` random views,
 * the views of selftest_slats, and a quarter as many again from under water
 * (selftest_dry), then build and step three circuits and check the player's
 * aim and how high it can fly. Prints a total and the line the OS test
 * harness looks for. */
static void selftest(int count){
  test_fan_asm = (unsigned short*)plat_alloc(FAN_BYTES);
  test_picture_asm = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
  test_picture_c = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
  if (test_fan_asm == NULL || test_picture_asm == NULL || test_picture_c == NULL){
    puts("selftest: no memory for the pictures to compare\n");
    puts("***FAIL geode selftest\n");
    return;
  }
  tables_set_time(6000);
  for (int i = 0; i < count; ++i){
    struct Camera cam;
    int x = 20 + (int)(test_next() % 200);
    int z = 20 + (int)(test_next() % 200);
    int ground = COL_TOP(g_cmap[CELL(x, z)]);
    int up = (int)(test_next() % 14);
    if ((i & 7) == 7) up = -(int)(test_next() % 12);    /* some views from underground */
    /* And some from high up, which below are made to look down: there a
     * march starts away from the eye (render.c), by code of its own. Half
     * of those from above the world, as high as the player can fly. */
    if ((i & 7) == 1) up = 16 + (int)(test_next() % 30);
    int y = ground + up;
    if (y < 1) y = 1;
    if (y > 62) y = 62;
    if ((i & 15) == 9) y = 64 + (int)(test_next() % 33);
    cam.x = (x << FIX_SHIFT) + (int)(test_next() & FIX_MASK);
    cam.z = (z << FIX_SHIFT) + (int)(test_next() & FIX_MASK);
    cam.y = (y << FIX_SHIFT) + (int)(test_next() & FIX_MASK);
    cam.yaw = (int)(test_next() & ANGLE_MASK);
    /* Every pitch the game allows, with level and the two limits likelier
     * than chance. */
    cam.pitch = (int)(test_next() % (2 * PITCH_MAX + 1)) - PITCH_MAX;
    if ((i & 7) == 3) cam.pitch = 0;
    if ((i & 7) == 5) cam.pitch = (i & 8) ? PITCH_MAX : -PITCH_MAX;
    if ((i & 7) == 1) cam.pitch = -100 - (int)(test_next() % (PITCH_MAX - 99));
    selftest_view(i, &cam);
  }
  int overflow_cells = selftest_slats(count);
  int dry_asked = count / 4 + 4;
  int dry_views = selftest_dry(count + 8 + TEST_SLATS_DRY, dry_asked);
  int args[4] = {test_bad_views, count + 8 + TEST_SLATS_DRY + dry_views, test_bad_pixels, dry_views};
  printf("selftest: %d of %d views differ, %d pixels in total (%d of the views from under water)\n", args);
  if (overflow_cells == 0){
    puts("selftest: no view reached a column with more runs than its list holds, so that path went untested\n");
  }
  if (dry_views == 0){
    puts("selftest: found no open water to look out from, so the view from under water went untested\n");
  }
  int bad_circuits = selftest_circuits();
  int bad_aims = selftest_aim() + selftest_ceiling();
  int passed = test_bad_views == 0 && overflow_cells != 0 && dry_views != 0 && bad_circuits == 0 && bad_aims == 0;
  /* The line the OS test harness compares (tests/geode_guest.ok). */
  puts(passed ? "***PASS geode selftest\n" : "***FAIL geode selftest\n");
}

/* Time `frames` single-core renders of one fixed view, and as many
 * presentings of it, in display frames. */
static void bench(int frames){
  struct Camera cam;
  unsigned short* out = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
  int ground = COL_TOP(g_cmap[CELL(120, 120)]);
  cam.x = (120 << FIX_SHIFT) + FIX_HALF;
  cam.z = (120 << FIX_SHIFT) + FIX_HALF;
  cam.y = ((ground + 6) << FIX_SHIFT) + EYE_HEIGHT;
  cam.yaw = 512;
  cam.pitch = -120;
  tables_set_time(6000);
  tables_set_view(cam.y, cam.pitch);
  tables_set_sky(g_view);
  unsigned start = get_vga_frame_counter();
  for (int i = 0; i < frames; ++i) render_frame_all(&cam);
  unsigned rendered = get_vga_frame_counter();
  int sky_from;
  int sky_until;
  render_unfilled(&sky_from, &sky_until);
  for (int i = 0; i < frames && out != NULL; ++i) render_present(out, 0, VIEW_H, sky_from, sky_until);
  int args[3] = {frames, (int)(rendered - start), (int)(get_vga_frame_counter() - rendered)};
  printf("bench: %d renders in %d display frames, and as many presentings in %d\n", args);
}

/* The number at the start of `text`, or `fallback` if there is none. */
static int parse_number(char* text, int fallback){
  if (*text < '0' || *text > '9') return fallback;
  int value = 0;
  while (*text >= '0' && *text <= '9'){
    value = value * 10 + (*text - '0');
    text += 1;
  }
  return value;
}

/* How long the main loop sleeps between looks at the keyboard while paused:
 * about a display frame, at the system's 3,000 jiffies a second. */
#define PAUSE_NAP_JIFFIES 48

/* `geode [seed]` plays; `geode selftest [views]` and `geode bench [frames]`
 * run the renderer checks and return. */
int main(int argc, char** argv){
  request_priority(DIOPTASE_PRIORITY_HIGH);
  int checking = argc > 1 && (strcmp(argv[1], "selftest") == 0 || strcmp(argv[1], "bench") == 0);
  /* The synthesizer is forked first, while this process is still small. */
  if (!checking) audio_start();
  if (world_init() != 0 || tables_init() != 0 || render_init() != 0){
    puts("geode: could not set up the world (out of memory, or gfx_defs.h does not match render.c)\n");
    audio_stop();
    return 1;
  }
  if (checking){
    pin_core(CORE_GAME);
    gen_world(1, NULL);
    world_rebuild_all();
    light_init_world();
    if (strcmp(argv[1], "selftest") == 0) selftest(argc > 2 ? parse_number(argv[2], 40) : 40);
    else bench(argc > 2 ? parse_number(argv[2], 30) : 30);
    return 0;
  }

  if (display_init() != 0){
    puts("geode: cannot map the pixel framebuffer (get_pixel_fb failed)\n");
    audio_stop();
    return 1;
  }
  set_keyboard_raw(1);
  settings_load();
  apply_settings();
  build_world(argc > 1 ? (unsigned)parse_number(argv[1], 1) : 1, NULL);
  /* After the forks, so the workers start unpinned and pin themselves. */
  pin_core(CORE_GAME);
  enter_title();

  unsigned last = get_vga_frame_counter();
  unsigned fps_mark = last;
  int fps_frames = 0;
  while (running){
    unsigned now = get_vga_frame_counter();
    int ticks = (int)(now - last);
    last = now;
    if (ticks > 4) ticks = 4;
    poll_input();
    if (frozen() && still_shown){
      /* Stopped, and the screen shows it already: wait for a key, a few
       * jiffies at a time, and keep the other processes from concluding
       * that the game has died. */
      parallel_alive();
      audio_frame(time_of_day, 0, 0);
      sleep(PAUSE_NAP_JIFFIES);
      continue;
    }
    if (state == STATE_PLAY) play(ticks);
    else if (on_title()) title_clock += (unsigned)ticks;
    render_frame();
    frame_count += 1;
    still_shown = frozen();

    if (state == STATE_PLAY){
      if (toast_ticks > 0) toast_ticks -= ticks;
      if (name_ticks > 0) name_ticks -= ticks;
    }
    int depth = COL_TOP(g_cmap[CELL(player.x >> FIX_SHIFT, player.z >> FIX_SHIFT)]) - (player.y >> FIX_SHIFT);
    audio_frame(time_of_day, depth > 0 ? depth : 0, on_title());
    fps_frames += 1;
    if (frozen()){
      /* Start the count afresh when play resumes. */
      fps_frames = 0;
      fps_mark = now;
    } else if (now - fps_mark >= 60){
      fps_shown = (int)(fps_frames * 60 / (now - fps_mark));
      fps_frames = 0;
      fps_mark = now;
    }
  }
  parallel_stop();
  audio_stop();
  display_shutdown();
  set_keyboard_raw(0);
  return 0;
}
