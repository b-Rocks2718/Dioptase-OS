/* Putting pictures together; see view.h. */
#include "../crt/sys.h"
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "audio.h"
#include "render.h"
#include "scene.h"
#include "crew.h"
#include "world.h"
#include "things.h"
#include "tool.h"
#include "hud.h"
#include "game.h"
#include "view.h"

#define MARKS 3                      /* marks on the walls repainted per picture */

int view_time;

static int last;                     /* refresh the last picture was made for */
static int shades[MAX_SHADES][5];
static int nshades;
static int split;

int view_ticks(void){
  int now = get_vga_frame_counter();
  int n = fx_clamp(now - last, 1, 4);
  last = now;
  view_time += n;
  return n;
}

/* After Ctrl-C the program ends here, wherever in the game that is: nothing
 * goes on for long without a picture or a wait for the next refresh. */
static void heed(void){
  if (!plat_interrupted) return;
  game_close();
  exit(1);
}

int view_wait(void){
  while ((int)get_vga_frame_counter() == last) sleep(2);
  heed();
  return view_ticks();
}

void view_rest(void){ last = get_vga_frame_counter(); }

void view_shade(int col, int row, int cols, int rows, int times){
  if (nshades == MAX_SHADES) return;
  int* s = shades[nshades++];
  /* A cell of 8 x 8 on the screen is 4 x 4 of the picture's pixels. */
  s[0] = fx_clamp(col * 4, 0, SCR_W);
  s[1] = fx_clamp(row * 4, 0, SCR_H);
  s[2] = fx_clamp((col + cols) * 4, 0, SCR_W);
  s[3] = fx_clamp((row + rows) * 4, 0, SCR_H);
  s[4] = times;
}

void view_split(int by){ split = by; }

/* Repaint marks on the walls that can be seen and whose signals have changed. */
static void follow_signals(struct Frame* f){
  int seen = 0;
  for (int v = 0; v < f->nviews; v++) seen |= 1 << seen_views[v].slot;
  for (int k = 0; k < SLOTS; k++){
    if (!((seen >> k) & 1) || crew_painting() == k || !surf_signals(k, worlds[k].signal, 0)) continue;
    crew_wait();
    surf_signals(k, worlds[k].signal, MARKS);
  }
}

/* Add what the other one sees, while there are two. */
static void add_other(struct Frame* f){
  struct Eye e;
  int pos[3];
  int up;
  int yaw;
  int pitch;
  int roll;
  if (nyou < 2) return;
  world_camera(1 - eyes, pos, &up, &yaw, &pitch, &roll);
  scene_eye(&e, pos, up, yaw, pitch, roll);
  scene_inset(f, &e);
  f->other = you[1 - eyes].number;
}

/* Fill in a display list and hand it over. tool: the player's own view. */
static void send(int* pos, int up, int yaw, int pitch, int roll, int people, int tool){
  struct Eye e;
  struct Frame* f = crew_frame();
  scene_sky(sky_ticks);
  scene_eye(&e, pos, up, yaw, pitch, roll);
  scene_build(f, &e);
  if (tool) add_other(f);
  things_draw(f, people);
  tool_show(f, tool);
  f->nshades = nshades;
  f->split = split;
  split = 0;
  for (int i = 0; i < nshades; i++) for (int k = 0; k < 5; k++) f->shade[i][k] = shades[i][k];
  nshades = 0;
  follow_signals(f);
  crew_draw();
  hud_follow();
  audio_turn();
  heed();
}

void view_player(void){
  int pos[3];
  int up;
  int yaw;
  int pitch;
  int roll;
  world_camera(eyes, pos, &up, &yaw, &pitch, &roll);
  send(pos, up, yaw, pitch, roll, 1, 1);
}

void view_camera(int* pos, int yaw, int pitch, int roll, int people){ send(pos, 4, yaw, pitch, roll, people, 0); }
