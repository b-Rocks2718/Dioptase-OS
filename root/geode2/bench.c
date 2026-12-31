/* Measuring the renderer on the machine it is made for (bench.h). */
#include "../crt/sys.h"
#include "geo.h"
#include "assets.h"
#include "frame.h"
#include "models.h"
#include "crew.h"
#include "bench.h"
#include "sand.h"
#include "win.h"
#include "air.h"
#include "game.h"
#include "plat.h"

/* Write a number into the frame with its lowest digit at x. */
static void number(struct Frame* f, int x, int y, int n){
  if (n < 0) n = -n;
  do {
    struct Flat* t = &f->flat[f->flats];
    f->flats += 1;
    t->kind = FLAT_ICON;
    t->what = (short)(ICON_FONT_0 + n % 10);
    t->x = (short)x;
    t->y = (short)y;
    t->fade = 0;
    x -= 11;
    n /= 10;
  } while (n > 0);
}

/* Where from: x, y, z of the eye's block, tilt. */
#define PLACES 6
static int places[24] = {
  85, 37, 120, 0,
  110, 60, 175, -60,
  60, 42, 66, -90,
  168, 37, 120, 20,
  120, 90, 120, -200,
  70, 38, 150, 30};
/* At each stop turn at the same rate per picture. Count complete presentations
 * in three seconds of VGA time. Each line ends in the last sharing step. */
#define STOP_FRAMES 180
#define PAGE_ROWS 13
static int shown[2][LAMPS_MAX];
static int busy[2][LAMPS_MAX];
static int detail[2][LAMPS_MAX];
static int marks[LAMPS_MAX];

/* The sampler has one column of results. Underwood has dark on the left and
 * lit on the right, in file order, paged if a later world has more lamps. */
static void table(struct Frame* f, int round, int total, int n){
  int start = n ? (n - 1) / PAGE_ROWS * PAGE_ROWS : 0;
  for (int side = 0; side <= round; ++side){
    int end = side == round ? n : fx_min(total, start + PAGE_ROWS);
    for (int k = start; k < end; ++k){
      int y = 8 + (k - start) * 16;
      number(f, 40 + side * 160, y, shown[side][k]);
      number(f, 100 + side * 160, y, busy[side][k]);
      number(f, 130 + side * 160, y, detail[side][k]);
    }
  }
}

/* Drain the last draw before reading the totals or changing shared lighting.
 * Each stop begins from the marked yaw, at the same eye height as the player. */
static void measure(int sampler, int round, int total){
  for (int p = 0; p < total; ++p){
    int begin = crew_shown();
    int work = crew_busy();
    int from = get_vga_frame_counter();
    for (int i = 0; (int)get_vga_frame_counter() - from < STOP_FRAMES; ++i){
      struct Frame* f = crew_frame();
      int yaw = 0;
      if (sampler){
        f->cam.x = places[p * 4] * FIX_ONE + FIX_HALF;
        f->cam.y = places[p * 4 + 1] * FIX_ONE - 20000;
        f->cam.z = places[p * 4 + 2] * FIX_ONE + FIX_HALF;
        f->cam.pitch = places[p * 4 + 3];
      } else {
        struct Mark* m = &g_marks[marks[p]];
        f->cam.x = m->x;
        f->cam.y = m->y + EYE_HEIGHT;
        f->cam.z = m->z;
        f->cam.pitch = 0;
        yaw = m->yaw;
      }
      f->cam.yaw = (yaw + i * 8) & ANGLE_MASK;
      f->view = tables_view(f->cam.y, f->cam.pitch);
      f->models = 0;
      f->spots = 0;
      f->flats = 0;
      number(f, 300, 4, sampler ? p : g_marks[marks[p]].p[0]);
      table(f, round, total, p);
      tables_sky(f->view);
      g_view = f->view;
      crew_draw();
    }
    crew_wait();
    int n = fx_max(crew_shown() - begin, 1);
    shown[round][p] = n * TICKS / STOP_FRAMES;
    busy[round][p] = (crew_busy() - work) / n;
    detail[round][p] = crew_detail();
  }
}

