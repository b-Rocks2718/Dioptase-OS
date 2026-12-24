/* Salts and specials that hang over things; see sign.h. Main process. */
#include "plat.h"
#include "num.h"
#include "scene.h"
#include "hud.h"
#include "game.h"
#include "strata.h"
#include "sign.h"

#define SIGN_HALF 16                 /* screen pixels: half of an icon */
#define SIGN_BOB 4                   /* as a shift: it floats up and down by a cell */

/* A salt or a special that somebody asks for in this picture. */
struct Sign {
  int x;                             /* 1/256 cells: its middle */
  int y;
  int what;                          /* as in game_wants */
  int far;                           /* cells to Wick */
};
static struct Sign signs[OVER_ICONS];
static int sign_count;

void sign_clear(void){ sign_count = 0; }

/* So many there can be: a stratum with something of its own beside the lamps has one place less. */
static int places(void){ return strata[play.stratum].status ? OVER_ICONS - 1 : OVER_ICONS; }

void sign_show(int x, int y, int what){
  int at = sign_count;
  int far = num_length(num_clamp(x - wick.x >> 8, -4000, 4000), num_clamp(y - wick.y >> 8, -4000, 4000));
  if (!game_near(x, y, 0)) return;
  if (at < places()) sign_count++;
  else {
    at = 0;
    for (int i = 1; i < places(); i++) if (signs[i].far > signs[at].far) at = i;
    if (signs[at].far <= far) return;
  }
  struct Sign* s = &signs[at];
  s->x = x;
  s->y = y + (num_sin(play.time * 16 + (x >> 6)) >> SIGN_BOB);
  s->what = what;
  s->far = far;
}

void sign_draw(void){
  for (int i = 0; i < sign_count; i++)
    hud_icon(OVER_ICON + OVER_ICONS - 1 - i, game_want_icon(signs[i].what), ((signs[i].x >> 8) - scene->view.x) * 2 - SIGN_HALF, ((signs[i].y >> 8) - scene->view.y) * 2 - SIGN_HALF);
}
