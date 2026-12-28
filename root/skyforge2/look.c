/* A repeatable flight for the renderer. On Dioptase run skyforge2 look PASS
 * SECONDS [BIOME [HOUR]]. On the host use look ROOT OUTDIR PASS [BIOME [HOUR]]
 * with PASS 0..8 for the original courses or 9 for the selected biome
 * for sixty pictures ten beats apart. The workers unpack the same asset
 * used for flight before the first camera height is sampled. */
#include "crew.h"
#include "day.h"
#include "land.h"
#include "land_load.h"
#include "plat.h"
#ifdef HOST_BUILD
#include "tools/host/host.h"
#else
#include "../crt/sys.h"
#include "screen.h"
#endif

#define REPORT "/skyforge2/look.txt"
#define BEATS 60

/* Nine passes, including two hard turns and a climb. Metres and degrees. */
static int pass[9][6] = {
  {900,3300,90,25,-12,18}, {3300,3600,160,30,-14,38},
  {4300,2400,60,-110,-7,7}, {3200,800,16,-110,-12,7},
  {1500,3900,7,45,-6,18}, {4100,4100,3400,210,-72,42},
  {1900,3900,32,5,-8,25}, {1900,3900,16,5,-8,25},
  {4300,4500,1400,208,8,42}
};
/* Optional route 9 visits the front selected on the command line.
 * Columns are east, north, height above ground, yaw, pitch and hour. */
static int front[BIOMES][6] = {
  {1430,3990,90,0,-13,0}, {3400,3860,125,12,-14,4},
  {4720,1250,120,112,-15,2}, {6380,3520,155,12,-18,3},
  {2250,6350,200,120,-4,7}, {7560,6890,140,175,-13,5}
};
static int hour_override = -1;

/* The axes of an eye from its angles. */
static void aim(struct Camera* c, int yaw, int pitch, int roll){
  int cy = fx_cos(yaw), sy = fx_sin(yaw), cp = fx_cos(pitch), sp = fx_sin(pitch), cr = fx_cos(roll), sr = fx_sin(roll);
  int right[3] = {sy, -cy, 0};
  int up[3] = {-(cy * sp >> 14), -(sy * sp >> 14), cp};
  c->ahead[0] = (short)(cy * cp >> 14);
  c->ahead[1] = (short)(sy * cp >> 14);
  c->ahead[2] = (short)sp;
  for (int i = 0; i < 3; ++i){
    c->right[i] = (short)((right[i] * cr - up[i] * sr) >> 14);
    c->up[i] = (short)((up[i] * cr + right[i] * sr) >> 14);
  }
}

/* The normal route has a 360 m radius at 45 m/s. The last two turn
 * 65 degrees per second at cruise and boost, 90 and 155 m/s. */
static void flight(struct Frame* f, int place, int t){
  int* p = place == 9 ? front[g_biome] : pass[place];
  struct Camera* c = &f->cam;
  struct Hour* h = &f->hour;
  int start = DEGREES(p[3]), yaw = start + t * 2173 / 100;
  int radius = 1440;                /* quarter metres */
  if (place == 6 || place == 7){
    yaw = start + t * DEGREES(65) / BEATS;
    radius = place == 6 ? 317 : 547;
    /* Repaint small impact sites on the inside of the turn. Exercise
     * the same dirty queues as frequent explosions without changing
     * the flight path on subsequent laps. */
    if (t && !(t & 3)){
      int x = (c->x >> CELL_SHIFT) + (fx_cos(yaw) >> 11);
      int y = (c->y >> CELL_SHIFT) + (fx_sin(yaw) >> 11);
      land_changed(x-1, y-1, x+1, y+1);
    }
  }
  c->x = M(p[0]) + (fx_sin(yaw) - fx_sin(start)) * radius;
  c->y = M(p[1]) + (fx_cos(start) - fx_cos(yaw)) * radius;
  c->z = (place == 5 ? HEIGHT_TO_FIX(g_sea) : land_surface(c->x, c->y)) + M(p[2]);
  if (place == 8){
    c->z = M(p[2]) + t * M(3) / 2;
    c->x -= t * M(1);
  }
  c->focal = FOCAL;
  aim(c, yaw, DEGREES(p[4]) - (place == 8 ? t * 17 : 0), place == 6 || place == 7 ? DEGREES(-34) : fx_sin(t * 100) >> 2);
  f->time = t;
  f->reset = !t;
  if (hour_override >= 0){
    day_light(hour_override * 256, h);
    return;
  }
  int low = p[5] < 25 ? (25 - p[5]) * 10 : 0;
  h->sun_yaw = low > 120 ? DEGREES(-110) : DEGREES(115);
  h->sun_up = DEGREES(p[5]);
  h->sun.r = 226;
  h->sun.g = 206 - low / 4;
  h->sun.b = 172 - low * 3 / 8;
  h->sky.r = 66 + low / 8;
  h->sky.g = 74;
  h->sky.b = 100;
  h->sky_top = 0x2a62b4;
  h->sky_middle = 0x6aa8dc;
  h->sky_low = low > 120 ? 0xf6b884 : low ? 0xf0dcc0 : 0xd2e4ea;
  h->glow = low > 120 ? 0xffc070 : 0xfff2d0;
  h->water_deep = 0x0e4a6e;
  h->water_shoal = 0x3aa8a0;
  h->haze = 2600;
  h->clouds = place == 8 ? 11 : 7;
  h->mist = p[5] == 18 ? 9 : p[5] == 7 ? 4 : 0;
}