/* Present each page long enough to read the last entry before leaving. */
static void results(int round, int total){
  for (int start = 0; start < total; start += PAGE_ROWS){
    for (int i = 0; i < 300; ++i){
      struct Frame* f = crew_frame();
      f->flats = 0;
      f->models = 0;
      f->spots = 0;
      f->view = g_view;
      table(f, round, total, fx_min(start + PAGE_ROWS, total));
      crew_draw();
    }
  }
  crew_wait();
}

/* Update both the palette and cached faces before the timed pass. */
static void set_day(int day){
  for (int k = 0; k < 4; ++k) g_lighting->awake[k] = day;
  while (air_day(day));
  for (int k = 0; k < 8; ++k) air_crystal(k, day);
  while (air_step());
}

void bench(int* numbers, int count){
  for (int i = 0; i < 200; ++i){
    struct Frame* f = crew_frame();
    f->cam.x = 85 * FIX_ONE;
    f->cam.y = 37 * FIX_ONE;
    f->cam.z = 120 * FIX_ONE;
    f->view = tables_view(f->cam.y, 0);
    tables_sky(f->view);
    g_view = f->view;
    f->flats = 0;
    for (int k = 0; k < count; ++k) number(f, 60, 8 + 16 * k, numbers[k]);
    crew_draw();
  }
  crew_wait();
  test_syscall(0);
  measure(1, 0, PLACES);
  results(0, PLACES);

  if (world_read("/geode2/data/underwood.geo")) return;
  int lamps = 0;
  for (int i = 0; i < g_mark_count; ++i){
    if (g_marks[i].kind != MARK_LAMP) continue;
    if (lamps == LAMPS_MAX){
      plat_log("geode2 bench: Underwood has more lamp marks than LAMPS_MAX allows\n", NULL);
      return;
    }
    marks[lamps++] = i;
  }
  if (!lamps){
    plat_log("geode2 bench: expected lamp marks in underwood.geo, found none\n", NULL);
    return;
  }
  crew_job(JOB_COLUMNS, 0, WORLD_W / 8);
  air_world(WORLD_UNDERWOOD);
  set_day(0);
  light_begin();
  light_world();
  measure(0, 0, lamps);
  set_day(256);
  crew_job(JOB_FACES, 0, WORLD_W / 2);
  measure(0, 1, lamps);
  results(1, lamps);
}

/* Find a reproducible eye in free space, sometimes against a wall or in a
 * passage. Water can be sparse, so also keep one known wet eye if there is one. */
static void test_eye(struct Camera* cam, unsigned* seed, int n, struct Camera* wet){
  int x = 0;
  int y = 0;
  int z = 0;
  for (int tries = 0; tries < 4096; ++tries){
    x = fx_random(seed, WORLD_W);
    y = fx_random(seed, MARCH_SKY);
    z = fx_random(seed, WORLD_W);
    if (VOX(x, y, z) != BLOCK_AIR) continue;
    if (n % 4 == 0 && tries < 2048 && !DRAWN(world_get(x + 1, y, z))) continue;
    if (n % 4 == 1 && tries < 2048 && (!DRAWN(world_get(x, y - 1, z)) || !DRAWN(world_get(x, y + 4, z)))) continue;
    break;
  }
  cam->x = x * FIX_ONE + (n % 4 == 0 ? FIX_MASK : fx_random(seed, FIX_ONE));
  cam->y = y * FIX_ONE + fx_random(seed, FIX_ONE);
  cam->z = z * FIX_ONE + fx_random(seed, FIX_ONE);
  if (n % 4 == 2 && wet->y){
    cam->x = wet->x;
    cam->y = wet->y;
    cam->z = wet->z;
  }
  cam->yaw = fx_random(seed, ANGLE_COUNT);
  cam->pitch = fx_random(seed, 2 * PITCH_MAX + 1) - PITCH_MAX;
  if (n % 7 == 0) cam->pitch = 0;
  if (n % 7 == 1) cam->pitch = -PITCH_MAX;
  if (n % 7 == 2) cam->pitch = PITCH_MAX;
}

