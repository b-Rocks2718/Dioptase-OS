/* A body of liquid darkness: drops that hang together, and flow from one shape
 * into the next. See stratum7_last.h. Main process. */
#include "num.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "stratum7_last.h"

struct Drop drops[DROPS];
int drops_edge = COLD_EDGE;

#define DARK_MOST 54                 /* skin_most */
void drops_open(void){
  skin_open();
  skin_most = DARK_MOST;
}

void drops_bleed(int x, int y, int count, int speed){
  spark_burst(SPARK_DUST, x, y, count, speed, 0, -80, 34, skin_mix(20, 34, 48, 0), 2);
  spark_burst(SPARK_GLINT, x, y, count / 3, speed / 2, 0, -40, 20, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
}

/* A light that comes over the edge of the body: that of the fire which has just hit it, or Wick's own, if he is close. It
 * is the same all around it, for the discs of a sheet that are one below the other share their colours (skin_disc). */
#define GLOWS 12                     /* ticks */
static int glow;                     /* of them that are left, */
static int glow_hue;                 /* and the colour */
#define SHINES_ON 90                 /* cells, across and up and down together, from him to a drop that is close */
#define NEARS 24                     /* ticks until all of his light is there */
static int nears;

void drops_glow(int hue){
  glow = GLOWS;
  glow_hue = hue;
}

/* One tick of that light. */
static void tick_light(void){
  int close = 0;
  if (glow) glow--;
  for (int i = 0; i < DROPS && !close; i++) close = num_abs(drops[i].x - wick.x) + num_abs(drops[i].y - wick.y) - drops[i].r < SHINES_ON << 8;
  nears = num_toward(nears, close ? NEARS : 0, 1);
}

/* The colour of the edge in the next picture. */
static int edge_now(void){
  if (glow) return SKIN_FIRE(glow_hue, 3 + glow / 4);
  return drops_edge != COLD_EDGE || nears < NEARS / 3 ? drops_edge : SKIN_FIRE(saved.hue, nears * 3 / NEARS);
}

void drops_from(struct Hero* h){
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    int nx;
    int ny;
    hero_spine(h, i / 3, &d->x, &d->y, &nx, &ny);
    d->x += num_spread(500);
    d->y += num_spread(500);
    d->vx = num_spread(300);
    d->vy = num_spread(300);
    d->r = 700;
    d->to_x = d->x;
    d->to_y = d->y;
    d->to_r = 900;
  }
}

/* Each is drawn to its place like a weight on a spring, without swinging back. One
 * in four is slower than the others, and trails behind. */
void drops_flow(int vx, int vy, int stiff){
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    int part = stiff > 2 ? 3 : stiff == 2 ? (i & 3 ? 5 : 6) : 6 + (i & 1);
    int slows = stiff > 2 ? 1 : 2;
    d->vx += (d->to_x - d->x >> part) - (d->vx - vx >> slows);
    d->vy += (d->to_y - d->y >> part) - (d->vy - vy >> slows);
    d->x += d->vx;
    d->y += d->vy;
    d->r += (d->to_r - d->r) / 9;
  }
  tick_light();
}

/* Which of them lie at the top of the body, so that light from above glides over
 * them: a few are looked at in every picture. */
#define LOOKS 9
static unsigned char bare[DROPS];
static int looked;
static void look_for_bare(void){
  for (int n = 0; n < LOOKS; n++){
    looked = (looked + 1) % DROPS;
    struct Drop* d = &drops[looked];
    int x = d->x - d->r / 3;
    int y = d->y - d->r;
    int in = d->r < 700;
    for (int i = 0; i < DROPS && !in; i++) in = i != looked && num_abs(drops[i].x - x) < drops[i].r * 3 / 4 && num_abs(drops[i].y - y) < drops[i].r * 3 / 4;
    bare[looked] = !in;
  }
}

/* Which hang together by a strand, by twos, until they have been drawn. */
#define TIES 24
static unsigned char tied[48];
static int ties;
void drops_tie(int a, int b){
  if (ties >= TIES) return;
  tied[ties * 2] = a;
  tied[ties * 2 + 1] = b;
  ties++;
}

/* A strand is thinnest in the middle. */
static void draw_tie(struct Drop* a, struct Drop* b, int edge){
  int r = num_min(a->r, b->r) * 3 / 5;
  int dx = b->x - a->x;
  int dy = b->y - a->y;
  int far = num_abs(dx) + num_abs(dy);
  if (r < 260 || far > 40 << 8 || !game_near(a->x, a->y, 40)) return;
  int n = far / r + 1;
  for (int k = 1; k < n; k++){
    int waist = r * (num_abs(2 * k - n) + n) / (2 * n);
    int x = a->x + dx * k / n;
    int y = a->y + dy * k / n;
    skin_disc(DISC_EDGE, x, y, waist + 220, edge);
    skin_disc(DISC_INSIDE, x, y + 100, waist - 40, C_INK);
  }
}

/* Larger in the colour of the edge, then the dark inside, a little lower: the
 * edge is thicker where light would come from. Then what glides over it. */
void drops_draw(int flash){
  int edge = edge_now();
  look_for_bare();
  skin_open();
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    int r = d->r;
    if (r < 150 || !game_near(d->x, d->y, 24)) continue;
    skin_disc(DISC_EDGE, d->x, d->y, r + 220, edge);
    skin_disc(DISC_INSIDE, d->x, d->y + 150, r - 60, C_INK);
    if (!bare[i] || r < 700) continue;
    for (int k = 0; k <= 6; k++) skin_disc(DISC_GLITTER, d->x - r * 5 / 8 + r * 17 * k / 240, d->y - r / 4 - r * 3 * k / 48, r / 11 + r * k / 200, edge + 1);
  }
  for (int i = 0; i < ties; i++) draw_tie(&drops[tied[i * 2]], &drops[tied[i * 2 + 1]], edge);
  ties = 0;
  skin_close(flash);
}

int drops_touch(int x, int y, int r){
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    int all = d->r + r;
    if (num_abs(d->x - x) > all || num_abs(d->y - y) > all || d->r < 400) continue;
    int dx = d->x - x >> 4;
    int dy = d->y - y >> 4;
    if (dx * dx + dy * dy < (all >> 4) * (all >> 4)) return i + 1;
  }
  return 0;
}
