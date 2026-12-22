/* The game from its title to its end; see game.h. */
#include "../crt/sys.h"
#include "../crt/ps2.h"
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "crew.h"
#include "clefts.h"
#include "world.h"
#include "things.h"
#include "tool.h"
#include "input.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "story.h"
#include "menus.h"
#include "view.h"
#include "finale.h"
#include "game.h"

char* chamber_names[13] = {
  "HELLO, WORLD", "WORDS", "FIRST CUT", "SECOND CUT", "TERMINAL VELOCITY",
  "FLUSH", "INTERRUPT", "REFRACTION", "THE BUS", "JIFFIES", "DEADLOCK",
  "HALTING PROBLEM", "WHILE (1)"
};

/* Ways to leave a chamber. */
#define SOLVED 1
#define LEAVE 2
#define AGAIN 3
#define SKIP 4
#define WATCH 5                      /* the player wants to be shown the solution */
#define FAILED 6                     /* a recorded solution came to its end, but not to the exit */

/* Who is playing. */
#define BY_PLAYER 0
#define BY_IDLE 1                    /* the recorded solution, to show how it is done */
#define BY_NOBODY 2                  /* the same instead of the title */
#define BY_FILM 3                    /* the same with everything IDLE has to say */

static int flying;                   /* the camera of the title is what menus see */

/* ---- The iris between two places ---- */

static int iris;
static int iris_goal;
static int iris_ink;

static void iris_go(int goal, int ink){
  iris_goal = goal;
  iris_ink = ink;
}

/* Move it by n ticks. Returns 1 when it has just arrived. */
static int iris_tick(int n){
  if (iris == iris_goal) return 0;
  int step = n * 2;
  if (iris < iris_goal) iris = fx_min(iris + step, iris_goal);
  else iris = fx_max(iris - step, iris_goal);
  hud_iris(iris, iris_ink);
  return iris == iris_goal;
}

static void iris_shut(void){
  iris = 0;
  iris_goal = 0;
  hud_iris(0, INK_BLACK);
}

/* ---- Subtitles on the picture ---- */

/* Darken what is behind the subtitle. */
static void subtitle_shade(void){
  int rows = story_rows();
  if (!rows) return;
  int width = story_width() + 4;
  view_shade((HUD_COLS - width) >> 1, STORY_ROW - 1, width, rows * 2 + 2, 2);
}

/* What goes on in every picture, whatever it shows. */
static void pass(int ticks){
  story_tick(ticks);
  things_voices[0] = audio_voice(0);
}

/* ---- Loading ---- */

static char broken[32];              /* a file that is needed and could not be used */

/* Load a chamber file and paint its walls. Returns 0 or -1. */
static int load(char* path){
  int before;
  crew_wait();
  int jobs = level_load(path) ? -1 : surf_begin(&before);
  if (jobs < 0){
    hud_put(broken, path);
    return -1;
  }
  crew_paint(before, jobs);
  return 0;
}

static void chamber_path(char* to, int n, char* ending){
  to = hud_put(to, "/cleave/data/c");
  to = hud_put_int(to, n, 2);
  hud_put(to, ending);
}

/* ---- The title ---- */

#define FLIGHT_FROM 131072           /* the corridor between the two clefts: 2 to 15 m */
#define FLIGHT_LONG 851968
#define FLIGHT_SPEED 1300

static int flown;                    /* Q16 metres along the corridor */
static int flight_time;

/* Fly down the corridor of the title, which has no end. */
static void fly(int ticks){
  struct Input in;
  in.buttons = 0;
  in.turn = 0;
  in.look = 0;
  for (int i = 0; i < ticks; i++){
    world_tick(&in);
    things_tick();
    flight_time++;
    flown += FLIGHT_SPEED;
    if (flown >= FLIGHT_LONG) flown -= FLIGHT_LONG;
  }
}

