/* What moves on the tracks of the Grand Prix: each track that has something of the kind keeps it in a file of its own,
 * gp_NAME.c, with three functions, and is entered here by the name of its road file. `open` is called when the race is set
 * up, `beat` once a beat from the countdown on, after all cars have moved, `draw` when a picture is put together. */
#include "../crt/string.h"
#include "gp.h"
#include "gp_moves.h"

/* Whether the track that is open is this one, by its file without gp_. */
static int is(char* name){ return streq(g_tracks[g_lap.track].file + 3, name); }

short g_hold[RACERS];

int moves_round_eye(struct Frame* f, struct FigureDraw* d, int half, int wide, int high){
  struct Camera* c = &f->scene.cam;
  int x = c->x - d->x, y = c->y - d->y, z = c->z - d->z;
  int near = CM(220);                /* so near before it one sees nothing else either */
  if (fx_abs(x) > M(30) || fx_abs(y) > M(30) || fx_abs(z) > M(30) || d != &f->figure[f->figures - 1]) return 0;
  int ahead = BYDIR(x, d->ahead[0]) + BYDIR(y, d->ahead[1]) + BYDIR(z, d->ahead[2]);
  int aside = BYDIR(x, d->right[0]) + BYDIR(y, d->right[1]) + BYDIR(z, d->right[2]);
  int up = BYDIR(x, d->up[0]) + BYDIR(y, d->up[1]) + BYDIR(z, d->up[2]);
  if (fx_abs(ahead) > half + near || fx_abs(aside) > wide + near || up < -near || up > high + near) return 0;
  f->figures -= 1;
  return 1;
}

void moves_open(void){
  for (int i = 0; i < RACERS; ++i) g_hold[i] = 256;
  zones_open();
  if (is("corniche")) corniche_open();
  if (is("harbour")) harbour_show_open();
  if (is("salt")) salt_show_open();
  if (is("eleven")) eleven_open();
  if (is("spiral")) spiral_open();
  if (is("drowned")) drowned_open();
  if (is("hotel")) hotel_open();
  if (is("gondola")) gondola_open();
  if (is("signal")) signal_open();
  if (is("ferry")) ferry_open();
  if (is("docks")) docks_open();
  if (is("rain")) rain_open();
  if (is("mile")) mile_open();
  if (is("ice")) ice_open();
  if (is("pipes")) pipes_open();
  if (is("night")) night_lap_open();
}

/* The zones first: what the track itself says about one of its pieces counts more. */
void moves_beat(void){
  zones_beat();
  if (is("corniche")) corniche_beat();
  if (is("harbour")) harbour_show_beat();
  if (is("salt")) salt_show_beat();
  if (is("eleven")) eleven_beat();
  if (is("spiral")) spiral_beat();
  if (is("drowned")) drowned_beat();
  if (is("hotel")) hotel_beat();
  if (is("gondola")) gondola_beat();
  if (is("signal")) signal_beat();
  if (is("ferry")) ferry_beat();
  if (is("docks")) docks_beat();
  if (is("rain")) rain_beat();
  if (is("mile")) mile_beat();
  if (is("ice")) ice_beat();
  if (is("pipes")) pipes_beat();
  if (is("night")) night_lap_beat();
}

void moves_draw(struct Frame* f){
  if (is("corniche")) corniche_draw(f);
  if (is("harbour")) harbour_show_draw(f);
  if (is("salt")) salt_show_draw(f);
  if (is("eleven")) eleven_draw(f);
  if (is("spiral")) spiral_draw(f);
  if (is("drowned")) drowned_draw(f);
  if (is("hotel")) hotel_draw(f);
  if (is("gondola")) gondola_draw(f);
  if (is("signal")) signal_draw(f);
  if (is("ferry")) ferry_draw(f);
  if (is("docks")) docks_draw(f);
  if (is("rain")) rain_draw(f);
  if (is("mile")) mile_draw(f);
  if (is("ice")) ice_draw(f);
  if (is("pipes")) pipes_draw(f);
  if (is("night")) night_lap_draw(f);
}
