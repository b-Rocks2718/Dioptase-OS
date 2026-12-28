/* Who gets a beat: a page of the menu, the road map, or the game; and what follows from choosing something
 * in the title. */
#include "course.h"
#include "menu.h"
#include "map.h"
#include "save.h"
#include "rival.h"
#include "input.h"
#include "photo.h"
#include "gp_page.h"

static int begun;                    /* a night has been begun or gone on with: there is something to keep */

int course_beat(struct Input* in){
  if (menu_page()){
    game_idle();
    int what = menu_beat(in);
    if (what == MENU_STAYS) return 1;
    if (what == MENU_LEAVES) return 0;
    if (what == MENU_PRIX){
      prix_open();
      return 1;
    }
    if (what == MENU_NEW || what == MENU_GO_ON){
      begun = 1;
      return !game_begin(what == MENU_NEW);
    }
    return 1;
  }
  /* The Grand Prix has pages of its own, and no map. */
  if (prix_page()){
    if (!gp_runs() || prix_page() == PRIX_PAUSE) game_idle();
    prix_beat(in);
    return 1;
  }
  if (gp_runs()){
    prix_race(in);
    return 1;
  }
  if (map_is_open()){
    game_idle();
    map_turn(in);
    return 1;
  }
  if (in->pressed & IN_MENU){
    menu_open(PAGE_PAUSE);
    return 1;
  }
  if (in->pressed & IN_MAP && !me.scene){
    map_open();
    return 1;
  }
  game_beat(in);
  if (g_keep && !rival_duel()){
    g_keep = 0;
    save_write();
  }
  return 1;
}

void course_draw(struct Frame* f){
  game_draw(f);
  if (menu_page() || map_is_open() || prix_page()) f->effort_most = 1;
  map_draw(f);
  prix_draw(f);
  menu_draw(f);
}

int course_open(void){
  menu_settings_load();
  if (game_new()) return -1;
  save_read();
  photos_load();
  if (game_enter(st.station ? st.station_region : REGION_COAST, st.station ? -1 : 0)) return -1;
  menu_open(PAGE_TITLE);
  return 0;
}

void course_shut(void){
  if (begun) save_write();
}
