/*
 * Host previews of the interface: every screen's layout (../hud.c) drawn
 * over a rendered view and written as an image of the whole 320 x 240
 * display, so the layouts can be looked at and adjusted without booting
 * the emulator.
 */
#include <stdio.h>
#include <string.h>

#include "../hud.h"

/* The display under the view: the bar's rows of the framebuffer. */
static unsigned short screen[320 * 240];
/* The picture of the view the interface is drawn over. */
static unsigned short view[VIEW_H * VIEW_W];
static struct UiList view_list;

/* Write the display as a PPM: the view from `view`, the rest from
 * `screen`. */
static void write_display(const char* outdir, const char* name){
  char path[512];
  snprintf(path, sizeof path, "%s/%s.ppm", outdir, name);
  FILE* f = fopen(path, "wb");
  if (f == NULL){
    fprintf(stderr, "geode_host: cannot write %s\n", path);
    return;
  }
  fprintf(f, "P6\n320 240\n255\n");
  for (int y = 0; y < 240; ++y){
    for (int x = 0; x < 320; ++x){
      unsigned p = y < VIEW_H ? view[y * VIEW_W + x] : screen[y * 320 + x];
      unsigned char rgb[3] = {(p & 15) * 17, ((p >> 4) & 15) * 17, ((p >> 8) & 15) * 17};
      fwrite(rgb, 1, 3, f);
    }
  }
  fclose(f);
}

/* Draw the view list over the picture in two bands, as the two presenting
 * processes do. */
static void overlay(void){
  ui_draw(&view_list, UI_VIEW, 0, VIEW_H / 2);
  ui_draw(&view_list, UI_VIEW, VIEW_H / 2, VIEW_H);
}

/* Point the screen surface at this file's stand-in for the framebuffer. */
void ui_preview_begin(void){
  for (int i = 0; i < 320 * 240; ++i) screen[i] = UI_BAR;
  ui_set_screen(screen, 236);
  ui_set_view(view);
}

/* One preview per screen. `render_view(n, out)` draws view n of the island
 * into the picture `out`. */
