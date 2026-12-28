/* The Whole Night (tools/regions/gp_night.py): one long lap from sunset to sunrise.
 *
 * The lap is a row of chapters, each with its own light and weather; a mark hour_a, hour_b ... stands where the next one
 * begins, and over a hundred and seventy metres the light goes over from one to the other. It depends on how far we have
 * come, not on the clock: whoever is late does not miss the sunrise. That comes up over the last six hundred metres, right
 * behind the line.
 * What moves on the way comes from the tracks that are quoted (crane, light that runs, shutters, icicles). Their code finds
 * its marks in this track's file as in its own, and what has no mark there does nothing. Of its own the lap has a tram that
 * crosses the town every four seconds, puddles, lightning over the arena, and the beam of the lighthouse. */
#include "gp.h"
#include "gp_moves.h"
#include "night.h"
#include "thing.h"
#include "figures.h"

#define CHAPTERS 12                  /* the first one begins at the line */
#define OVER M(170)                  /* so long the light goes over */
#define SUNRISE M(620)               /* so far before the line the sun begins to come up */
#define PUDDLES 5
#define STYLE_GREEN 20               /* as in the track's script: the signals beside the rails */
#define STYLE_AMBER 21
#define STYLE_RED 22

#define TRAM_EVERY 480               /* beats between two on the same rails */
#define TRAM_FROM M(70)              /* from the middle of the road to where one comes out of the dark */
#define TRAM_HALF CM(645)

static struct Hour hours[CHAPTERS];
static int begins[CHAPTERS];         /* 16.16 m along the lap */
static int tram;                     /* where the trams cross, -1 nowhere */
static int puddle[PUDDLES];
static int side_of[PUDDLES];
static int beacon;                   /* the thing in the lighthouse's lamp */
static int flash;                    /* beats left of a lightning, */
static int next;                     /* and until the next one */
static int home;                     /* beats since we have come over the line */

/* Where on the lap a mark of the script stands, 16.16 m, or -1, and how far to the right. */
static int mark(char* name, int* side){
  int t = region_thing(name);
  struct Spot s;
  int branch;
  if (t < 0) return -1;
  thing_spot(t, &s);
  *side = lap_side(&s);
  return lap_of(&s, &branch);
}

/* Sky light of an hour; 256 is as painted. */
static void light(struct Hour* h, int r, int g, int b){
  h->sky.r = (short)r;
  h->sky.g = (short)g;
  h->sky.b = (short)b;
}

/* The three colours of its sky and its haze, 0xRRGGBB, and from where to where the haze thickens, metres. */
static void dome(struct Hour* h, unsigned top, unsigned middle, unsigned low, unsigned haze, int near, int far){
  h->sky_top = top;
  h->sky_middle = middle;
  h->sky_low = low;
  h->haze = haze;
  h->haze_near = near;
  h->haze_far = far;
}

/* What is in the air and on the road, 0..16 each. */
static void air(struct Hour* h, int stars, int clouds, int wet, int rain, int snow){
  h->stars = (short)stars;
  h->clouds = (short)clouds;
  h->wet = (short)wet;
  h->rain = (short)rain;
  h->snow = (short)snow;
}