static void draw_flight(void){
  int at[3];
  at[0] = FLIGHT_FROM + flown;
  at[1] = ONE_M * 11 / 2 + fx_mul30(8000, fx_sin(flight_time * 47));
  at[2] = ONE_M * 13 / 4 + fx_mul30(5000, fx_sin(flight_time * 71));
  view_camera(at, fx_mul30(1900, fx_sin(flight_time * 38)), fx_mul30(500, fx_sin(flight_time * 29)) - 300,
              fx_mul30(700, fx_sin(flight_time * 53)));
}

static int signed_on;                /* the title's own text is shown */

static void sign(int on){
  signed_on = on;
  hud_wipe(23, 25);
  hud_wipe(56, 58);
  if (!on) return;
  hud_center(23, INK_WHITE, "cleave, v.   1. to split apart.   2. to hold on.");
  hud_center(56, INK_AMBER, "Claude Opus 5.6");
}

static void sign_shade(void){
  view_shade(14, 22, 52, 4, 2);
  view_shade(30, 55, 20, 4, 2);
}

/* The same picture as in the game, but darker, or the title's. */
void game_backdrop(void){
  int n = view_ticks();
  pass(n);
  if (flying){
    fly(n);
    view_shade(menu_panel[0], menu_panel[1], menu_panel[2], menu_panel[3], 2);
    if (signed_on) sign_shade();
    subtitle_shade();
    draw_flight();
  } else {
    view_shade(0, 0, HUD_COLS, HUD_ROWS, 1);
    view_shade(menu_panel[0], menu_panel[1], menu_panel[2], menu_panel[3], 1);
    subtitle_shade();
    view_player();
  }
  story_draw(STORY_LATE);
}


#define ATTRACT_TICKS 2700           /* 45 s without a key: show a chamber */
#define STONE_ROW 33

/* The picture that starts everything: returns 1, or 0 if nobody is there. */
static int title_greeting(void){
  int here = 0;
  int waited = 0;
  int phase = 0;
  sign(1);
  hud_stone((HUD_COLS - STONE_COLS) >> 1, STONE_ROW);
  hud_center(STONE_ROW + 9, INK_WHITE, "click the stone");
  hud_center(STONE_ROW + 11, INK_GREY, "or press Enter to play with the keys alone");
  input_calm();
  while (!here && waited < ATTRACT_TICKS){
    int n = view_ticks();
    pass(n);
    fly(n);
    waited += n;
    phase = fx_min(phase + n * 1200, ONE_M);
    hud_logo(phase, 40);
    sign_shade();
    view_shade(17, STONE_ROW + 8, 46, 6, 2);
    subtitle_shade();
    draw_flight();
    story_draw(STORY_LATE);
    input_poll();
    int key;
    while ((key = input_key()) != 0){
      if (key == KEY_CLICK_LEFT || key == KEY_ENTER || key == ' ' || key == 'e'){
        if (key == KEY_CLICK_LEFT) input_pointer(320, STONE_ROW * 8 + STONE_ROWS * 4);
        audio_effect(SOUND_PICK, 255);
        here = 1;
        break;
      }
    }
  }
  hud_wipe(STONE_ROW, STONE_ROW + 13);
  hud_logo(ONE_M, 40);
  return here;
}

#define TITLE_QUIT -1
#define TITLE_ATTRACT -2
#define MENU_ROW 28

