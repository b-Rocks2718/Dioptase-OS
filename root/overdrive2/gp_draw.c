/* What a race looks like (gp.h): the cars with what happens to them, and what lies on the road. */
#include "gp.h"
#include "gp_moves.h"
#include "gp_page.h"
#include "panel.h"
#include "figures.h"
#include "figure_format.h"
#include "thing.h"
#include "film.h"
#include "hud.h"
#include "icons.h"

/* Turn a figure about one of its own axes: `a` towards `b`. */
static void turned(short* a, short* b, int angle){
  int c = fx_cos(angle), s = fx_sin(angle);
  for (int k = 0; k < 3; ++k){
    int p = a[k], q = b[k];
    a[k] = (short)((p * c + q * s) >> 14);
    b[k] = (short)((q * c - p * s) >> 14);
  }
}

/* A place on somebody's road, metres in 16.16 before it, to its right and over it. */
static void beside(int* p, struct Lie* l, int ahead, int right, int up){
  p[0] = l->x + BYDIR(ahead, l->ahead[0]) + BYDIR(right, l->right[0]) + BYDIR(up, l->up[0]);
  p[1] = l->y + BYDIR(ahead, l->ahead[1]) + BYDIR(right, l->right[1]) + BYDIR(up, l->up[1]);
  p[2] = l->z + BYDIR(ahead, l->ahead[2]) + BYDIR(right, l->right[2]) + BYDIR(up, l->up[2]);
}

/* The hop, the roll of a trick, the turning after a blow: only to be seen, the car does not know of them. */
static void moved(struct FigureDraw* d, struct Racer* r){
  int up = 0, roll = 0, spin = 0;
  if (r->hop){
    int k = r->hop - 7;
    up = CM(34) - CM(34) / 49 * k * k;
  }
  if (r->trick){
    int k = fx_min(r->trick_beats, 26) * ANGLE_TURN / 26;
    if (r->trick == 2) spin = k;
    else roll = k * -r->trick;
  }
  if (r->hit){
    int gone = r->hit_whole - r->hit;
    int turns = 2 * ANGLE_TURN;
    /* Quickly at first, then it swings out. */
    int k = 256 - (256 - gone * 256 / r->hit_whole) * (256 - gone * 256 / r->hit_whole) / 256;
    spin = turns / 256 * k;
    up += CM(40) * gone / 12 * fx_max(12 - gone, 0) / 3;
  }
  int middle = roll ? CM(60) : 0;    /* it rolls about its middle, not about its wheels */
  for (int k = 0; k < 3; ++k) (&d->x)[k] += BYDIR(up + middle, d->up[k]);
  if (roll) turned(d->right, d->up, roll);
  if (spin) turned(d->ahead, d->right, spin);
  for (int k = 0; k < 3 && middle; ++k) (&d->x)[k] -= BYDIR(middle, d->up[k]);
}

/* The flames of whoever is pushed, and the colour of a drift. */
static void flames(struct Frame* f, struct Racer* r, struct FigureDraw* d){
  static short charged[4] = {0, 0xF83, 0x3AF, 0xF4B};
  struct Car* c = r->car;
  int colour = c->rushing ? 0xFB5 : c->kick > SPEED(3) ? 0x4CF : charged[c->slide ? car_stage(c) : 0];
  if (!colour) return;
  int back = CM(g_drivers[r->who].half);
  int length = CM(60) + (g_beats * 7919 + r->who * 5000 & 0x7FFF) + (c->kick ? CM(60) : 0);
  int a[3];
  int b[3];
  for (int side = -1; side <= 1; side += 2){
    for (int k = 0; k < 3; ++k){
      a[k] = (&d->x)[k] - BYDIR(back, d->ahead[k]) + BYDIR(side * CM(45), d->right[k]) + BYDIR(CM(38), d->up[k]);
      b[k] = a[k] - BYDIR(length, d->ahead[k]);
    }
    stroke_add(f, a, b, 22, dimmed(colour, 12));
    if (r->gone - g_racers[0].gone < 40 * 256) stroke_add(f, a, b, 9, 0xFFF);
  }
}

