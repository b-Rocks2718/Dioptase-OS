/* The title; see title.h. */
#include "../crt/sys.h"
#include "../crt/ps2.h"
#include "fx.h"
#include "level.h"
#include "render.h"
#include "crew.h"
#include "world.h"
#include "things.h"
#include "input.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "story.h"
#include "menus.h"
#include "view.h"
#include "regions.h"
#include "stream.h"
#include "game.h"
#include "title.h"

#define MENU_ROW 30

static int flight_time;

/* The camera goes slowly round the hall, once in three minutes, and looks
 * across it. Its way is a circle about the middle, in metres of the region. */
#define ROUND_X 24
#define ROUND_Y 23
#define ROUND_HIGH 7
#define ROUND_WIDE 11
#define ROUND_STEP 6                 /* 65536 to a circle, each tick */
#define ROUND_FROM 47000             /* where it begins: near the south gate */
static void fly(int ticks){
  struct Input none;
  none.buttons = 0;
  none.turn = 0;
  none.look = 0;
  for (int i = 0; i < ticks; i++){
    world_tick(&none);
    things_tick();
    flight_time++;
  }
}

/* The hall as seen from the title's camera, which circles in it. */
static void draw_flight(void){
  int at[3];
  int angle = ROUND_FROM + flight_time * ROUND_STEP;
  at[0] = (you[0].pos[0] >> 24 << 24) + ROUND_X * ONE_M + fx_mul30(ROUND_WIDE * ONE_M, fx_cos(angle));
  at[1] = ROUND_Y * ONE_M + fx_mul30(ROUND_WIDE * ONE_M, fx_sin(angle));
  at[2] = ROUND_HIGH * ONE_M + fx_mul30(2 * ONE_M, fx_sin(angle * 2));
  view_camera(at, angle + 32768 + fx_mul30(5000, fx_sin(flight_time * 21)), fx_mul30(900, fx_sin(flight_time * 13)), 0, 0);
}

static int signed_on;                /* the title's own text is shown */

/* Write the maker's name under the title, or take it away. */
static void sign(int on){
  signed_on = on;
  hud_wipe(23, 25);
  hud_wipe(56, 58);
  if (!on) return;
  hud_center(56, INK_AMBER, "Claude Opus 5.6");
}

void title_backdrop(int ticks){
  fly(ticks);
  if (signed_on) view_shade(30, 55, 20, 4, 2);
  draw_flight();
}

/* The region is on its way. */
static void hush(void){
  view_wait();
  game_pass(1);
}

int title_run(void){
  int out = -1;
  int sel = 0;
  world_new();
  if (stream_begin(REGION_TITLE, -1, hush)) return TITLE_LEAVE;
  hud_hide(0, 16);
  hud_logo_draw();
  audio_music(save.finished ? MUSIC_AFTER : MUSIC_TITLE);
  view_rest();
  crew_blank();
  hud_wipe(0, HUD_ROWS);
  hud_logo(ONE_M, 40);
  while (out < 0){
    int going = save.region >= 0;
    sign(1);
    menu_begin(MENU_ROW, 4, 5, going ? sel : fx_max(sel, 1));
    menu_line(0, going, "go on");
    menu_line(1, 1, "begin");
    menu_line(2, 1, "settings");
    menu_line(3, 1, "controls");
    menu_line(4, 1, "leave");
    int got = menu_choose(0);
    menu_end();
    if (got == MENU_BACK) continue;  /* there is nowhere to go back to */
    sel = got;
    if (sel == 0) out = TITLE_ON;
    else if (sel == 1) out = TITLE_NEW;
    else if (sel == 4) out = TITLE_LEAVE;
    else {
      sign(0);
      hud_hide(0, 16);
      if (sel == 2) menu_settings();
      else menu_controls();
      hud_logo(ONE_M, 40);
    }
  }
  story_stop();
  sign(0);
  hud_hide(0, 16);
  menu_let_go();
  if (out != TITLE_LEAVE){
    audio_effect(SOUND_CARD, 255, 0);
    iris = IRIS_OPEN;
    iris_go(0, INK_TEAL);
    while (iris){
      int n = view_ticks();
      fly(n);
      iris_move(n);
      draw_flight();
    }
  }
  return out;
}
