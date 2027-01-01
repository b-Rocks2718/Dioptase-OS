/* The hour, the sky and the air of the sandbox (sand.h).
 *
 * The day goes through a row of skies, each with its light. What the air looks like depends
 * besides on the land one is in, which has a tint of its own, and on whether one is under
 * the ground: where no sun comes far things fade into the dark. All of it changes slowly, a
 * step at a time, for every step costs the crew a pass over all faces. */
#include "s_end.h"
#include "game.h"
#include "sand.h"
#include "air.h"
#include "crew.h"
#include "far.h"

/* A sky at a time of the day: how much the sun shines, 0 .. 256; the colours of the sky above
 * and just over the horizon, of the haze that far land fades into, of what is below the eye,
 * and under water; and that of the sun's light. */
struct Hour {
  int time;
  int day;
  int above;
  int glow;
  int haze;
  int below;
  int water;
  int sun;
};
#define HOURS 10
static struct Hour hours[HOURS] = {
  {0, 140, 0x3A5894, 0xF0A878, 0xAC8078, 0x806058, 0x1A4C66, 0xFFC490},
  {2600, 230, 0x4C8CD4, 0xD8E8F0, 0x98B2C8, 0x88A0B4, 0x20688A, 0xFFF0D8},
  {14400, 256, 0x3F86D8, 0xD0E8F8, 0x90B2D2, 0x80A4C0, 0x20688A, 0xFFFAF0},
  {25600, 236, 0x4A80C4, 0xF0DCC0, 0xA4A6B2, 0x8898A0, 0x205C80, 0xFFECC8},
  {28800, 150, 0x2A2658, 0xF08850, 0x8A5060, 0x5A3448, 0x183854, 0xFFA878},
  {31000, 84, 0x0E1436, 0x6A4878, 0x2E2848, 0x1A1830, 0x0C2034, 0x98A0E8},
  {33000, 60, 0x030612, 0x18224C, 0x0A0A22, 0x060A16, 0x061422, 0x88A4F8},
  {40400, 60, 0x030612, 0x18224C, 0x0A0A22, 0x060A16, 0x061422, 0x88A4F8},
  {42000, 86, 0x1A2450, 0x8A6070, 0x3A3450, 0x282440, 0x0E2C40, 0xC0A8D0},
  {43200, 140, 0x3A5894, 0xF0A878, 0xAC8078, 0x806058, 0x1A4C66, 0xFFC490}};

/* What the air of a land does to the colour that far things fade into: a colour, and how
 * much of it, of 256. */