/* The hours of this night, one for each chapter. */
static void paint_hours(void){
  static char base[CHAPTERS] = {HOUR_DUSK, HOUR_DUSK, HOUR_BLUE, HOUR_NIGHT, HOUR_RAIN, HOUR_NIGHT, HOUR_STARS, HOUR_STARS, HOUR_SNOW, HOUR_STARS, HOUR_GREY, HOUR_DAWN};
  for (int i = 0; i < CHAPTERS; ++i){
    struct Hour* h = &hours[i];
    hour_of(h, base[i]);
    h->sun_yaw = i < 6 ? DEGREES(95) : DEGREES(2);
    h->sun_up = DEGREES(-12);
    h->lamp.r = h->lamp.g = h->lamp.b = 256;
  }
  /* Sunset over the salt. */
  light(&hours[0], 160, 120, 150);
  dome(&hours[0], 0x33307C, 0xB85C90, 0xFFB060, 0xE89870, 130, 1100);
  air(&hours[0], 0, 6, 8, 0, 0);
  hours[0].sun_up = DEGREES(7);
  /* The coast, the last light on its walls. */
  light(&hours[1], 118, 96, 150);
  dome(&hours[1], 0x20246C, 0x8A4690, 0xFF8850, 0xB4648C, 120, 900);
  air(&hours[1], 3, 7, 6, 0, 0);
  hours[1].sun_up = DEGREES(3);
  /* The harbour at the blue hour. */
  light(&hours[2], 84, 84, 140);
  dome(&hours[2], 0x10164C, 0x363C90, 0xE07858, 0x6A5488, 100, 820);
  air(&hours[2], 6, 5, 10, 0, 0);
  /* The town. */
  light(&hours[3], 62, 52, 104);
  dome(&hours[3], 0x0A0A2C, 0x2A1C58, 0xA2407E, 0x55306A, 90, 760);
  air(&hours[3], 5, 8, 13, 0, 0);
  /* Thunder. */
  light(&hours[4], 72, 82, 112);
  dome(&hours[4], 0x080C1C, 0x1C2A48, 0x4C6484, 0x34485E, 60, 480);
  air(&hours[4], 0, 16, 16, 14, 0);
  /* The pipe and the river: it clears up. */
  light(&hours[5], 58, 56, 90);
  dome(&hours[5], 0x070818, 0x221C38, 0x6A4438, 0x30283A, 80, 700);
  air(&hours[5], 8, 6, 12, 0, 0);
  /* Deep night over the snow; the lights over it are the brightest thing there is. */
  light(&hours[6], 66, 92, 128);
  dome(&hours[6], 0x050A20, 0x0E2A48, 0x2C6A78, 0x1C3E58, 90, 720);
  air(&hours[6], 16, 0, 4, 0, 0);
  light(&hours[7], 78, 110, 150);
  dome(&hours[7], 0x050A20, 0x12304E, 0x347484, 0x24506C, 90, 720);
  air(&hours[7], 14, 1, 4, 0, 0);
  /* Downhill in the snow. */
  light(&hours[8], 88, 100, 138);
  dome(&hours[8], 0x0C1228, 0x202C4C, 0x4C5C80, 0x3C4A6C, 40, 380);
  air(&hours[8], 0, 14, 4, 0, 8);
  /* The last hour of the night, by the sea. */
  light(&hours[9], 70, 78, 112);
  dome(&hours[9], 0x0A1230, 0x24345C, 0x5A6A8C, 0x3C4A68, 80, 600);
  air(&hours[9], 10, 4, 10, 0, 0);
  /* One can see hands. */
  light(&hours[10], 104, 108, 136);
  dome(&hours[10], 0x203058, 0x5A6890, 0xC0A0A0, 0x7C80A0, 70, 700);
  air(&hours[10], 3, 6, 16, 0, 0);
  /* Morning. */
  light(&hours[11], 190, 164, 178);
  dome(&hours[11], 0x2F62B4, 0xD88CB0, 0xFFE0A0, 0xFAC89C, 150, 1400);
  air(&hours[11], 0, 1, 10, 0, 0);
  hours[11].dawn.r = 340;
  hours[11].dawn.g = 236;
  hours[11].dawn.b = 150;
  hours[11].mirror = 5;
}

/* The tracks that are quoted are opened first, for each of them sets an hour of its own that must not stay. */
void night_lap_open(void){
  char name[8] = "hour_a";
  char pool[10] = "puddle_0";
  int none;
  docks_open();
  mile_open();
  pipes_open();
  ice_open();
  paint_hours();
  begins[0] = 0;
  for (int i = 1; i < CHAPTERS; ++i){
    name[5] = (char)('a' + i - 1);
    begins[i] = mark(name, &none);
    if (begins[i] < 0) begins[i] = begins[i - 1];
  }
  for (int i = 0; i < PUDDLES; ++i){
    pool[7] = (char)('0' + i);
    puddle[i] = mark(pool, &side_of[i]);
  }
  tram = mark("tram", &none);
  beacon = region_thing("beacon");
  figure_file(FIG_TRAM);
  flash = home = 0;
  next = 90;
  g_hour = hours[0];
}

/* How far we have come from the line, 16.16 m: before the start 0, after the finish the whole lap. */
static int come(void){ return fx_clamp(g_racers[0].gone, 0, g_lap.length >> 8) << 8; }

/* Which stretch of the night a place on the lap belongs to. */
static int chapter(int at){
  int i = CHAPTERS - 1;
  while (i && at < begins[i]) --i;
  return i;
}

/* Mixes the light for where we are, with the sun of the last stretch and the lightning of the arena. */
static void lighten(void){
  int at = come();
  int i = chapter(at);
  int k = i ? fx_min((at - begins[i] >> 8) * 256 / (OVER >> 8), 256) : 256;
  hour_between(&g_hour, &hours[i ? i - 1 : 0], &hours[i], k);
  /* The sun: it comes up while one drives towards it. */
  int left = g_lap.length - at;
  if (left < SUNRISE) g_hour.sun_up = DEGREES(-4) + fx_muldiv(DEGREES(14), SUNRISE - left, SUNRISE);
  /* Lightning over the arena only. */
  if (i == 4){
    if (--next <= 0){
      flash = 9 + fx_random(&g_seed, 6);
      next = 80 + fx_random(&g_seed, 130);
      audio_effect(SFX_THUNDER, 220);
    }
    if (flash > 5 || flash == 3 || flash == 2){
      light(&g_hour, 215, 225, 256);
      dome(&g_hour, 0x4C5C90, 0x7488B8, 0xC4D4F4, 0x8CA0C8, 60, 620);
    }
  }
  if (flash) --flash;
}