void ui_preview(const char* outdir, void (*draw_view)(int n, unsigned short* out)){
  struct BarPlay bar;
  static unsigned char slots[HOTBAR_SLOTS] = {
    BLOCK_GRASS, BLOCK_STONE, BLOCK_PLANKS, BLOCK_GLASS, BLOCK_LANTERN, BLOCK_SWITCH, BLOCK_WIRE, BLOCK_LAMP,
    BLOCK_BLAST
  };
  memcpy(bar.hotbar, slots, sizeof slots);
  bar.selected = 2;
  bar.minutes = 7 * 60 + 32;
  bar.x = 115;
  bar.y = 38;
  bar.z = 115;
  bar.fps = 31;
  bar.flying = 0;
  bar.show_position = 1;
  bar.show_fps = 1;

  struct HudTitle title = {TITLE_EXPLORE, 1, 1, NULL};
  draw_view(0, view);
  ui_begin(&view_list, 0);
  hud_title(&title);
  overlay();
  hud_bar_menu(BAR_KEYS_TITLE, 22);
  write_display(outdir, "ui_title");

  title.selected = TITLE_NEW;
  title.has_save = 0;
  title.seed = 48213;
  title.note = "Unsaved changes will be lost. Press ENTER again.";
  draw_view(1, view);
  ui_begin(&view_list, 244);
  hud_title(&title);
  overlay();
  write_display(outdir, "ui_title_confirm");

  /* The loading screen's backdrop, as main.c sets it up. */
  tables_set_time(12500);
  tables_set_sky(tables_build_view(0, 322));
  render_sky(view);
  tables_set_time(6000);
  ui_begin(&view_list, 0);
  hud_loading(42, "Carving caves", "Tip: right click a switch to flip it.");
  overlay();
  hud_bar_blank();
  write_display(outdir, "ui_loading");

  struct HudPlay play;
  memset(&play, 0, sizeof play);
  play.aim_row = VIEW_H / 2;
  play.found[0] = 1;
  play.found[3] = 1;
  play.waypoint = WAY_HERE;
  play.way_x = 214;
  play.way_y = 126;
  play.way_distance = 33;
  draw_view(2, view);
  ui_begin(&view_list, 0);
  hud_play(&play);
  overlay();
  hud_bar_play(&bar);
  write_display(outdir, "ui_play");

  play.waypoint = WAY_LEFT;
  play.way_x = 8;
  play.way_y = 104;
  play.way_distance = 127;
  play.toast = "A geode! The crystals hum around you.";
  play.toast_color = UI_TEAL;
  play.block_name = "stone brick";
  bar.selected = 7;
  bar.flying = 1;
  bar.minutes = 21 * 60 + 5;
  bar.fps = 9;
  draw_view(3, view);
  ui_begin(&view_list, 0);
  hud_play(&play);
  overlay();
  hud_bar_play(&bar);
  write_display(outdir, "ui_play_toast");

  play.waypoint = WAY_DOWN;
  play.way_x = 160;
  play.way_y = 196;
  play.way_over = 1;
  play.way_below = 14;
  play.toast = NULL;
  play.block_name = NULL;
  play.underwater = 1;
  play.waypoint = WAY_NONE;
  draw_view(6, view);
  ui_begin(&view_list, 0);
  hud_play(&play);
  overlay();
  write_display(outdir, "ui_play_water");
  draw_view(7, view);
  ui_begin(&view_list, 0);
  hud_play(&play);
  overlay();
  write_display(outdir, "ui_play_water_along");
  play.waypoint = WAY_DOWN;

  static unsigned char all[41];
  for (int i = 0; i < 41; ++i) all[i] = (unsigned char)(i < 40 ? i + 1 : 41 + i - 39);
  struct HudPicker picker = {all, 41, 10, "Leaves", 2};
  draw_view(3, view);
  ui_begin(&view_list, 0);
  hud_picker(&picker);
  overlay();
  write_display(outdir, "ui_picker");

  play.underwater = 0;
  play.waypoint = WAY_HERE;
  play.way_x = 60;
  play.way_y = 90;
  play.way_over = 0;
  play.way_distance = 12;
  play.prompt = "Right click: flip the switch";
  draw_view(2, view);
  ui_begin(&view_list, 0);
  hud_play(&play);
  overlay();
  write_display(outdir, "ui_prompt");

  /* Aiming as far down as the aim goes, which puts the crosshair at the
   * foot of the view among everything else that can be there: standing over
   * a geode, on a switch, with a block just chosen. */
  play.waypoint = WAY_DOWN;
  play.way_x = 160;
  play.way_y = 176;
  play.way_over = 1;
  play.way_below = 14;
  play.block_name = "Stone brick";
  play.aim_row = 200;
  draw_view(4, view);
  ui_begin(&view_list, 0);
  hud_play(&play);
  overlay();
  write_display(outdir, "ui_aim_down");

  /* And as far up, where a message is. */
  play.waypoint = WAY_NONE;
  play.block_name = NULL;
  play.toast = "A geode! The crystals hum around you.";
  play.toast_color = UI_TEAL;
  play.aim_row = 7;
  draw_view(5, view);
  ui_begin(&view_list, 0);
  hud_play(&play);
  overlay();
  write_display(outdir, "ui_aim_up");

  struct HudPause pause = {PAUSE_SAVE, "Game saved.", UI_GREEN};
  draw_view(2, view);
  ui_begin(&view_list, 0);
  hud_pause(&pause);
  overlay();
  hud_bar_menu(BAR_KEYS_PAUSE, -1);
  write_display(outdir, "ui_pause");

  /* The settings, as settings.c describes them at their defaults, with the
   * cursor on a slider and then on a choice. */
  static char* labels[9] = {
    "Mouse sensitivity", "Mouse up and down", "Arrow key look speed", "Music volume", "Sound volume",
    "Day length", "Frame rate", "Coordinates", "Geode marker"
  };
  static const int slider_max[9] = {19, 0, 9, 10, 10, 0, 0, 0, 0};
  static const int slider_value[9] = {9, 0, 4, 10, 7, 0, 0, 0, 0};
  static char* words[9] = {NULL, "Normal", NULL, NULL, NULL, "10 minutes", "Shown", "Shown", "Hidden"};
  struct HudSettings set;
  memset(&set, 0, sizeof set);
  set.count = 10;
  for (int i = 0; i < 9; ++i){
    set.row[i].label = labels[i];
    set.row[i].kind = words[i] == NULL ? SETTING_SLIDER : SETTING_CHOICE;
    set.row[i].value = slider_value[i];
    set.row[i].max = slider_max[i];
    set.row[i].number = slider_value[i] + (i == 0 || i == 2 ? 1 : 0);
    set.row[i].text = words[i];
  }
  set.row[9].label = "Back";
  set.row[9].kind = SETTING_ACTION;
  set.selected = 0;
  set.hint = "How far the view turns as the mouse moves.";
  set.hint_color = UI_GREY;
  draw_view(0, view);
  ui_begin(&view_list, 0);
  hud_settings(&set);
  overlay();
  hud_bar_menu(BAR_KEYS_SETTINGS, 22);
  write_display(outdir, "ui_settings");

  set.selected = 5;
  set.hint = "How long the sun takes to come round again.";
  draw_view(2, view);
  ui_begin(&view_list, 0);
  hud_settings(&set);
  overlay();
  hud_bar_menu(BAR_KEYS_SETTINGS, -1);
  write_display(outdir, "ui_settings_choice");
}
