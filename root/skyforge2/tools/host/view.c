/* Draws places of the land on the development machine:
 *
 *   view -root SKYFORGE2 [-raw DIR] OUT.png X Y ABOVE YAW PITCH ROLL [SUN_YAW SUN_UP]
 *
 * metres above the ground or water there; degrees, yaw 0 looks east and 90 north, a positive roll leans to the right. */
#include "host.h"
#include "../../land.h"
#include "../../land_load.h"
#include "../../view.h"
#include "../../plat.h"

static unsigned short pic[VIEW_W * VIEW_H];
static unsigned short deep[VIEW_W * VIEW_H];

/* Read a test map in LAND_AT order when comparing an unpacked build. */
static void raw(char* dir, char* name, void* to, int bytes){
  char path[400];
  sprintf(path, "%s/%s", dir, name);
  void* f = fopen(path, "rb");
  if (!f || fread(to, 1, bytes, f) != (unsigned)bytes){ printf("cannot read %s\n", path); exit(1); }
  fclose(f);
}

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

/* Elapsed host time in seconds for the four drawing stages. */
static double clock_now(void){
  struct { int s; int n; } t;
  clock_gettime(1, &t);
  return t.s + t.n / 1e9;
}

/* Prefer the installed land, keeping -raw for regression comparisons. */
int main(int argc, char** argv){
  char* dir = 0;
  int a = 1;
  while (a + 1 < argc && argv[a][0] == '-' && argv[a][1] == 'r'){
    if (!strcmp(argv[a], "-root")) host_root = argv[a + 1];
    else dir = argv[a + 1];
    a += 2;
  }
  if (argc - a < 7){ printf("usage: view [-root GAME] [-raw DIR] OUT.png X Y ABOVE YAW PITCH ROLL [SUN_YAW SUN_UP]\n"); return 1; }
  char* out = argv[a++];
  int v[8] = {0, 0, 0, 0, 0, 0, 115, 18};
  for (int i = 0; i < 8 && a < argc; ++i) v[i] = atoi(argv[a++]);
  fx_init();
  if (land_init() || relief_init() || sky_init() || march_init()){ printf("cannot start\n"); return 1; }
  if (dir || !plat_exists("/skyforge2/data/land.dat")){
    if (!dir) dir = ".";
    raw(dir, "ground.raw", g_ground, LAND_CELLS * 2);
    raw(dir, "water.raw", g_water, LAND_CELLS * 2);
    raw(dir, "cover.raw", g_cover, LAND_CELLS);
    g_sea = HEIGHT(200);
  } else {
    if (land_open()) return 1;
    land_unpack(0, LAND_BLOCKS);
  }
  struct Hour h;
  memset(&h, 0, sizeof h);
  h.sun_yaw = DEGREES(v[6] * 1);
  h.sun_up = DEGREES(v[7]);
  int low = v[7] < 25 ? (25 - v[7]) * 10 : 0;   /* 0 high .. 250 low */
  h.sun.r = 226; h.sun.g = 206 - low / 4; h.sun.b = 172 - low * 3 / 8;
  h.sky.r = 66 + low / 8; h.sky.g = 74; h.sky.b = 100;
  h.sky_top = 0x2a62b4; h.sky_middle = 0x6aa8dc; h.sky_low = low > 120 ? 0xf6b884 : low ? 0xf0dcc0 : 0xd2e4ea; h.glow = low > 120 ? 0xffc070 : 0xfff2d0;
  h.water_deep = 0x0e4a6e; h.water_shoal = 0x3aa8a0;
  h.haze = 2600; h.clouds = 7;
  struct Camera c;
  c.x = M(v[0]); c.y = M(v[1]);
  c.z = land_surface(c.x, c.y) + M(v[2]);
  c.focal = FOCAL;
  aim(&c, DEGREES(v[3]), DEGREES(v[4]), DEGREES(v[5]));
  double t0 = clock_now();
  relief_hour(&h);
  double t1 = clock_now();
  relief_follow(&c, 1);
  sky_paint(&h, RING_TURN, 0);
  double t2 = clock_now();
  g_pic = pic; g_deep = deep;
  march_begin(&c, &h, 0);
  march_columns(0, g_columns);
  double t3 = clock_now();
  warp_rows(&c, 0, VIEW_H);
  double t4 = clock_now();
  printf("%s: %d columns; light %.1f ms, windows and sky %.1f, march %.2f, warp %.2f\n", out, g_columns, (t1 - t0) * 1e3, (t2 - t1) * 1e3, (t3 - t2) * 1e3, (t4 - t3) * 1e3);
  host_png(out, pic, VIEW_W, VIEW_H, 2);
  return 0;
}