/* A tram's way, 16.16 m right of the road's middle; `n` 0 goes to the right, 1 to the left on the other rails. */
static int tram_side(int n, int* goes){
  int speed = TRAM_FROM / (TRAM_EVERY / 2 - 20);
  int t = (g_beats + n * TRAM_EVERY / 2) % TRAM_EVERY;
  *goes = n ? -speed : speed;
  return (n ? -1 : 1) * (t * speed - TRAM_FROM);
}

/* Both trams at the crossing; each rings before it comes out of the dark. */
static void trams(void){
  if (tram < 0) return;
  for (int n = 0; n < 2; ++n){
    int goes;
    int side = tram_side(n, &goes);
    if (fx_abs(side) < M(24)) gp_large(0, tram + (n ? CM(240) : -CM(240)), side, CM(140), TRAM_HALF, CM(390), 0, goes);
    if ((g_beats + n * TRAM_EVERY / 2) % TRAM_EVERY == 60){
      int far = fx_abs(come() - tram) >> 16;
      if (far < 160) audio_effect(SFX_STATION_BELL, 200 - far);
    }
  }
}

/* As on the Rain Ring, but they stay as large as they are. */
static void puddles(void){
  for (int i = 0; i < PUDDLES; ++i){
    if (puddle[i] < 0) continue;
    int half = M(6) + M(i & 1), wide = half * 3 / 8;
    gp_beware(puddle[i], side_of[i], half, wide);
    for (int k = 0; k < g_prix.many; ++k){
      struct Racer* r = &g_racers[k];
      struct Car* c = r->car;
      int by = lap_wrap(r->at - puddle[i] + g_lap.length / 2) - g_lap.length / 2;
      if (r->branch || c->air || c->fall || c->floats || fx_abs(by) > half || fx_abs(r->side - side_of[i]) > wide + CM(50)) continue;
      c->v -= c->v / 70;
      if (!c->push) c->push = (r->side > side_of[i] ? CM(5) : -CM(5)) * (lap_back(&c->at) ? -1 : 1);
      if (fx_abs(gp_ahead(g_racers, r)) > M(60)) continue;
      for (int n = 0; n < 3; ++n){
        struct Lie* l = &c->lie;
        unsigned d = fx_rand(&g_seed);
        int out = n & 1 ? 1 : -1;
        spark_new(l->x + BYDIR(out * CM(90), l->right[0]), l->y + BYDIR(out * CM(90), l->right[1]), l->z + CM(10), BYDIR(out * CM(7), l->right[0]) + (int)(d & 0x7FF) - 0x400, BYDIR(out * CM(7), l->right[1]) + (int)(d >> 8 & 0x7FF) - 0x400, 3800 + (int)(d >> 18 & 0x7FF), 26, 60 + n * 14, 0xEDB, SPARK_SMOKE);
      }
      if (k == 0 && g_beats % 8 == 0) audio_effect(SFX_WATER_SPLASH, 110);
    }
  }
}

/* The guests first, then what belongs to this track alone. Light and guests go on before the start. */
void night_lap_beat(void){
  docks_beat();
  mile_beat();
  pipes_beat();
  ice_beat();
  lighten();
  if (g_prix.phase < GP_RACE) return;
  trams();
  puddles();
  /* Over the line: the morning is greeted. */
  if (g_racers[0].done && ++home < 420 && home % 14 == 1) show_confetti(g_racers[0].at + M(26) + g_racers[0].car->v * 30, home % 28 == 1 ? M(9) : -M(9));
}

/* Whether something that far away is worth drawing. */
static int seen(struct Frame* f, struct Lie* l, int most){
  int far = fx_near_hypot(l->x - me.car.lie.x, l->y - me.car.lie.y);
  return far < most && in_sight(f, l->x, l->y, far);
}