/* The title and its menu. Returns the chamber to play, or one of the above. */
static int title(int greet){
  if (load("/cleave/data/title.lvl")) return TITLE_QUIT;
  world_reset();
  things_reset();
  flying = 1;
  hud_hide(0, 16);
  hud_logo_draw();
  audio_music(MUSIC_TITLE);
  audio_hum(0, 0, 0);
  view_rest();
  crew_blank();
  hud_wipe(0, HUD_ROWS);
  fly(1);
  draw_flight();
  int out = -3;
  int sel = 0;
  if (!greet) hud_logo(ONE_M, 40);
  else if (!title_greeting()) out = TITLE_ATTRACT;
  while (out == -3){
    int start = save.next > 0 || save.finished > 0;
    sign(1);
    menu_begin(MENU_ROW, 3, 6, start ? sel : fx_max(sel, 1));
    menu_line(0, start, "continue");
    menu_line(1, 1, "new game");
    menu_line(2, 1, "chambers");
    menu_line(3, 1, "settings");
    menu_line(4, 1, "controls");
    menu_line(5, 1, "leave");
    int got = menu_choose(0);
    menu_end();
    if (got == MENU_BACK) continue;    /* there is nowhere to go back to */
    sel = got;
    if (sel == 0) out = save.next;
    else if (sel == 1) out = 0;
    else if (sel == 5) out = TITLE_QUIT;
    else {
      sign(0);
      hud_hide(0, 16);
      if (sel == 2){
        int n = menu_chambers();
        if (n >= 0) out = n;
      }
      if (sel == 3) menu_settings();
      if (sel == 4) menu_controls();
      if (out == -3) hud_logo(ONE_M, 40);
    }
  }
  flying = 0;
  story_stop();
  sign(0);
  hud_hide(0, 16);
  menu_let_go();
  audio_effect(SOUND_CARD, 255);
  iris = IRIS_OPEN;
  iris_go(0, INK_TEAL);
  while (iris != iris_goal){
    int n = view_ticks();
    fly(n);
    iris_tick(n);
    draw_flight();
  }
  return out;
}

/* ---- Between two chambers ---- */

static int last_ticks;               /* of the chamber just solved, 0 for none */
static int last_clefts;
static int last_best;                /* what it was before */

/* Load chamber n while its number is shown. Returns 0 or -1. The iris is shut
 * before and after. */
static int card(int n){
  char text[64];
  char path[32];
  crew_blank();
  hud_cross(0, 0);
  hud_wipe(0, HUD_ROWS);
  chamber_path(path, n, ".lvl");
  hud_number(1, 256, 92, n);
  hud_spaced(23, INK_WHITE, chamber_names[n]);
  for (int i = 0; i < CHAMBERS; i++){
    int done = i < n;
    hud_fill(HUD_COLS / 2 - CHAMBERS * 3 / 2 + i * 3 + 1, 28, 1, 1, done || i == n ? TILE_GEM + 1 : TILE_GEM,
             i == n ? INK_AMBER : (done ? INK_TEAL : INK_DIM));
  }
  if (last_ticks){
    char* p = menu_time(text, last_ticks);
    p = hud_put(p, "   ");
    p = hud_put_int(p, last_clefts, 1);
    p = hud_put(p, last_clefts == 1 ? " cleft" : " clefts");
    if (!last_best || last_ticks < last_best) p = hud_put(p, "   your best");
    else {
      p = hud_put(p, "   best ");
      p = menu_time(p, last_best);
    }
    hud_center(33, INK_GREY, text);
  }
  last_ticks = 0;
  story_draw(STORY_AGAIN);
  audio_music(MUSIC_CHAMBERS + n / 3);
  audio_hum(0, 0, 0);
  if (load(path)) return -1;
  /* Long enough to be read, and for the voice to finish; or until a key. */
  input_calm();
  view_rest();
  int waited = 0;
  while (waited < 110 || (story_busy() && waited < 900)){
    int k = view_wait();
    waited += k;
    pass(k);
    story_draw(STORY_NOW);
    input_poll();
    int key;
    int skip = 0;
    while ((key = input_key()) != 0) skip = 1;
    if (skip && waited > 20) break;
    if (waited > 60 && story_busy()) hud_center(57, INK_DIM, "any key");
  }
  hud_hide(1, 2);
  iris_shut();
  return 0;
}

/* ---- Playing ---- */

/* The text line that tells which key does what. */
static char* prompt_key;
static char* prompt_does;
static int prompt_wide;              /* in cells, 0 for none */
#define PROMPT_ROW 41
#define NOTICE_ROW 2                 /* the same for a watched chamber */
static int prompt_row = PROMPT_ROW;