/* The wind that pulls us along in a slipstream: threads that run past our car. The others have it, too, but not to be seen. */
static void threads(struct Frame* f, struct Racer* r){
  if (r->draught < 12 || r != g_racers) return;
  int a[3];
  int b[3];
  struct Lie* l = &r->car->lie;
  int way = lap_back(&r->car->at) ? -1 : 1;
  for (int k = 0; k < 6; ++k){
    int side = (k & 1 ? CM(150) : -CM(150)) + (k * 7919 & 0x3FFF);
    int up = CM(25 + k * 26);
    int run = (g_beats * 17 + k * 71) % 100;
    beside(a, l, way * (M(9) - M(14) / 100 * run), way * side, up);
    beside(b, l, way * (M(9) - M(14) / 100 * run + CM(180)), way * side, up);
    stroke_add(f, a, b, 5, dimmed(r->draught == 90 ? 0xEFF : 0xDB9, 4 + r->draught / 9));
  }
}

/* The hook of the breakdown lorry on its rope, over whoever it has fished out. */
static void hook(struct Frame* f, struct Racer* r){
  int a[3];
  int b[3];
  beside(a, &r->car->lie, 0, 0, CM(150));
  beside(b, &r->car->lie, 0, 0, M(16));
  stroke_add(f, a, b, 5, STROKE_COVERS | 0x233);
  struct Spot s = r->car->at;
  s.over += CM(150);
  road_draw(f, FIG_CRANE_HOOK, 0, &s, 0);
}

/* The rope from one car to the one that pulls it, in pieces: a stroke has one width, and close to the eye the rope must be
 * thin, or it would be a beam. */
#define ROPE_PIECES 6
static void rope(struct Frame* f, struct Racer* r){
  int a[3];
  int b[3];
  int p[3];
  int was[3];
  struct Lie* to = &g_racers[r->tows].car->lie;
  beside(a, &r->car->lie, 0, 0, CM(60));
  beside(b, to, 0, 0, CM(60));
  int last = 0;
  for (int k = 0; k <= ROPE_PIECES; ++k){
    for (int i = 0; i < 3; ++i) p[i] = a[i] + (b[i] - a[i]) / ROPE_PIECES * k;
    int far = fx_hypot3(p[0] - f->scene.cam.x, p[1] - f->scene.cam.y, p[2] - f->scene.cam.z) / CM(1);
    if (k) stroke_add(f, was, p, fx_clamp(fx_min(far, last) / 70, 1, 9), STROKE_COVERS | 0x5AE);
    for (int i = 0; i < 3; ++i) was[i] = p[i];
    last = far;
  }
  glow_add(f, b[0], b[1], b[2], 60, 0x7DF, GLOW_ROUND, 0);
}

/* The sound of a horn as one sees it: rings that run outwards. */
static void ring(struct Frame* f, struct Racer* r){
  int p[3];
  beside(p, &r->car->lie, 0, 0, CM(70));
  for (int k = 0; k < 3; ++k){
    int age = 26 - r->horn - k * 4;
    if (age > 0) glow_add(f, p[0], p[1], p[2], 200 + age * 190, dimmed(0xFD8, 16 - age / 2), GLOW_RING, 0);
  }
}