/* Compare even unused fan entries, poisoned alike before both passes. A stray
 * store past the requested rows matters to another worker. */
static int difference(int n, char* what, unsigned short* ref, unsigned short* got, int count){
  for (int i = 0; i < count; ++i){
    if (ref[i] == got[i]) continue;
    int args[6];
    args[0] = n;
    args[1] = (int)what;
    args[2] = i;
    args[3] = ref[i];
    args[4] = got[i];
    args[5] = g_render_step;
    plat_log("geode2 selftest view %d %s[%d] expected %x, drew %x at step %d\n", args);
    return 1;
  }
  return 0;
}

int bench_land(int seed){
  sand_on = 1;
  blocks_use(SET_SAND);
  air_world(WORLD_ISLAND);
  for (int k = 0; k < 4; ++k) g_lighting->awake[k] = 256;
  while (air_day(256));
  return win_open(SB_SURFACE, (unsigned)seed, 175 + seed * 1000, -91 - seed * 700);
}

/* Draw two overlapping figures on an empty fan so a nearby wall cannot
 * mask a missed voxel. Angles include axis-aligned rays and both signs of
 * pitch. The second view also tests the flash palette and a different pose.
 * The fourth adds submerged terrain to exercise paired model columns. */
static int test_figures(int n, unsigned short* fan, unsigned short* deep, unsigned short* ref, unsigned short* pic){
  static struct Frame f;
  f.cam.x = WORLD_W / 2 * FIX_ONE;
  f.cam.y = WORLD_H / 2 * FIX_ONE;
  f.cam.z = WORLD_W / 2 * FIX_ONE;
  f.cam.yaw = 0;
  f.cam.pitch = n == 0 ? 0 : n == 1 ? -125 : 103;
  f.models = 2;
  for (int i = 0; i < f.models; ++i){
    struct ModelDraw* m = &f.model[i];
    m->model = i ? MODEL_WYRM_HEAD : MODEL_ROOT_BULB;
    m->pose = i ? (n == 1 ? POSE_WYRM_HEAD_SHUT : POSE_WYRM_HEAD_OPEN) : POSE_ROOT_BULB_SPLIT;
    m->x = f.cam.x + (i ? 6 : 10) * FIX_ONE;
    m->y = f.cam.y - (i ? 2 : 3) * FIX_ONE;
    m->z = f.cam.z + (i ? -FIX_ONE : FIX_ONE);
    m->yaw = (n * 773 + i * ANGLE_QUARTER) & ANGLE_MASK;
    m->hue = n == 1 && i ? HUE_FLASH : HUE_OWN;
    m->bright = 170;
  }
  if (n == 3) air_water(1);
  g_view = tables_view(f.cam.y, f.cam.pitch);
  f.view = g_view;
  tables_sky(g_view);
  for (int plain = 1; plain >= 0; --plain){
    g_render_plain = plain;
    fill_words((unsigned*)g_fan, SKY_BIT * 0x00010001u, FAN_BYTES / 4);
    fill_words((unsigned*)g_depth, DEPTH_FAR * 0x00010001u, FAN_BYTES / 4);
    render_begin(&f.cam);
    models_begin(&f);
    for (int i = 0; i < g_view->item_count; ++i){
      if (n == 3) render_item(i);
      models_item(i);
    }
    render_present(plain ? ref : pic, 0, VIEW_H);
    if (plain){
      copy_words((unsigned*)fan, (unsigned*)g_fan, FAN_BYTES / 4);
      copy_words((unsigned*)deep, (unsigned*)g_depth, FAN_BYTES / 4);
    }
  }
  int used = 0;
  while (used < FAN_BYTES / 2 && deep[used] == DEPTH_FAR) used += 1;
  if (used == FAN_BYTES / 2){
    plat_log("geode2 selftest figure view %d: no reference voxels, check model poses and camera\n", &n);
    return 1;
  }
  return difference(n, "figure fan", fan, g_fan, FAN_BYTES / 2) ||
    difference(n, "figure depth", deep, g_depth, FAN_BYTES / 2) ||
    difference(n, "figure picture", ref, pic, VIEW_W * VIEW_H);
}