static void prompt(char* key, char* does){
  if (key == prompt_key && does == prompt_does) return;
  prompt_key = key;
  prompt_does = does;
  prompt_wide = 0;
  hud_late(1);
  hud_wipe(prompt_row, prompt_row + 2);
  if (key){
    int a = 0;
    int b = 0;
    while (key[a]) a++;
    while (does[b]) b++;
    int col = (HUD_COLS - a - b - 3) >> 1;
    prompt_wide = a + b + 7;
    hud_text(col, prompt_row, INK_AMBER, key);
    hud_text(col + a + 3, prompt_row, INK_WHITE, does);
  }
  hud_late(0);
}

static int lesson;                   /* how far the player has got with the controls */
static int lesson_from[3];           /* position, or yaw, where it began */
static int lesson_time;

static void lesson_next(void){
  lesson++;
  lesson_time = 0;
  lesson_from[0] = w.me.pos[0];
  lesson_from[1] = w.me.pos[1];
  lesson_from[2] = w.me.yaw;
}

/* What the player can do here and may not know yet. */
static void teach(int n, int ticks){
  int t = world_target();
  if (t >= 0){
    prompt("E", w.thing[t].type == ENT_BOX ? "take the box" : "press");
    return;
  }
  lesson_time += ticks;
  int turned = (w.me.yaw - lesson_from[2]) & 65535;
  int walked = fx_abs(w.me.pos[0] - lesson_from[0]) + fx_abs(w.me.pos[1] - lesson_from[1]);
  if (n == 0 && lesson == 0){
    prompt("mouse or arrow keys", "look around");
    if (turned > 7000 && turned < 58000 && lesson_time > 60) lesson_next();
  } else if (n == 0 && lesson == 1){
    prompt("W A S D", "walk");
    if (walked > ONE_M * 3 / 2 && lesson_time > 60) lesson_next();
  } else if (n == 0 && lesson == 2 && lesson_time < 300){
    prompt("Space", "jump");
    if (!w.me.grounded && w.me.vel[2] > 0) lesson_next();
  } else if (n == 1 && w.me.holding >= 0){
    prompt("E", "put it down");
  } else if (n == 1 && lesson == 0 && lesson_time < 360){
    prompt("P", "pause, settings, hints");
  } else if (n == 2 && (w.me.tools & 1) && !w.opened){
    prompt("left mouse button or Q", "open the teal end");
  } else if (n == 3 && (w.me.tools & 2) && !(cleft[1].open && !cleft[1].fixed) && lesson == 0){
    prompt("right mouse button or R", "open the amber end");
  } else {
    if (n == 3 && w.me.tools == 3 && lesson == 0) lesson_next();
    prompt(0, 0);
  }
}

/* The marks in the middle: which ends could open there. */
static void aim(void){
  if (w.me.dead || w.done){
    hud_cross(0, 0);
    return;
  }
  int can = world_can_open();
  int teal = (w.me.tools & 1) ? ((can & 1) ? 2 : 1) : 3;
  int amber = (w.me.tools & 2) ? ((can & 2) ? 2 : 1) : 3;
  hud_cross(teal + (cleft[0].open ? 4 : 0), amber + (cleft[1].open ? 4 : 0));
}

/* How near the player is to the machines that hum, 0..255 each. */
static void hums(void){
  int near[2];
  near[0] = 0;
  near[1] = 0;
  for (int i = 0; i < w.nbeams; i++){
    struct Beam* b = &w.beam[i];
    int d = 0;
    for (int a = 0; a < 3; a++){
      int lo = fx_min(b->from[a], b->to[a]);
      int hi = fx_max(b->from[a], b->to[a]);
      int p = w.me.pos[a] + (a == 2 ? EYE_HIGH : 0);
      d = fx_max(d, fx_max(lo - p, p - hi));
    }
    int k = b->kind == ENT_BUS;
    near[k] = fx_max(near[k], 255 - fx_min(d >> 11, 255));
  }
  int field = 0;
  for (int i = 0; i < w.nthings; i++){
    struct Thing* t = &w.thing[i];
    if (t->type != ENT_FLUSH) continue;
    int d = 0;
    for (int a = 0; a < 3; a++) d = fx_max(d, fx_max(t->lo[a] - w.me.pos[a], w.me.pos[a] - t->hi[a]));
    field = fx_max(field, 255 - fx_min(d >> 10, 255));
  }
  audio_hum(near[0], near[1], field);
}