/* A puddle that shimmers: bars across the road, narrower at its ends. */
static void puddle(struct Frame* f, struct Lie* l, int wide, int far){
  static short sheen[7] = {0x311, 0x522, 0x743, 0xA58, 0x65B, 0x43A, 0x311};
  static short rim[6] = {0x0CF, 0x0CF, 0x122, 0x0CF, 0x0CF, 0x122};
  int p[3], was[3];
  for (int k = far > M(60) ? 2 : 0; k < (far > M(60) ? 5 : 7); ++k){
    int a[3];
    int b[3];
    int half = wide * (12 - (k - 3) * (k - 3)) / 12;
    beside(a, l, CM(44) * (k - 3), -half, CM(4));
    beside(b, l, CM(44) * (k - 3), half, CM(4));
    stroke_add(f, a, b, 60, STROKE_COVERS | sheen[(k + g_beats / 16) % 7]);
  }
  /* Black on a black road nobody would see it, and what shines is taken for something good: a yellow and black rim runs
   * round it, and over it stands a red triangle that is seen from far away. */
  int step = far > M(60) ? 5 : 1;                         /* a dozen small strokes are nothing to see from there */
  for (int k = 0; k <= 10; k += step){
    int a = k * ANGLE_TURN / 10;
    beside(p, l, BYDIR(CM(165), fx_sin(a)), BYDIR(wide + CM(15), fx_cos(a)), CM(6));
    if (k) stroke_add(f, was, p, 13, STROKE_COVERS | rim[(k + g_beats / 6) % 6]);
    for (int i = 0; i < 3; ++i) was[i] = p[i];
  }
  int sign[3][3], thick = 20 + (far >> 18);
  beside(sign[0], l, 0, 0, CM(225));
  beside(sign[1], l, 0, -CM(62), CM(118));
  beside(sign[2], l, 0, CM(62), CM(118));
  for (int k = 0; k < 3; ++k) stroke_add(f, sign[k], sign[(k + 1) % 3], thick, STROKE_COVERS | (g_beats & 16 ? 0x23F : 0x01C));
  beside(p, l, 0, 0, CM(192));
  beside(was, l, 0, 0, CM(150));
  stroke_add(f, p, was, thick, STROKE_COVERS | 0xFFF);
}

/* A barrier between two cones, its lamp blinks. */
static void works(struct Frame* f, struct Spot* at, struct Lie* l){
  struct Spot s = *at;
  int p[3];
  road_draw(f, FIG_GP_WORKS, 0, &s, 0xFFFFFFFF);
  /* Two lamps that take turns, so that one of them always burns, and a white edge on the board. */
  int side = g_beats >> 3 & 1 ? 1 : -1, a[3];
  beside(p, l, 0, side * CM(105), CM(135));
  glow_add(f, p[0], p[1], p[2], 260, 0x2AF, GLOW_ROUND, 1);
  glow_add(f, p[0], p[1], p[2], 60, 0xBFF, GLOW_SMOKE, 0);
  beside(a, l, 0, -CM(120), CM(112));
  beside(p, l, 0, CM(120), CM(112));
  stroke_add(f, a, p, 8, STROKE_COVERS | 0xCDF);
}

/* What somebody drags behind his car. */
static void held(struct Frame* f, struct Racer* r){
  int p[3];
  int back = -CM(g_drivers[r->who].half + 90);
  if (lap_back(&r->car->at)) back = -back;
  if (r->item == ITEM_WORKS){
    struct Spot s = r->car->at;
    s.along += back;
    road_cross(&s);
    struct FigureDraw* d = road_draw(f, FIG_CONE, 0, &s, 0);
    if (d) d->scale = 400;
    return;
  }
  beside(p, &r->car->lie, back, 0, CM(55));
  glow_add(f, p[0], p[1], p[2], 110, r->item == ITEM_OIL ? 0x322 : 0x35F, GLOW_SMOKE, 0);
  if (r->item == ITEM_FLARE) glow_add(f, p[0], p[1], p[2], 150, 0x48F, GLOW_ROUND, 1);
}

/* Whoever is nearer to the eye than our own car and stands before the road ahead must not hide it. 0: draw him; 1: let him
 * go pale, he is between the eye and our bumper; 2: not at all, he is nearly at the eye. Beside us he may be as large as
 * he likes, as long as he leaves the middle of the picture free. */