/* The trams and the signals beside the rails, red as long as one of them is near. */
static void trams_draw(struct Frame* f){
  int near = 0;
  if (tram < 0) return;
  for (int n = 0; n < 2; ++n){
    struct Spot s;
    struct Lie lie;
    int goes;
    int side = tram_side(n, &goes);
    if (fx_abs(side) < M(36)) near = 1;
    if (fx_abs(side) > TRAM_FROM) continue;
    lap_spot(&s, tram + (n ? CM(240) : -CM(240)), side);
    s.yaw = (s.yaw + (goes > 0 ? ANGLE_QUARTER : -ANGLE_QUARTER)) & ANGLE_MASK;
    road_lie(&lie, &s);
    if (!seen(f, &lie, M(400))) continue;
    struct FigureDraw* d = road_draw(f, FIG_TRAM, 0, &s, 0xFFFFFFFF);
    if (!d) continue;
    d->shine = 150;
    if (moves_round_eye(f, d, TRAM_HALF, CM(140), CM(390))) continue;
    d->light.r = fx_max(d->light.r, 210);
    d->light.g = fx_max(d->light.g, 190);
    d->light.b = fx_max(d->light.b, 170);
    int a[3], r[3];
    lie_axes(&lie, s.yaw, a, r);
    glow_add(f, lie.x + BYDIR(CM(640), a[0]), lie.y + BYDIR(CM(640), a[1]), lie.z + CM(285), 520, 0xBEF, GLOW_ROUND, 1);
  }
  f->scene.style[STYLE_GREEN] = (unsigned char)(near ? 0 : 16);
  f->scene.style[STYLE_AMBER] = 0;
  f->scene.style[STYLE_RED] = (unsigned char)(near ? 16 : 0);
}

/* Bars across the road that shimmer, brighter in the thunderstorm and in a flash. */
static void puddles_draw(struct Frame* f){
  for (int i = 0; i < PUDDLES; ++i){
    struct Spot s;
    struct Lie lie;
    if (puddle[i] < 0) continue;
    lap_spot(&s, puddle[i], side_of[i]);
    road_lie(&lie, &s);
    if (!seen(f, &lie, M(150))) continue;
    int half = M(6) + M(i & 1), wide = half * 3 / 8;
    for (int k = -3; k <= 3; ++k){
      int a[3], b[3];
      int across = wide * (12 - k * k) / 12;
      for (int j = 0; j < 3; ++j){
        int p = (&lie.x)[j] + BYDIR(half / 7 * 2 * k, lie.ahead[j]) + BYDIR(CM(3), lie.up[j]);
        a[j] = p - BYDIR(across, lie.right[j]);
        b[j] = p + BYDIR(across, lie.right[j]);
      }
      stroke_add(f, a, b, (half >> 8) / 7 + 6, STROKE_COVERS | dimmed(flash > 5 ? 0xFED : 0xA86, (chapter(puddle[i]) == 4 ? 12 : 8) + ((k + g_beats / 12) & 3)));
    }
  }
}

/* The lighthouse turns once in six seconds: two beams, wide at their ends. */
static void beam_draw(struct Frame* f){
  if (beacon < 0) return;
  struct Thing* t = &g_region.things[beacon];
  int from[3];
  from[0] = FROM_UNITS(t->x);
  from[1] = FROM_UNITS(t->y);
  from[2] = FROM_UNITS(t->z);
  int far = fx_near_hypot(from[0] - me.car.lie.x, from[1] - me.car.lie.y);
  if (far > M(620) || chapter(come()) < 8) return;
  int turn = g_beats * (ANGLE_TURN / 360) & ANGLE_MASK;
  for (int n = 0; n < 2; ++n){
    int angle = (turn + n * ANGLE_HALF) & ANGLE_MASK;
    int before[3];
    for (int j = 0; j < 3; ++j) before[j] = from[j];
    for (int k = 1; k <= 5; ++k){
      int to[3];
      to[0] = from[0] + BYDIR(M(34) * k, fx_cos(angle));
      to[1] = from[1] + BYDIR(M(34) * k, fx_sin(angle));
      to[2] = from[2] - M(3) * k;
      stroke_add(f, before, to, 260 + 260 * k, dimmed(0x9CD, 10 - k));
      for (int j = 0; j < 3; ++j) before[j] = to[j];
    }
  }
  if (in_sight(f, from[0], from[1], far)) glow_add(f, from[0], from[1], from[2], 1800, 0x9DF, GLOW_ROUND, 1);
}

/* The glow round the sun of the morning: far away, so that whatever stands before it hides it. */
static void sun_draw(struct Frame* f){
  int left = g_lap.length - come();
  if (left > SUNRISE / 2 || g_hour.sun_up <= 0) return;
  int x = me.car.lie.x + BYDIR(M(700), fx_cos(g_hour.sun_yaw)), y = me.car.lie.y + BYDIR(M(700), fx_sin(g_hour.sun_yaw));
  int z = me.car.lie.z + BYDIR(M(700), fx_sin(g_hour.sun_up));
  if (!in_sight(f, x, y, M(700))) return;
  int strong = fx_clamp((SUNRISE / 2 - left) / (SUNRISE / 20), 1, 10);
  glow_add(f, x, y, z, 30000, dimmed(0x37B, strong), GLOW_ROUND, 1);
}

/* Everything that moves on this track; where it has no marks a guest draws nothing. */
void night_lap_draw(struct Frame* f){
  docks_draw(f);
  mile_draw(f);
  pipes_draw(f);
  ice_draw(f);
  trams_draw(f);
  puddles_draw(f);
  beam_draw(f);
  sun_draw(f);
}