/* What it says when somebody dies. */
static void obituary(void){
  static char hex[17] = "0123456789ABCDEF";
  char text[40];
  if (w.me.cause == DEATH_VOID){
    hud_center(24, INK_RED, "SEGMENTATION FAULT");
    int address = (w.me.pos[0] >> 4 << 16) ^ (w.me.pos[1] >> 2) ^ 0x40000000;
    char* p = hud_put(text, "nothing is mapped at 0x");
    for (int i = 28; i >= 0; i -= 4) *p++ = hex[(address >> i) & 15];
    *p = 0;
    hud_center(27, INK_GREY, text);
  } else {
    hud_center(24, INK_RED, "MACHINE CHECK");
    hud_center(27, INK_GREY, "core temperature out of range");
  }
  story_remark(w.me.cause == DEATH_VOID ? STORY_VOID : STORY_BURNT);
}

/* A recorded solution: pairs of words, buttons | ticks << 16 and
 * turn | look << 16. */
static int* tape;
static int tape_pairs;
static int tape_left;                /* ticks of the current pair */

static int tape_load(int n){
  char path[32];
  int bytes = 0;
  chamber_path(path, n, ".dem");
  int* file = (int*)plat_map_file(path, &bytes);
  if (!file || bytes < 12){
    hud_put(broken, path);
    return -1;
  }
  tape_pairs = file[0];
  tape = file + 1;
  tape_left = tape[0] >> 16;
  return 0;
}

static void tape_tick(struct Input* in){
  in->buttons = 0;
  in->turn = 0;
  in->look = 0;
  if (!tape_pairs) return;
  in->buttons = tape[0] & 65535;
  in->turn = tape[1] << 16 >> 16;
  in->look = tape[1] >> 16;
  if (--tape_left > 0) return;
  tape += 2;
  if (--tape_pairs) tape_left = tape[0] >> 16;
}

/* Events of the last chamber that are more than something to say. */
#define LOOP_BROKEN 6                /* the player is in the cavern */
#define LAST_PRESS 8                 /* and has pressed the pedestal */
#define LAST_CORE 11                 /* 11..14: another core is idle */

/* The list shown when the game is stopped. Returns 0 to go on, or a way to
 * leave the chamber. */
static int stopped(int n){
  int out = -1;
  int sel = 0;
  hud_cross(0, 0);
  hud_heat(0);
  prompt(0, 0);
  while (out < 0){
    hud_wipe(0, STORY_ROW - 1);
    hud_spaced(9, INK_TEAL, "PAUSE");
    menu_begin(16, 4, 8, sel);
    menu_line(0, 1, "go on");
    menu_line(1, 1, "give me a hint");
    menu_line(2, 1, "let IDLE show me");
    menu_line(3, 1, "start this chamber again");
    menu_line(4, 1, "skip this chamber");
    menu_line(5, 1, "settings");
    menu_line(6, 1, "controls");
    menu_line(7, 1, "back to the title");
    sel = menu_choose(0);
    menu_end();
    if (sel == 0 || sel == MENU_BACK) out = 0;
    else if (sel == 1){
      int cavern = n == CHAMBERS - 1 && (w.fired_events[0] >> LOOP_BROKEN & 1);
      story_raise(n, cavern ? STORY_HINT_CAVERN : STORY_HINT);
      out = 0;
    }
    else if (sel == 2) out = WATCH;
    else if (sel == 3) out = AGAIN;
    else if (sel == 4) out = SKIP;
    else if (sel == 7) out = LEAVE;
    else {
      hud_wipe(9, 11);
      if (sel == 5) menu_settings();
      else menu_controls();
    }
  }
  hud_wipe(0, STORY_ROW - 1);
  menu_let_go();
  input_calm();
  view_rest();
  return out;
}