struct Tint {
  int colour;
  int share;
};
static struct Tint tints[BIOMES] = {
  {0xB4D8F2, 0}, {0xA8D0B8, 50}, {0x9CB4C0, 90}, {0xE4F0FC, 100}, {0xF0D8A8, 110}, {0xE8C0A0, 90}, {0xB090D0, 110}, {0x8C9C80, 150},
  {0xA890E0, 120}, {0x705850, 160}, {0xF4C8E0, 100}, {0xB4E0F0, 40}, {0x90B8E0, 60}, {0xC8E0EC, 30}, {0, 0}, {0, 0},
  {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};

/* Where there is no sky each land has an air of its own: the colour that things fade into, that
 * of the light which stands far off over the floor, what it goes over into above and below, and
 * the little light that is everywhere. */
struct Deep {
  int level;
  int glow;
  int above;
  int below;
  int light;
  int dim;                           /* how much of it there is, 256 for DIM */
};
#define DEEP_FIRST BIOME_GLOW_FOREST
#define DEEPS 9
static struct Deep deeps[DEEPS] = {
  {0x103C48, 0x2C9C90, 0x06141C, 0x0A2830, 0x70D8D0, 60},
  {0x501C14, 0xE06820, 0x1C0808, 0x702808, 0xF0A078, 64},
  {0x30285C, 0x8C70D8, 0x0E0A20, 0x1C1838, 0xB8A8F0, 96},
  {0x483E3C, 0xB8A484, 0x181414, 0x3C3432, 0xF0EAE4, 256},
  {0x1C4474, 0x60B0E0, 0x0A1830, 0x183C60, 0x90C8F8, 96},
  {0x243840, 0x709C98, 0x0A1014, 0x141E22, 0xB0D0C8, 108},
  {0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0},
  {0x140F30, 0x140F30, 0x0A081C, 0x06040E, 0xC4C0F4, 214}};
/* The Edge once its star shines. */
#define EDGE_DIM 84                  /* the light on what lies in shadow there, for DIM */
#define EDGE_CLEAR 50
static struct Deep edge_day = {0xD0A898, 0xF0C088, 0x283878, 0x4858A0, 0xFFF0DC, 256};
#define STAR_SHINES (end_star() == 2)
static struct Deep deep_now;
#define DIM 190                      /* how bright that light is, of 255 */

#define STEP_DAY 12                  /* so much brighter or darker at a time */
#define STEP_GAP 150                 /* ticks from one step to the next, at least */
#define AIR_GAP 40                   /* ticks from one colour of the air to the next */
#define DARK_AIR 0x07080C            /* what far things fade into under the ground */
static int day_goal;
static int stepped;
static int tint;                     /* the colour that the land's air has now, and how much of it */
static int tint_share;
static int deep;                     /* 0 in the open .. 256 under the ground */
static int hurry;                    /* ticks of the day that go by with each tick, or 0 */
static int sun_shown;                /* the colour of its light in the tables */

/* Give the sunlight the colour of this moment, when that differs enough to be seen. */
static void colour_sun(struct Hour* h, int at_once){
  int off = fx_abs((h->sun >> 16) - (sun_shown >> 16)) + fx_abs((h->sun >> 8 & 255) - (sun_shown >> 8 & 255)) + fx_abs((h->sun & 255) - (sun_shown & 255));
  if (off < 14 && !at_once) return;
  sun_shown = h->sun;
  air_sun(h->sun);
  while (at_once && air_step());
}

/* Between two colours 0xRRGGBB, t of 256. */
static int mixed(int a, int b, int t){
  int r = ((a >> 16) & 255) + ((((b >> 16) & 255) - ((a >> 16) & 255)) * t >> 8);
  int g = ((a >> 8) & 255) + ((((b >> 8) & 255) - ((a >> 8) & 255)) * t >> 8);
  int l = (a & 255) + (((b & 255) - (a & 255)) * t >> 8);
  return r << 16 | g << 8 | l;
}

/* The sky of this moment. */
static void sky_now(struct Hour* out){
  int i = 0;
  while (i < HOURS - 2 && hours[i + 1].time <= sb.time) i += 1;
  struct Hour* a = &hours[i];
  struct Hour* b = &hours[i + 1];
  int t = (sb.time - a->time) * 256 / (b->time - a->time);
  out->day = a->day + ((b->day - a->day) * t >> 8);
  out->above = mixed(a->above, b->above, t);
  out->glow = mixed(a->glow, b->glow, t);
  out->haze = mixed(a->haze, b->haze, t);
  out->below = mixed(a->below, b->below, t);
  out->water = mixed(a->water, b->water, t);
  out->sun = mixed(a->sun, b->sun, t);
  if (win_realm != SB_SURFACE){
    out->day = deep_now.dim;
    out->sun = deep_now.light;
  }
}

/* The same where there is no sky. */
static void colour_deep(void){
  int hall;
  int share = guard_air(&hall);
  air_sky(mixed(deep_now.below, hall, share), mixed(deep_now.level, hall, share), mixed(deep_now.above, hall, share), mixed(deep_now.level, 0x04121C, 128));
  tables_glow(mixed(deep_now.glow, hall, share));
  far_show(win_realm == SB_HOLLOW && !g_lighting->under ? FAR_DEEP : 0);
  if (win_realm != SB_HOLLOW) return;
  int glow[6];
  int shine[6];
  for (int i = 0; i < 6; ++i){
    glow[i] = mixed(deeps[i].glow, hall, share);
    shine[i] = mixed(deeps[i].light, 0xFFFFFF, 40);
  }
  deep_far_colours(mixed(deep_now.level, hall, share), mixed(deep_now.above, hall, share), mixed(deep_now.below, hall, share), mixed(deep_now.glow, hall, share), glow, shine);
}

/* Give the air the colours of this moment. */
static void colour_air(struct Hour* h){
  if (win_realm != SB_SURFACE){
    colour_deep();
    return;
  }
  int own = mixed(0, tint, fx_min(h->day * 7 / 8, 256));
  int haze = mixed(h->haze, own, tint_share);
  int glow = mixed(h->glow, own, tint_share >> 1);
  int above = mixed(h->above, own, tint_share >> 3);
  /* Clouds take the colour out of the sky and bring it down to the haze. */
  int grey = weather_cloud();
  int veil = mixed(0, 0x8C98A4, fx_min(h->day * 7 / 8, 256));
  haze = mixed(haze, veil, grey * 5 >> 3);
  glow = mixed(glow, mixed(0, 0xA8B0B8, fx_min(h->day * 7 / 8, 256)), grey * 3 >> 2);
  above = mixed(above, mixed(0, 0x6C7884, fx_min(h->day * 7 / 8, 256)), grey * 7 >> 3);
  int below = mixed(h->below, own, tint_share >> 1);
  int hall;
  int share = guard_air(&hall);
  air_sky(mixed(mixed(below, 0x020203, deep), hall, share), mixed(mixed(haze, DARK_AIR, deep), hall, share), mixed(mixed(above, 0x020203, deep), hall, share), mixed(h->water, 0x04121C, deep));
  tables_glow(mixed(glow, DARK_AIR, deep));
  far_show(win_realm == SB_SURFACE && deep < 200);
}

int sky_night(void){
  struct Hour h;
  if (win_realm != SB_SURFACE) return 256;
  sky_now(&h);
  return fx_clamp((160 - h.day) * 256 / 100, 0, 256);
}

int sky_deep(void){ return deep; }

/* How far under the ground the player is, and what land they are in. */
#define UNDER 4                      /* blocks below the land */
static void feel(void){
  int land = terra_biome(win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT));
  if (win_realm != SB_SURFACE){
    struct Deep* to = win_realm == SB_EDGE && STAR_SHINES ? &edge_day : &deeps[fx_clamp(land - DEEP_FIRST, 0, DEEPS - 1)];
    deep = 0;
    deep_now.level = mixed(deep_now.level, to->level, 48);
    deep_now.glow = mixed(deep_now.glow, to->glow, 48);
    deep_now.above = mixed(deep_now.above, to->above, 48);
    deep_now.below = mixed(deep_now.below, to->below, 48);
    deep_now.light = mixed(deep_now.light, to->light, 48);
    deep_now.dim += (to->dim - deep_now.dim) / 4;
    return;
  }
  int cell = CELL(pl.x >> FIX_SHIFT, pl.z >> FIX_SHIFT);
  int lite = g_lite[(cell << COLUMN_SHIFT) + fx_clamp((pl.y + pl.eye) >> FIX_SHIFT, 0, WORLD_H - 1)];
  /* Under the ground is who has no sun and is lower than the land: in the shadow of a rock that hangs
   * in the air, or under a roof, one still sees the sky. */
  int below = (pl.y >> FIX_SHIFT) < terra_height(win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT)) - UNDER;
  int want = LITE_SUN(lite) > 2 || (lite & LITE_BLOCKED) || !below ? 0 : 256;
  deep += fx_clamp(want - deep, -24, 24);
  struct Tint* to = &tints[land];
  if (to->share){
    if (!tint_share) tint = to->colour;
    tint = mixed(tint, to->colour, 40);
  }
  tint_share += fx_clamp(to->share - tint_share, -10, 10);
}