static int in_the_way(struct Frame* f, struct Racer* r){
  struct Camera* e = &f->scene.cam;
  if (r == g_racers || me.scene || me.back > 128 || me.view == CAMERA_BONNET) return 0;
  struct Lie* l = &r->car->lie;
  struct Lie* us = &me.car.lie;
  int x = l->x - e->x, y = l->y - e->y, z = l->z - e->z;
  if (fx_abs(x) + fx_abs(y) > M(24)) return 0;
  int deep = BYDIR(x, e->ahead[0]) + BYDIR(y, e->ahead[1]) + BYDIR(z, e->ahead[2]);
  int ours = BYDIR(us->x - e->x, e->ahead[0]) + BYDIR(us->y - e->y, e->ahead[1]) + BYDIR(us->z - e->z, e->ahead[2]);
  int half = CM(r->bus ? 480 : g_drivers[r->who].half);
  if (deep > ours - M(1) || deep < -half) return 0;
  int aside = fx_abs(BYDIR(x, e->right[0]) + BYDIR(y, e->right[1]) + BYDIR(z, e->right[2]));
  int nose = fx_max(deep + half, M(1));                    /* its farther end, which reaches farthest into the picture */
  int wide = r->bus || g_drivers[r->who].heavy > 370 ? CM(135) : CM(95);
  if (aside - wide > nose * 9 / 20) return 0;
  return deep < M(5) ? 2 : 1;
}

/* An edge of light round somebody's car: along both sides, below and over the roof. */
static void edges(struct Frame* f, struct FigureDraw* d, int half){
  static short ahead[5] = {100, 40, -45, -100, 100};      /* hundredths of half its length, and centimetres up */
  static short up[5] = {62, 118, 118, 80, 62};
  int p[3], was[3];
  for (int side = -1; side <= 1; side += 2) for (int k = 0; k < 5; ++k){
    for (int i = 0; i < 3; ++i) p[i] = (&d->x)[i] + BYDIR(half / 100 * ahead[k], d->ahead[i]) + BYDIR(side * CM(k == 1 || k == 2 ? 62 : 92), d->right[i]) + BYDIR(CM(up[k]), d->up[i]);
    if (k) stroke_add(f, was, p, 6, k + g_beats / 5 & 1 ? 0xFEA : 0xFC6);
    for (int i = 0; i < 3; ++i) was[i] = p[i];
  }
}

/* Whether the lamps of another car are worth their light on the road, which costs as much to draw as the car. On a road
 * that is half bright it is a pale streak nobody misses; on a dark one the two nearest to us have it, for in a crowd the
 * light of the others falls on what these have lit already. */
#define OTHER_BEAMS 2
static int lights_road(struct Racer* r){
  if (r->dark || r == g_racers || g_hour.sky.r + g_hour.sky.g + g_hour.sky.b >= 330) return 0;
  int off = fx_abs(r->gone - g_racers[0].gone), nearer = 0;
  if (off > 60 * 256) return 0;
  for (int i = 1; i < g_prix.many; ++i) if (&g_racers[i] != r && !g_racers[i].dark && fx_abs(g_racers[i].gone - g_racers[0].gone) < off) ++nearer;
  return nearer < OTHER_BEAMS;
}

/* One car with everything that happens to it, the bus in its place while somebody drives that. Our own is drawn wherever it is,
 * the others only if they are seen and not in the way. */