/* Ticks played in this chamber; none are added once its lift is reached. */
static int taken(void){ return w.done ? w.time - w.done + 1 : w.time; }

/* Time, clefts and pictures per second in the upper corners. */
static int rate_refresh;
static int rate_shown;
static void figures(void){
  char text[32];
  static int second;
  if (save.clock && taken() / 60 != second){
    second = taken() / 60;
    char* p = menu_time(text, taken());
    p = hud_put(p, "   ");
    p = hud_put_int(p, w.opened, 1);
    hud_put(p, " ");
    hud_text(2, 1, INK_GREY, text);
  }
  int now = get_vga_frame_counter();
  if (now - rate_refresh >= 60){
    if (save.rate){
      char* p = hud_put_int(text, (crew_shown() - rate_shown) * 60 / (now - rate_refresh), 2);
      hud_put(p, " /s");
      hud_text(73, 1, INK_GREY, text);
    }
    rate_refresh = now;
    rate_shown = crew_shown();
  }
}

#define SAFE_TICKS 30                /* on solid ground this long: remember it */
#define DEAD_TICKS 100               /* until the iris shuts */
#define BORED_TICKS 3000             /* 50 s without a move */
#define OVER_TICKS 300               /* for a recorded solution to come to an end by itself */

/* The last chamber's machine goes to sleep, one core after the other: write
 * down how far it has got, as the events of that chamber tell. */
static void farewell(void){
  static char* idle[4] = {"core 1: idle", "core 2: idle", "core 3: idle", "core 0: idle"};
  if (!(w.fired_events[0] >> LAST_PRESS & 1)) return;
  hud_text(4, 4, INK_WHITE, "> exit(0)");
  for (int i = 0; i < 4; i++) if (w.fired_events[0] >> (LAST_CORE + i) & 1) hud_text(4, 7 + i * 3, INK_TEAL, idle[i]);
}

/* Whether IDLE comments on what happens. */
static int talks(int who){ return who == BY_PLAYER || who == BY_FILM; }

static int greeted;                  /* the chamber's first words have been said */

/* Follow the cues of a tick. */
static void hear(int n, int who){
  for (int i = 0; i < w.ncues; i++){
    int c = w.cue[i];
    if (c < CUE_EVENT){
      audio_effect(c, 255);
      continue;
    }
    c -= CUE_EVENT;
    if (n == CHAMBERS - 1){
      if (c == LOOP_BROKEN) audio_music(MUSIC_CAVERN);
      if (c == LAST_PRESS) audio_music(MUSIC_NONE);
      if (c >= LAST_CORE) audio_effect(SOUND_WAKE + c - LAST_CORE, 220);
      farewell();
    }
    if (talks(who)) story_raise(n, c);
  }
}

/* Play the loaded chamber from its beginning. The iris is shut before and
 * after. Returns a way to leave it. */