/* Run alone after loading and lighting the world. Both passes own the complete
 * fan. Change the day once between views so the cached faces stay consistent. */
int bench_selftest(char* count){
  int views = 0;
  if (count){
    while (*count >= '0' && *count <= '9' && views < 1000000){
      views = views * 10 + *count - '0';
      count += 1;
    }
    if (*count || views <= 0){
      plat_log("geode2 selftest expects a positive decimal view count\n", NULL);
      return 1;
    }
  } else views = 24;
  unsigned seed = 1;
  struct Camera wet;
  wet.y = 0;
  for (int z = 0; z < WORLD_W && !wet.y; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      unsigned w = g_march[CELL(x, z)];
      if (!(w & MARCH_WATER)) continue;
      wet.x = x * FIX_ONE + FIX_HALF;
      wet.y = (int)MARCH_LOW(w) * FIX_ONE - FIX_HALF;
      wet.z = z * FIX_ONE + FIX_HALF;
      break;
    }
  }
  unsigned short* fan = (unsigned short*)plat_alloc(FAN_BYTES);
  unsigned short* deep = (unsigned short*)plat_alloc(FAN_BYTES);
  unsigned short* pic = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
  unsigned short* ref = (unsigned short*)plat_alloc(VIEW_W * VIEW_H * 2);
  if (!fan || !deep || !pic || !ref){
    plat_log("geode2 selftest cannot allocate reference fan, depth and pictures\n", NULL);
    return 1;
  }
  for (int n = 0; n < views; ++n){
    if (n && n == views / 2){
      for (int i = 0; i < 4; ++i) g_lighting->awake[i] = 0;
      while (air_day(0));
      light_day(0, WORLD_W);
      light_faces(0, WORLD_W);
    }
    struct Camera cam;
    test_eye(&cam, &seed, n, &wet);
    air_water(n % 4 == 2);
    air_lamp(fx_random(&seed, 13) * FIX_ONE);
    g_view = tables_view(cam.y, cam.pitch);
    tables_sky(g_view);
    /* Stride through all four settings even in short runs. Rotate the
     * order so that underwater views (every fourth) exercise each. */
    g_render_step = (n + n / DETAIL_STEPS) % DETAIL_STEPS;
    for (int plain = 1; plain >= 0; --plain){
      g_render_plain = plain;
      fill_words((unsigned*)g_fan, 0x55555555, FAN_BYTES / 4);
      fill_words((unsigned*)g_depth, 0xAAAAAAAA, FAN_BYTES / 4);
      render_begin(&cam);
      for (int i = 0; i < g_view->item_count; ++i) render_item(i);
      for (int r = 0; r < VIEW_H; r += 8) render_present(plain ? ref : pic, r, fx_min(r + 8, VIEW_H));
      if (plain){
        copy_words((unsigned*)fan, (unsigned*)g_fan, FAN_BYTES / 4);
        copy_words((unsigned*)deep, (unsigned*)g_depth, FAN_BYTES / 4);
      }
    }
    if (difference(n, "fan", fan, g_fan, FAN_BYTES / 2) ||
        difference(n, "depth", deep, g_depth, FAN_BYTES / 2) ||
        difference(n, "picture", ref, pic, VIEW_W * VIEW_H)) return 1;
  }
  int args[6] = {0};
  g_render_step = 0;
  for (int n = 0; n < 4; ++n) if (test_figures(n, fan, deep, ref, pic)) return 1;
  args[0] = views;
  plat_log("geode2 selftest passed %d views\n", args);
  return 0;
}
