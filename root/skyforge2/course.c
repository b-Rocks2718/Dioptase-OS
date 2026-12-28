/* Who gets a beat: a page of the menu or the game; what follows from choosing something; and what goes on when a mission, a
 * race or a battle is over. */
#include "course.h"
#include "menu.h"
#include "save.h"
#include "scene.h"
#include "giant.h"
#include "mission.h"
#include "land_load.h"
#include "water.h"
#include "race.h"
#include "free.h"
#include "ending.h"

int g_mode;                          /* MODE_* */
static int kept_land;                /* 1: the maps hold the land of the free flight */

/* The untouched land again: only the squares that have been worked on are unpacked. */
void land_restore(void){
  for (int b = 0; b < 4096; ++b){
    if (!g_dirty[b]) continue;
    int at = b << 10;
    land_unpack(b, b + 1);
    for (int i = at; i < at + 1024; ++i){
      g_flow[i] = 0;
      g_loose[i] = 0;
      g_from[i] = 0;
      g_damp[i] = 0;
      g_rising[i] = 0;
    }
    g_dirty[b] = 0;
    int x = (b & 63) << 5, y = (b >> 6) << 5;
    land_changed(x, y, x + 31, y + 31);
  }
}

void course_restore(void){
  land_restore();
  kept_land = 0;
  game_begin();
  me.cut = 1;
}

/* The land of the free flight, as we have left it. */
static void free_land(void){
  st.stage = 1;
  land_restore();
  save_land_read();
  kept_land = 1;
  game_begin();
  save_land_wake();
  game_place(M(1000), M(3300), M(80), DEGREES(45));
  free_open();
}

/* Leave the mission, the race, the flight. */
static void leave(void){
  if (kept_land) save_land_beat(1);
  if (mission.number) mission_shut();
  if (race_active()) race_shut();
  me.leads = 0;
  g_mode = MODE_TITLE;
  st.stage = 0;
  course_restore();
  game_place(M(1100), M(3350), M(120), DEGREES(40));
}

int course_open(void){
  menu_settings_load();
  save_new();
  if (save_read()) save_new();
  save_land_look();
  missions_introduce();
  st.stage = 0;
  course_land();
  game_begin();
  game_place(M(1100), M(3350), M(120), DEGREES(40));
  menu_open(PAGE_TITLE);
  return 0;
}

/* Straight into a mission, without its page. */
void course_mission(int number){
  g_mode = MODE_WAR;
  mission_begin(number);
}

int course_beat(struct Input* in){
  if (menu_page()){
    ++g_beats;
    int what = menu_beat(in);
    if (what == MENU_LEAVES) return 0;
    if (what == MENU_MISSION) course_mission(menu_choice());
    else if (what == MENU_RACE){
      int race = menu_choice();
      if (mission.number) mission_shut();
      g_mode = MODE_RACE;
      if (menu_trial()) race_trial(race / 4, race % 4, menu_speed());
      else race_begin(race / 4, race % 4, menu_speed());
    } else if (what == MENU_DAY){
      if (race_active()) race_shut();
      g_mode = MODE_DAY;
      mission_begin(25);
    } else if (what == MENU_FREE){
      g_mode = MODE_FREE;
      free_land();
    } else if (what == MENU_BACK) leave();
    else if (what == MENU_END){
      if (mission.number) mission_shut();
      ending_open();
    }
    return 1;
  }
  if (g_mode == MODE_END){
    ending_beat(in);
    game_beat(in);
    if (ending_over()){
      leave();
      menu_open(PAGE_TITLE);
    }
    return 1;
  }
  if (in->pressed & IN_MENU){
    menu_open(PAGE_PAUSE);
    return 1;
  }
  game_beat(in);
  if (g_mode == MODE_FREE) free_beat();
  if (g_mode == MODE_WAR && mission_ended()) menu_open(PAGE_RESULT);
  if (g_mode == MODE_DAY && mission_ended()) menu_open(PAGE_DAY);
  /* After the line one flies on for a moment. */
  static int after;
  if (g_mode != MODE_RACE || !race_over(NULL)) after = 0;
  else if (++after == 170) menu_open(PAGE_FINISH);
  if (kept_land) save_land_beat(0);
  if (g_keep && !scene_runs()){
    g_keep = 0;
    save_write();
  }
  return 1;
}

/* The flight or the place behind a page, then the film at the end, then the page. */
void course_draw(struct Frame* f){
  game_draw(f);
  if (g_mode == MODE_END && !menu_page()) ending_draw(f);
  if (menu_page()) f->effort_most = 1;
  menu_draw(f);
}

void course_shut(void){
  if (kept_land) save_land_beat(1);
  save_write();
}