#ifndef HOST_BUILD
static char report[256];
static int used;

/* Append one labelled nonnegative decimal measurement. */
static void field(char* name, int n){
  while (*name) report[used++] = *name++;
  int div = 1;
  while (div <= n / 10) div *= 10;
  for (; div; div /= 10) report[used++] = '0' + n / div % 10;
}

/* Exclude the initial load. Sample the display's own frame count so that
 * waits, late pictures and the cost of moving the camera all count. */
static int measure(int place, int seconds){
  int ticks[STAGES];
  for (int i = 0; i < STAGES; ++i) ticks[i] = crew_time(i);
  int start = get_vga_frame_counter();
  int elapsed = 0, first = crew_shown();
  while (!plat_interrupted && elapsed < BEATS * seconds){
    flight(crew_frame(), place, elapsed + 1);
    crew_draw();
    elapsed = (int)get_vga_frame_counter() - start;
  }
  /* Include the last copy and its elapsed time in the sample. */
  crew_wait();
  elapsed = (int)get_vga_frame_counter() - start;
  int n = crew_shown() - first;
  if (!n || !elapsed) return 0;
  field("pass ", place);
  field(" pictures ", n);
  field(" refreshes ", elapsed);
  field(" fps x100 ", n * BEATS * 100 / elapsed);
  field(" total jiffies land ", crew_time(LAND_STAGE) - ticks[LAND_STAGE]);
  field(" rays ", crew_time(RAY_STAGE) - ticks[RAY_STAGE]);
  field(" bands ", crew_time(BAND_STAGE) - ticks[BAND_STAGE]);
  field(" copy ", crew_time(COPY_STAGE) - ticks[COPY_STAGE]);
  report[used++] = '\n';
  return plat_write_file(REPORT, report, used);
}
#endif

/* User-mode entry. Share every allocation before starting the workers and
 * keep Ctrl-C pending until the parent can shut them down in order. */
#ifndef HOST_BUILD
#define main look_main              /* main.c calls it for `skyforge2 look` */
#endif
/* Shows a place, for some seconds on the machine or as a picture on the host. */
int main(int argc, char** argv){
  int status = 0;
#ifdef HOST_BUILD
  if (argc < 3){ printf("look ROOT OUTDIR PASS [BIOME [HOUR]]\n"); return 1; }
  host_root = argv[1];
  int place = argc > 3 ? atoi(argv[3]) : 0;
#else
  int place = argc > 2 ? argv[2][0] - '0' : 0;
  int seconds = argc > 3 ? argv[3][0] - '0' : 3;
  if (seconds < 1 || seconds > 9) seconds = 3;
  plat_interrupt_hold();
#endif
  if (place < 0 || place > 9) place = 0;
  if (place == 9 || argc > 4){
    g_biome = argc > 4 ? fx_clamp(argv[4][0] - '0', 0, BIOMES-1) : 0;
    hour_override = argc > 5 ? fx_clamp(argv[5][0] - '0', 0, NIGHT_STAGE) : front[g_biome][5];
  }
  fx_init();
  if (land_init() || land_open() || crew_init()){
    plat_log("skyforge2 look: check shared memory, data/land.dat and data/grain.dat\n", NULL);
    plat_shared_forget();
    return 1;
  }
  plat_shared_touch();
  plat_shared_forget();
#ifndef HOST_BUILD
  screen_open();
#endif
  crew_start();
  crew_unpack();
#ifndef HOST_BUILD
  plat_interrupt_take();
#endif
  flight(crew_frame(), place, 0);
  crew_draw();
#ifdef HOST_BUILD
  for (int i = 0; i < 60; ++i){
    char path[512];
    if (i){
      flight(crew_frame(), place, i * 10);
      crew_draw();
    }
    sprintf(path, "%s/%03d.png", argv[2], i);
    host_png(path, crew_picture(), VIEW_W, VIEW_H, 2);
  }
#else
  status = measure(place, seconds);
#endif
  crew_stop();
#ifndef HOST_BUILD
  screen_close();
  if (status) plat_log("skyforge2 look: could not save /skyforge2/look.txt\n", NULL);
#endif
  return status;
}