static int play(int n, int who){
  int result = 0;
  int safe = 0;                      /* ticks on solid ground */
  int acted = 1;                     /* a control was used since the last death */
  int bored = 0;
  int over = 0;                      /* ticks since the end of the recording */
  world_reset();
  things_reset();
  tool_reset();
  world_store();
  lesson = -1;
  lesson_next();
  prompt_row = who == BY_PLAYER ? PROMPT_ROW : NOTICE_ROW;
  prompt_key = "";
  prompt_does = "";
  prompt(0, 0);
  if (who != BY_PLAYER && tape_load(n)) return LEAVE;
  audio_music(MUSIC_CHAMBERS + n / 3);
  audio_effect(SOUND_IRIS, 255);
  iris_go(IRIS_OPEN, INK_AMBER);
  input_calm();
  view_rest();
  view_player();
  rate_refresh = get_vga_frame_counter();
  rate_shown = crew_shown();
  while (1){
    int key;
    int ask = 0;
    input_poll();
    while ((key = input_key()) != 0){
      if (who != BY_PLAYER) ask = LEAVE;
      else if (key == 'p' || key == KEY_BACKSPACE) ask = 1;
    }
    if (ask && who != BY_PLAYER && !result){
      result = who == BY_IDLE ? AGAIN : LEAVE;
      iris_go(0, INK_TEAL);
    }
    if (ask && who == BY_PLAYER && !result && !w.me.dead && iris == IRIS_OPEN){
      result = stopped(n);
      if (n == CHAMBERS - 1) farewell();
      if (result){
        iris_go(0, INK_TEAL);
        audio_effect(SOUND_CARD, 255);
      }
    }
    int ticks = view_ticks();
    if (who != BY_PLAYER && !tape_pairs && !w.done && !result){
      over += ticks;
      if (over > OVER_TICKS){
        result = FAILED;
        iris_go(0, INK_RED);
      }
    }
    for (int i = 0; i < ticks; i++){
      struct Input in;
      if (who == BY_PLAYER) input_tick(&in);
      else tape_tick(&in);
      if (result){
        in.buttons = 0;
        in.turn = 0;
        in.look = 0;
      }
      if (w.me.dead < DEAD_TICKS + 60) world_tick(&in);
      else w.ncues = 0;
      things_tick();
      tool_tick();
      hear(n, who);
      bored = in.buttons || in.turn || in.look ? 0 : bored + 1;
      if (in.buttons && !w.me.dead) acted = 1;
      safe = world_safe() ? safe + 1 : 0;
      if (safe == SAFE_TICKS){
        world_store();
        safe = 0;
      }
      if (w.me.dead == 2) obituary();
      if (w.me.dead == DEAD_TICKS && !result) iris_go(0, INK_RED);
      if (w.done == 40 && !result){
        result = SOLVED;
        iris_go(0, INK_TEAL);
        audio_effect(SOUND_CARD, 255);
      }
    }
    pass(ticks);
    int arrived = iris_tick(ticks);
    if (result && iris == 0) break;
    if (arrived){
      if (iris == 0){
        /* Died. Whoever dies again without doing anything was put back into
         * the danger itself, and only a fresh start gets them out. */
        if (acted) world_recall();
        else {
          world_reset();
          world_store();
        }
        acted = 0;
        save.deaths++;
        safe = 0;
        iris_go(IRIS_OPEN, INK_AMBER);
      } else {
        input_calm();
        story_draw(STORY_AGAIN);     /* the iris has wiped over it */
        if (n == CHAMBERS - 1) farewell();
        if (!greeted && talks(who)){
          story_raise(n, STORY_START);
          greeted = 1;
        }
      }
    }
    if (bored > BORED_TICKS && who == BY_PLAYER){
      story_remark(STORY_WAITING);
      bored = -BORED_TICKS;
    }
    if (iris == IRIS_OPEN){
      if (who == BY_PLAYER && !w.me.dead && !w.done) teach(n, ticks);
      else if (who == BY_PLAYER) prompt(0, 0);
      else prompt("any key", who == BY_IDLE ? "I know now" : (who == BY_FILM ? "enough" : "back to the title"));
      figures();
      story_draw(STORY_LATE);
      subtitle_shade();
      if (w.me.dead > 1) view_shade(20, 22, 40, 8, 2);
      if (prompt_wide) view_shade((HUD_COLS - prompt_wide) >> 1, prompt_row - 1, prompt_wide, 4, 1);
    }
    hud_heat(w.me.dead || result || iris != IRIS_OPEN ? 0 : (w.me.burn + 3) / 6);
    aim();
    hums();
    view_player();
  }
  hud_cross(0, 0);
  audio_hum(0, 0, 0);
  if (result == SOLVED && who == BY_PLAYER){
    last_ticks = taken();
    last_clefts = w.opened;
    last_best = save.best_ticks[n];
    if (!last_best || last_ticks < last_best) save.best_ticks[n] = last_ticks;
    if (!last_best || w.opened < save.best_clefts[n]) save.best_clefts[n] = w.opened;
  }
  return result;
}

/* A chamber as often as the player wants it. Returns the next one to play, or
 * -1 for the title. */