void sky_hour(int time){
  sb.time = time % DAY_TICKS;
  sky_begin();
}

void sky_begin(void){
  struct Hour h;
  sky_now(&h);
  deep = 0;
  tint_share = 0;
  for (int i = 0; i < 30; ++i) feel();
  sky_now(&h);
  day_goal = h.day;
  stepped = g_ticks;
  g_lighting->sun[0] = (unsigned char)(win_realm == SB_SURFACE ? curve_sun[0] : win_realm == SB_HOLLOW ? DIM : EDGE_DIM);
  /* The air at the Edge is clear: what one has torn loose is seen from the other side. */
  tables_fog_full(air_sees() - SAND_FOG_LESS + (win_realm == SB_EDGE ? EDGE_CLEAR : 0), air_sees());
  g_lighting->curves += 1;
  for (int r = 0; r < 4; ++r) g_lighting->awake[r] = h.day;
  colour_air(&h);
  colour_sun(&h, 1);
  far_open();
  while (air_day(h.day & ~7));
  crew_job(JOB_FACES, 0, WORLD_W / 2);
}

void sky_tick(void){
  struct Hour h;
  sb.time += hurry ? hurry : !sb.still && !sand_page();
  if (sb.time >= DAY_TICKS){
    sb.time -= DAY_TICKS;
    sb.day += 1;
  }
  sky_now(&h);
  day_goal = h.day - (h.day * weather_cloud() >> 10);                   /* a quarter less under a closed sky */
  int now = g_lighting->awake[0];
  if (fx_abs(day_goal - now) >= STEP_DAY && g_ticks - stepped >= STEP_GAP && !crew_later_left() && !win_waiting()){
    stepped = g_ticks;
    int next = now + fx_clamp(day_goal - now, -STEP_DAY, STEP_DAY);
    for (int r = 0; r < 4; ++r) g_lighting->awake[r] = next;
    crew_later(JOB_FACES, 0, WORLD_W / 2);
  }
  if (g_ticks % AIR_GAP == 0){
    feel();
    colour_air(&h);
    colour_sun(&h, 0);
  }
  weather_tick();
  far_tick();
  air_day(0);
  if (g_ticks & 1) air_step();
}

