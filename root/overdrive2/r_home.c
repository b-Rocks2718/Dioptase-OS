/* The last road (region.h): the lane between the hedges, the open gate, a lamp over a garage door. It is the
 * coast's own lane at dawn, driven the other way. Here everything that the night has punished is right: to
 * let go, to brake, to stand. */
#include "region.h"
#include "ending.h"
#include "figures.h"

static int lane;                     /* its two edges */
static int upper;
static int layers;                   /* of the music that are still there */

/* One has come in: everything of our own as it is at the beginning. */
void home_open(void){
  lane = region_edge("Lane.1");
  upper = region_edge("Lane.0");
  layers = 31;
  traffic_clear(0);
  g_station_ago = 0;
  radio_hush();
  radio_tell("home");
}

/* Once a beat, after everybody has moved. */
void home_beat(void){
  struct Car* c = &me.car;
  /* Whoever turns round and drives down to the sea begins the night again. */
  if (c->at.edge != lane && c->at.edge != upper){
    game_leave(REGION_COAST, 0);
    return;
  }
  g_station_ago = 0;                 /* nobody hurries us here */
  /* The voices of the piece leave one after the other, the nearer one comes. */
  int left = c->at.edge == upper ? c->at.along >> 16 : 400;
  int want = left > 260 ? 31 : left > 170 ? 15 : left > 90 ? 7 : left > 40 ? 3 : 1;
  if (want < layers) layers = want;
  radio_piece(MUSIC_HOME, layers);
  c->top = left < 120 ? SPEED(12 + left / 8) : SPEED(40);
  /* Before the garage door there is nothing more. */
  if (c->at.edge == upper && left < 9){
    c->v = c->v * 15 / 16;
    if (left < 6) c->v = 0;
  }
  if (c->at.edge == upper && left < 34 && c->v < SPEED(2)) ending_begin();
}

/* Figures, glows and strokes of our own for a picture. */
void home_draw(struct Frame* f){
  /* Whoever has been a little ahead of us all night long is home already. */
  struct Spot s;
  s.edge = upper;
  s.along = M(5);
  s.across = CM(520);
  s.over = -CM(30);
  s.yaw = DEGREES(118);
  if (me.car.at.edge == upper) road_draw(f, FIG_MOPED, figure_pose(FIG_MOPED, ending_runs() ? MOPED_LOOK : MOPED_STAND), &s, MOPED_LAMP_TAIL);
}