static void car(struct Frame* f, struct Racer* r){
  struct Driver* w = &g_drivers[r->who];
  struct Car* c = r->car;
  struct FigureDraw* d;
  int far = fx_abs(gp_ahead(g_racers, r));
  int hides = far < M(24) ? in_the_way(f, r) : 0;
  if (hides == 2) return;
  if (r->bus){
    if (!in_sight(f, c->lie.x, c->lie.y, fx_near_hypot(c->lie.x - f->scene.cam.x, c->lie.y - f->scene.cam.y))) return;
    d = car_draw(f, c, FIG_GP_BUS, 0xFFFFFFFF, -1);
    if (!d) return;
    d->shine = 220;
    d->light.r = fx_max((int)d->light.r, 260);
    d->light.g = fx_max((int)d->light.g, 230);
  } else if (r == g_racers && r->who == 0) d = game_draw_us(f);
  else {
    if (far > M(330) || (r != g_racers && !in_sight(f, c->lie.x, c->lie.y, fx_near_hypot(c->lie.x - f->scene.cam.x, c->lie.y - f->scene.cam.y)))) return;
    unsigned lamps = r->dark ? 0 : (unsigned)(w->lamps | (c->dive > 100 ? w->brake : 0));
    d = car_draw(f, c, w->fig, lamps, w->paint);
    if (!d) return;
    d->shine = 200;
    if (c->slide){ d->pose2 = (short)figure_pose(w->fig, c->slide < 0 ? 3 : 4); d->mix = (short)fx_min(fx_abs(c->slip) / 24, 256); }
    else if (c->wheel){ d->pose2 = (short)figure_pose(w->fig, c->wheel < 0 ? 5 : 6); d->mix = (short)fx_abs(c->wheel); }
    if (lights_road(r)) beam_add(f, c, 2, 0, 34, 0xFFDCA0);
  }
  if (!d) return;
  moved(d, r);
  if (r->light){
    /* Pale blue with an edge of light: not to be taken for somebody who is only near the eye. */
    d->look = LOOK_GHOST;
    d->tint = 0xFD8;
    d->much = (unsigned char)(r->light > 40 || r->light & 4 ? 220 : 40);
    if (r->light > 40 || r->light & 4) edges(f, d, CM(w->half));
  } else if (r->safe && !r->hit && r->safe & 4){
    d->look = LOOK_TINTED;
    d->tint = 0xFFF;
    d->much = 70;
  }
  if (hides){
    d->look = LOOK_GHOST;
    d->tint = 0x988;
    d->much = 60;
  }
  if (far < M(120) && !hides) flames(f, r, d);
  threads(f, r);
  if (r->fetched) hook(f, r);
  if (r->towed) rope(f, r);
  if (r->horn) ring(f, r);
  if (r->drags && r->item) held(f, r);
}

/* Something on the podium: `ahead` of its middle, to its `left` and `up`, as somebody on it looks; it is as large as it is on
 * the road. */
static struct FigureDraw* stands(struct Frame* f, struct FigureDraw* base, int fig, int left, int up){
  struct FigureDraw* d = before_eye(f, fig, 0, 0, 0, 100, 0);
  if (!d) return NULL;
  int* at = &d->x;
  int* from = &base->x;
  for (int k = 0; k < 3; ++k){
    at[k] = from[k] - BYDIR(left, base->right[k]) + BYDIR(up, base->up[k]);
    d->ahead[k] = base->ahead[k];
    d->right[k] = base->right[k];
  }
  d->scale = 256;
  return d;
}

/* How high something still is that is let down from `high`, `age` beats after it has set out: it falls and springs once. */
static int let_down(int age, int high){
  if (age <= 0) return high;
  if (age < 16) return high - high / 256 * age * age;
  if (age < 26) return CM(14) - CM(14) / 25 * (age - 21) * (age - 21);
  return 0;
}