/* ---- what stands in the sky ---- */

#define STARS 90
static int star_dir[270];            /* 3 for each: the way to it, 16.16 */
static unsigned char star_size[STARS];
static int stars_ready;

/* Strew the stars once, the same for everybody. */
static void strew_stars(void){
  unsigned rng = 0x51A4B7C3u;
  for (int i = 0; i < STARS; ++i){
    int yaw = (int)(fx_rand(&rng) & ANGLE_MASK);
    int high = 90 + fx_random(&rng, 850);
    int flat = fx_cos(high);
    star_dir[i * 3] = fx_mul(fx_cos(yaw), flat);
    star_dir[i * 3 + 1] = fx_sin(high);
    star_dir[i * 3 + 2] = fx_mul(fx_sin(yaw), flat);
    star_size[i] = (unsigned char)(i % 9 == 0 ? 42 : 18 + fx_random(&rng, 10));
  }
  stars_ready = 1;
}

/* Something in the sky, in a direction. */
static void sky_spot(struct Frame* f, int dx, int dy, int dz, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots++];
  int far = (g_lighting->view_dist >> FIX_SHIFT) - 6;
  s->x = f->cam.x + dx * far;
  s->y = f->cam.y + dy * far;
  s->z = f->cam.z + dz * far;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

#define EDGE_STARS 130
static int edge_dir[390];            /* all round, below as well */
static void strew_edge(void){
  unsigned rng = 0x7A11E5u;
  for (int i = 0; i < EDGE_STARS; ++i){
    int yaw = (int)(fx_rand(&rng) & ANGLE_MASK);
    int up = fx_random(&rng, FIX_ONE * 2) - FIX_ONE;                     /* evenly over the ball */
    int flat = (int)fx_isqrt((unsigned)(FIX_ONE - fx_mul(up, up))) << 8;
    edge_dir[i * 3] = fx_mul(fx_cos(yaw), flat);
    edge_dir[i * 3 + 1] = up;
    edge_dir[i * 3 + 2] = fx_mul(fx_sin(yaw), flat);
  }
}

/* The star of the Edge over its disc (terra_edge.c): dark, with a thin ring of light around it;
 * and what it is when it shines. */