static int visit(int n){
  int who = BY_PLAYER;
  greeted = 0;
  save.next = n;
  if (n > save.reached) save.reached = n;
  save_store();
  if (card(n)) return -1;
  while (1){
    int result = play(n, who);
    if (who == BY_IDLE){
      /* Whether it was watched to the end or not, now it is the player's turn. */
      story_remark(STORY_NOW_YOU);
      who = BY_PLAYER;
      continue;
    }
    if (result == WATCH){
      story_stop();
      story_remark(STORY_WATCH);
      who = BY_IDLE;
      continue;
    }
    if (result == AGAIN){
      story_stop();
      continue;
    }
    story_stop();
    if (result == LEAVE) return -1;
    if (result == SOLVED) story_raise(n, STORY_DONE);
    else story_remark(STORY_SKIP);
    return n + 1;
  }
}

/* ---- The end ---- */

static int began;                    /* refresh the program started at */

static void ending(void){
  save.finished++;
  save.next = 0;
  save_store();
  story_stop();
  finale(get_vga_frame_counter() - began);
}

static int attract_next;
static int attract_list[4] = {2, 4, 6, 8};

int game_run(void){
  int greet = 1;
  int met = 0;                       /* a chamber has been played since the start */
  began = get_vga_frame_counter();
  while (1){
    int n = title(greet);
    greet = 0;
    if (n == TITLE_QUIT){
      save_store();
      return 0;
    }
    if (n == TITLE_ATTRACT){
      n = attract_list[attract_next++ & 3];
      if (card(n)) return 0;
      play(n, BY_NOBODY);
      greet = 1;
      continue;
    }
    story_stop();
    if (n > 0 && !met) story_remark(STORY_BACK);
    met = 1;
    while (n >= 0 && n < CHAMBERS) n = visit(n);
    if (n == CHAMBERS){
      ending();
      return 1;
    }
  }
}

/* What game_watch saw: ticks, refreshes, pictures and jiffies of drawing for
 * each chamber; no ticks if its solution did not work. */
static int watched[CHAMBERS][4];
static int watched_first;
static int watched_end;

void game_watch(int chamber){
  began = get_vga_frame_counter();
  watched_first = chamber < 0 ? 0 : fx_min(chamber, CHAMBERS - 1);
  watched_end = chamber < 0 ? CHAMBERS : watched_first + 1;
  for (int n = watched_first; n < watched_end; n++){
    if (card(n)){
      watched_end = n;
      return;
    }
    int* s = watched[n];
    greeted = 0;
    s[1] = get_vga_frame_counter();
    s[2] = crew_shown();
    s[3] = crew_busy();
    int result = play(n, BY_FILM);
    s[0] = result == SOLVED ? taken() : 0;
    s[1] = get_vga_frame_counter() - s[1];
    s[2] = crew_shown() - s[2];
    s[3] = crew_busy() - s[3];
    story_stop();
    if (result == LEAVE){
      watched_end = n;
      return;
    }
  }
  if (chamber < 0) finale(get_vga_frame_counter() - began);
}

void game_close(void){
  input_close();
  crew_blank();
  crew_stop();
  audio_stop();
  hud_close();
  plat_shared_forget();
}

int game_report(int* failures){
  int lines = watched_end - watched_first;
  *failures = 0;
  if (broken[0]){
    int args[1];
    args[0] = (int)broken;
    plat_log("cleave: %s is missing or damaged\n", args);
    (*failures)++;
    lines++;
  }
  for (int n = watched_first; n < watched_end; n++){
    int* s = watched[n];
    int args[5];
    args[0] = n;
    if (!s[0]){
      plat_log("cleave: chamber %d: the recorded solution did not work\n", args);
      (*failures)++;
      continue;
    }
    args[1] = s[0];
    args[2] = s[2] * 600 / s[1] / 10;
    args[3] = s[2] * 600 / s[1] % 10;
    args[4] = s[3] / fx_max(s[2], 1);
    plat_log("cleave: chamber %d: solved, %d ticks, %d.%d pictures/s, %d jiffies a picture\n", args);
  }
  return lines;
}