void gp_podium(struct Frame* f, int* best, int ours, int cup, int beats){
  static short figs[4] = {FIG_TROPHY_LAMP, FIG_TROPHY_NEON, FIG_TROPHY_SNOW, FIG_TROPHY_MOON};
  static short metal[3] = {0x2CF, 0xDCD, 0x37B};
  static short left[3] = {0, 290, -290};                   /* where the three stand on it, cm (figures/_gp_trophies.py) */
  static short high[3] = {120, 78, 44};
  struct Camera* c = &f->scene.cam;
  /* It faces the eye, swaying a little, so that one sees that it is round. */
  int yaw = fx_atan2(-c->ahead[1], -c->ahead[0]) + BYDIR(DEGREES(24), fx_sin(beats * 110));
  int rise = fx_max(30 - beats, 0);
  struct FigureDraw* base = before_eye(f, FIG_PODIUM, 0, -165 - rise * rise / 2, 990, 100, yaw);
  if (!base) return;
  base->scale = 256;
  for (int i = 2; i >= 0; --i){
    struct Driver* w = &g_drivers[best[i]];
    int age = beats - 34 - (2 - i) * 24;                   /* the third first, the winner last */
    if (age <= 0) continue;
    struct FigureDraw* d = stands(f, base, w->fig, CM(left[i]), CM(high[i]) + let_down(age, M(5)));
    if (!d) return;
    d->paint = w->paint;
    d->lamps = (unsigned)w->lamps;
  }
  int age = beats - 116;
  if (age <= 0) return;
  /* It hangs over the car, or before it where that is too tall. */
  struct FigHeader* car_ = figure_file(g_drivers[best[ours]].fig);
  int tall = car_ && car_->height > UNITS_PER_M * 7 / 4;
  struct FigureDraw* t = stands(f, base, figs[cup], CM(left[ours]), CM(high[ours] + (tall ? 25 : 150)) + let_down(age, M(3)) + BYDIR(CM(6), fx_sin(beats * 500)));
  if (!t) return;
  if (tall) for (int k = 0; k < 3; ++k) (&t->x)[k] += BYDIR(CM(g_drivers[best[ours]].half + 40), base->ahead[k]);
  int turn = beats * 420;
  t->ahead[0] = (short)fx_cos(turn);
  t->ahead[1] = (short)fx_sin(turn);
  t->right[0] = (short)fx_sin(turn);
  t->right[1] = (short)-fx_cos(turn);
  t->paint = metal[ours];
  t->scale = (short)(tall ? 300 : 400);
}

void gp_draw_cars(struct Frame* f){
  /* Those who have won stand on the podium, and nobody drives about behind it. */
  if (prix_page() == PRIX_TROPHY) return;
  /* Ours first: the mirror leaves the first one out. */
  if (me.view != CAMERA_BONNET || me.scene == 3) car(f, g_racers);
  for (int i = 1; i < g_prix.many && !(g_prix.less & 1); ++i) car(f, &g_racers[i]);
}

/* Arrows that run forward over the road, in colours that also hold against the sun. */
static void pad(struct Frame* f, struct Lying* l){
  int way = lap_back(&l->spot) ? -1 : 1;
  int run = g_beats * 6 % 100;
  for (int k = 0; k < 4; ++k){
    int at = -l->half + l->half / 2 * k + l->half / 200 * run;
    int tip[3];
    int foot[3];
    int bright = 7 + (k * 5 + g_beats / 4) % 3 * 4;
    beside(tip, &l->lie, way * (at + CM(210)), 0, CM(7));
    for (int side = -1; side <= 1; side += 2){
      beside(foot, &l->lie, way * at, side * l->wide, CM(7));
      stroke_add(f, tip, foot, 80, STROKE_COVERS | dimmed(0x18F, bright));
      stroke_add(f, tip, foot, 30, STROKE_COVERS | dimmed(0x7EF, bright));
    }
  }
}

/* Everything that lies on the road or flies along it. A ramp is part of the road, and what has been taken is not there for a
 * while. */