#define STAR_X 0
#define STAR_Y 94
#define STAR_Z 84
#define STAR_ROUND 9
#define RING_SPOTS 40
static void edge_star(struct Frame* f){
  if (end_star() == 1) return;           /* it is down on the disc */
  int dx = (STAR_X - win_x << FIX_SHIFT) + FIX_HALF - f->cam.x;
  int dy = (STAR_Y << FIX_SHIFT) - f->cam.y;
  int dz = (STAR_Z - win_z << FIX_SHIFT) + FIX_HALF - f->cam.z;
  int flat = fx_max(fx_hypot(dx, dz), FIX_ONE);
  int away = fx_hypot(flat, dy);
  int most = g_lighting->view_dist - 6 * FIX_ONE;
  int part = away > most ? fx_div(most, away) : FIX_ONE;                /* farther than one sees it stands nearer and is smaller */
  int x = f->cam.x + fx_mul(dx, part);
  int y = f->cam.y + fx_mul(dy, part);
  int z = f->cam.z + fx_mul(dz, part);
  /* Across the line of sight: level to the right, and upwards. */
  int rx = -fx_div(dz, flat);
  int rz = fx_div(dx, flat);
  int rise = fx_div(dy, away);
  int ux = -fx_mul(rz, rise);
  int uy = fx_div(flat, away);
  int uz = fx_mul(rx, rise);
  int count = STAR_SHINES ? 3 : RING_SPOTS;
  /* The ball: squares of black over each other. */
  if (!STAR_SHINES) for (int i = 0; i < 17 && f->spots < SPOTS_MAX; ++i){
    struct Spot* s = &f->spot[f->spots++];
    int c = i ? fx_mul(fx_cos(i * 512 + (i > 8) * 256) * (i > 8 ? 13 : 10) / 2, part) : 0;
    int u = i ? fx_mul(fx_sin(i * 512 + (i > 8) * 256) * (i > 8 ? 13 : 10) / 2, part) : 0;
    s->x = x + fx_mul(rx, c) + fx_mul(ux, u);
    s->y = y + fx_mul(uy, u);
    s->z = z + fx_mul(rz, c) + fx_mul(uz, u);
    s->size = (short)fx_mul(i > 8 ? 60 : i ? 100 : 190, part);
    s->colour = 0;
    s->glow = 0;
    s->over = 0;
  }
  static short sizes[3] = {720, 420, 230};
  static short tones[3] = {0x7BE, 0xBDF, 0xFFF};
  for (int i = 0; i < count && f->spots < SPOTS_MAX; ++i){
    struct Spot* s = &f->spot[f->spots++];
    int a = i * ANGLE_COUNT / RING_SPOTS;
    int c = STAR_SHINES ? 0 : fx_mul(fx_cos(a) * STAR_ROUND, part);
    int u = STAR_SHINES ? 0 : fx_mul(fx_sin(a) * STAR_ROUND, part);
    int beat = fx_sin(a * 3 + g_ticks * 5 & ANGLE_MASK) >> 14;           /* light runs round in it, slowly */
    s->x = x + fx_mul(rx, c) + fx_mul(ux, u);
    s->y = y + fx_mul(uy, u);
    s->z = z + fx_mul(rz, c) + fx_mul(uz, u);
    s->size = (short)fx_max(fx_mul(STAR_SHINES ? sizes[i] : 42, part), 8);
    s->colour = STAR_SHINES ? tones[i] : (short)(i & 1 ? 0xDEF : 0xFDC);
    s->glow = (short)(STAR_SHINES ? 8 : 5 + beat);
    s->over = 0;
  }
}

static void edge_sky(struct Frame* f){
  static short tones[4] = {0xFFF, 0xFDC, 0xDEF, 0xFCE};
  if (!edge_dir[1]) strew_edge();
  int glow = STAR_SHINES ? 2 : 5;
  for (int i = 0; i < EDGE_STARS; ++i){
    int beat = fx_sin((g_ticks * 7 + i * 971) & ANGLE_MASK) >> 14;
    sky_spot(f, edge_dir[i * 3], edge_dir[i * 3 + 1], edge_dir[i * 3 + 2], i % 9 ? 26 + (i & 15) : 60, tones[i & 3], fx_clamp(glow + beat, 1, 8));
  }
  edge_star(f);
}

void sky_draw(struct Frame* f){
  static short tones[6] = {0xFFF, 0xEFF, 0xDFE, 0xFED, 0xCDF, 0xFFD};
  weather_draw(f);
  if (win_realm == SB_EDGE) edge_sky(f);
  if (win_realm != SB_SURFACE || deep > 200 || g_lighting->under || weather_cloud() > 215) return;
  if (!stars_ready) strew_stars();
  /* The sun goes round in the day's two thirds, the moon in the rest, both aslant. */
  int up = sb.time < NIGHT_FROM;
  int ang = up ? sb.time * (ANGLE_COUNT / 2) / NIGHT_FROM : (sb.time - NIGHT_FROM) * (ANGLE_COUNT / 2) / (DAY_TICKS - NIGHT_FROM);
  int y = (fx_sin(ang) * 3) >> 2;
  int x = fx_cos(ang);
  int z = fx_sin(ang) * 2 / 3;
  if (up){
    int low = y < 22000;
    sky_spot(f, x, y, z, low ? 260 : 210, low ? 0x5AF : 0xBEF, 7);
    sky_spot(f, x, y, z, 68, low ? 0x8DF : 0xEFF, 8);
  } else {
    sky_spot(f, x, y, z, 190, 0xFED, 6);
    sky_spot(f, x, y, z, 54, 0xFFF, 8);
  }
  int dark = sky_night();
  if (dark < 60) return;
  int count = STARS * dark / 256;
  for (int i = 0; i < count; ++i){
    int glow = fx_sin((g_ticks * 9 + i * 971) & ANGLE_MASK) >> 14;
    sky_spot(f, star_dir[i * 3], star_dir[i * 3 + 1], star_dir[i * 3 + 2], star_size[i], tones[i % 6], fx_clamp(3 + dark / 64 + glow, 1, 8));
  }
}
