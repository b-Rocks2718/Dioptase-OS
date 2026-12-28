/* What our plane leaves in the air: two trails of light from the tips of its wings, faint when it flies straight, bright and
 * long in a turn and with boost; smoke when little of its hull is left.
 *
 * The wind is shown by some thirty points that are carried by it round about us and leave a short line behind: where the
 * land turns the air upwards one sees it go up. */
#include "ribbon.h"
#include "spark.h"
#include "blast.h"

#define POINTS 13                    /* of a trail, one every second beat */
static int trail[2][39];             /* POINTS * 3 places, the newest first */
static short bright[POINTS];         /* how bright it was there, 0..16 */
static int smoke;                    /* the trail of smoke, 0: none */
static short colours[8] = {0x23D, 0xC72, 0x2CF, 0xEEF, 0x5B4, 0xA4A, 0x28F, 0xBB3};

int ribbon_colour(int i){ return colours[i & 7]; }

/* The tip of a wing. */
static void tip(int side, int* at){
  int ahead[3], right[3], up[3];
  struct Bird* b = &me.bird;
  bird_axes(b, ahead, right, up);
  int half = side ? CM(690) : -CM(690);
  at[0] = b->x - BYDIR(CM(260), ahead[0]) + BYDIR(half, right[0]);
  at[1] = b->y - BYDIR(CM(260), ahead[1]) + BYDIR(half, right[1]);
  at[2] = b->z - BYDIR(CM(260), ahead[2]) + BYDIR(half, right[2]);
}

void ribbons_open(void){
  for (int s = 0; s < 2; ++s){
    int at[3];
    tip(s, at);
    for (int i = 0; i < POINTS * 3; ++i) trail[s][i] = at[i % 3];
  }
  for (int i = 0; i < POINTS; ++i) bright[i] = 0;
  if (smoke) trail_end(smoke);
  smoke = 0;
}

/* The ends of both wings leave a trail, brighter in bends and with boost; with little hull we smoke. */
void ribbons_beat(void){
  struct Bird* b = &me.bird;
  if (g_ticks & 1){
    for (int s = 0; s < 2; ++s) for (int i = POINTS * 3 - 1; i >= 3; --i) trail[s][i] = trail[s][i - 3];
    for (int i = POINTS - 1; i; --i) bright[i] = bright[i - 1];
    bright[0] = (short)fx_clamp(2 + fx_abs(b->turning) / 330 + (b->pushing ? 7 : 0) + (b->extra ? 4 : 0) + (b->rolling ? 6 : 0) - (b->under ? 16 : 0), 0, 15);
  }
  for (int s = 0; s < 2; ++s) tip(s, trail[s]);
  /* Little is left of the hull. */
  if (me.hull < 34 && me.hull > 0 && !b->under){
    if (!smoke) smoke = trail_new(TRAIL_SMOKE);
    if (g_ticks % 3 == 0 && smoke && !trail_point(smoke, b->x, b->y, b->z)) smoke = 0;
  } else if (smoke){
    trail_end(smoke);
    smoke = 0;
  }
}

/* A third of the hull has gone: pieces fly. */
void ribbon_torn(void){
  struct Bird* b = &me.bird;
  spark_burst(b->x, b->y, b->z, PER_BEAT(1900), 12, 60, 110, 0x767, SPARK_GRAIN);
  fx_burst(BLAST_SMALL, b->x, b->y, b->z, BYDIR(b->speed, b->nose_x), BYDIR(b->speed, b->nose_y), 0);
}

void ribbons_draw(struct Frame* f){
  for (int s = 0; s < 2; ++s) for (int i = 1; i < POINTS; ++i){
    /* The farther behind, the fainter. */
    int light = (bright[i] + bright[i - 1]) * (POINTS - i) / (POINTS * 2);
    if (light < 1) continue;
    struct Stroke* t = stroke_add(f, trail[s] + i * 3 - 3, trail[s] + i * 3, 26 - i, 25 - i, 0xFE9, STROKE_LIGHT);
    t->thin = (unsigned char)(16 - light);
  }
}

/* ---- The lines of the wind ---- */

#define STREAKS 34
/* A line of air: where it is and was, 16.16 m. */
struct Streak {
  int at[3];
  int was[3];
  int left;                          /* beats */
};
static struct Streak streak[STREAKS];

void streaks_beat(void){
  struct Bird* b = &me.bird;
  for (int i = 0; i < STREAKS; ++i){
    struct Streak* s = &streak[i];
    if (s->left <= 0){
      /* Somewhere before us, at any height that matters. */
      int far = M(30) + spark_random(M(150)), side = spark_about(M(110));
      s->at[0] = b->x + BYDIR(far, fx_cos(b->yaw)) + BYDIR(side, fx_sin(b->yaw));
      s->at[1] = b->y + BYDIR(far, fx_sin(b->yaw)) - BYDIR(side, fx_cos(b->yaw));
      int floor = land_surface(s->at[0], s->at[1]);
      s->at[2] = fx_max(floor + M(3), b->z - M(40) + spark_random(M(80)));
      for (int k = 0; k < 3; ++k) s->was[k] = s->at[k];
      s->left = 50 + spark_random(60);
      continue;
    }
    --s->left;
    if ((g_ticks + i) & 3) continue;
    int air[3];
    wind_at(s->at[0], s->at[1], s->at[2], air);
    /* Twice as fast as it is, so that one sees it; four beats at once. */
    for (int k = 0; k < 3; ++k){
      s->was[k] += (s->at[k] - s->was[k]) >> 2;
      s->at[k] += air[k] / 7;
    }
  }
}

/* Air that rushes past us, as short lines. */
void streaks_draw(struct Frame* f){
  for (int i = 0; i < STREAKS; ++i){
    struct Streak* s = &streak[i];
    if (s->left <= 0) continue;
    struct Stroke* t = stroke_add(f, s->was, s->at, 2, 9, 0xFFF, STROKE_COVERS);
    t->thin = (unsigned char)(s->left < 16 ? 15 - s->left / 3 : 10);
  }
}
