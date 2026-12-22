/* Putting pictures together; see view.h. */
#include "../crt/sys.h"
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "audio.h"
#include "render.h"
#include "crew.h"
#include "world.h"
#include "things.h"
#include "tool.h"
#include "hud.h"
#include "game.h"
#include "view.h"

#define MARKS 3                      /* marks on the walls repainted per picture */

static int last;                     /* refresh the last picture was made for */
static int shades[MAX_SHADES][5];
static int nshades;

int view_ticks(void){
  int now = get_vga_frame_counter();
  int n = fx_clamp(now - last, 1, 4);
  last = now;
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

/* Fill in a display list and hand it over. */
static void send(int* pos, int yaw, int pitch, int roll, int player){
  struct Eye e;
  struct Frame* f = crew_frame();
  scene_eye(&e, pos[0], pos[1], pos[2], yaw, pitch, roll);
  scene_build(f, &e);
  things_draw(f, player);
  tool_show(f, player);
  f->nshades = nshades;
  for (int i = 0; i < nshades; i++) for (int k = 0; k < 5; k++) f->shade[i][k] = shades[i][k];
  nshades = 0;
  if (surf_signals(w.signal, 0)){
    crew_wait();
    surf_signals(w.signal, MARKS);
  }
  crew_draw();
  hud_follow();
  audio_turn();
  heed();
}

void view_player(void){
  int pos[3];
  int yaw;
  int pitch;
  int roll;
  world_camera(pos, &yaw, &pitch, &roll);
  send(pos, yaw, pitch, roll, 1);
}

void view_camera(int* pos, int yaw, int pitch, int roll){ send(pos, yaw, pitch, roll, 0); }