void gp_draw_lying(struct Frame* f){
  struct Lie* us = &me.car.lie;
  for (int i = 0; i < g_lyings; ++i){
    struct Lying* l = &g_lying[i];
    if (!l->kind || l->gone || l->kind == LIES_RAMP) continue;
    int far = fx_near_hypot(l->lie.x - us->x, l->lie.y - us->y);
    if (far > M(l->kind == LIES_PAD ? 130 : 170) || !in_sight(f, l->lie.x, l->lie.y, far)) continue;
    int p[3];
    if (l->kind == LIES_PAD) pad(f, l);
    else if (l->kind == LIES_BULB){
      beside(p, &l->lie, 0, 0, CM(80) + BYDIR(CM(8), fx_sin(g_beats * 900 + i * 9000)));
      glow_add(f, p[0], p[1], p[2], 200, dimmed(l->colour, 9), GLOW_ROUND, 1);
      glow_add(f, p[0], p[1], p[2], 86, l->colour, GLOW_SMOKE, 0);
      glow_add(f, p[0], p[1], p[2], 30, 0xEFF, GLOW_SMOKE, 0);
    } else if (l->kind == LIES_TAPE){
      struct Spot s = l->spot;
      s.over = CM(70) + BYDIR(CM(10), fx_sin(g_beats * 700 + i * 12000));
      s.yaw = g_beats * 500 + i * 6000 & ANGLE_MASK;
      struct FigureDraw* d = road_draw(f, FIG_GP_TAPE, 0, &s, 0);
      if (d){
        d->scale = 340;
        d->light.r = d->light.g = d->light.b = 330;
      }
      beside(p, &l->lie, 0, 0, CM(110));
      glow_add(f, p[0], p[1], p[2], 420, 0x743, GLOW_ROUND, 1);
    } else if (l->kind == LIES_OIL) puddle(f, &l->lie, l->wide, far);
    else if (l->kind == LIES_WORKS) works(f, &l->spot, &l->lie);
    else if (l->kind == LIES_FLARE){
      glow_add(f, l->lie.x, l->lie.y, l->lie.z, 260 + (g_beats & 3) * 30, 0x38F, GLOW_ROUND, 1);
      glow_add(f, l->lie.x, l->lie.y, l->lie.z, 90, 0xBFF, GLOW_SMOKE, 0);
    }
  }
}

/* Whatever car has been chosen on a page stands where ours does. */
struct FigureDraw* gp_draw_shown(struct Frame* f, int who){
  struct Driver* w = &g_drivers[who];
  if (!who) return game_draw_us(f);
  struct FigureDraw* d = car_draw(f, &me.car, w->fig, (unsigned)w->lamps, w->paint);
  if (d) d->shine = 220;
  return d;
}

void gp_draw(struct Frame* f){
  if (me.car.lie.sample->light > 0 && g_hour.sky.r < 200) beam_add(f, &me.car, me_lamps(), 0, 58, 0xFFE6B8);
  gp_draw_cars(f);
  if (!(g_prix.less & 2)) gp_draw_lying(f);
  moves_draw(f);
  things_draw(f);
  if (film_runs() && draw_has_screen(&f->scene)) film_draw();
  ghosts_draw(f);
  sparks_draw(f);
  if (!(g_prix.less & 8)) gp_hud(f);
  f->edges = me.car.rushing ? 60 : 0;
  int k = me.car.fall ? (me.car.fall - 30) * 3 / 2 : g_racers[0].fetched > 34 ? (g_racers[0].fetched - 34) * 2 : 0;
  f->fade = fx_clamp(k, 0, 16);
  /* Without lamps: at night one sees nothing but what others light, by day a blow to the eyes. */
  int dark = g_racers[0].dark;
  if (dark) f->fade = fx_max(f->fade, fx_min(dark > 172 ? 14 : 8, dark / 3));
  if (g_prix.phase == GP_GRID && g_prix.beats < 16) f->fade = 16 - g_prix.beats;
  if (g_prix.next) f->fade = fx_min(g_prix.next, 16);
  else if (g_prix.leg && g_prix.beats < 24) f->fade = fx_max(f->fade, (24 - g_prix.beats) * 2 / 3);
}
