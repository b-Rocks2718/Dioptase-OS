/* Render the same flight on the host and on one bare Dioptase core. The
 * scalar host checks window offsets and interpolation independently.
 * Include depth in the comparison, even where identical colours hide a hit. */
#include "../../view.h"
#include "../../land.h"
#include "../../land_load.h"
#include "../../plat.h"
#ifdef HOST_BUILD
#include "../host/host.h"
#else
/* Below the 128 MiB RAM limit and above the descending test stack. The
 * runner puts byte lengths and aligned immutable data in two 16 MiB slots. */
#define LAND_SLOT 0x01000000
#define GRAIN_SLOT 0x02000000
#define ARENA 0x03000000
#define LIMIT 0x07f00000
#define PAGE 4096
static unsigned alloc = ARENA;
void measure_begin(void);
void measure_end(void);

/* All maps remain live until halt, with length checked by the real loader. */
void* plat_map_file(char* name, int* bytes){
  int slot = name[16] == 'g' ? GRAIN_SLOT : LAND_SLOT;
  *bytes = *(int*)slot;
  return (void*)(slot + PAGE);
}

/* The emulator starts the unused arena zeroed. */
void* plat_shared_pages(unsigned bytes){
  if (bytes > LIMIT - alloc) return NULL;
  unsigned a = alloc;
  alloc += (bytes + PAGE - 1) & ~(PAGE - 1);
  return (void*)a;
}

/* With a single core and no fork, private scratch may use the same
 * zeroed arena as the other test allocations. */
void* plat_alloc(unsigned bytes){ return plat_shared_pages(bytes); }

/* Separate pages simplify the test allocator for tiny stamp tables. */
void* plat_shared_alloc(unsigned bytes){ return plat_shared_pages(bytes); }

/* The loader propagates its error to main, whose result is visible at halt. */
void plat_log(char* fmt, int* args){ (void)fmt; (void)args; }
#endif

static struct Hour hour;
static struct Camera cam;
static unsigned short pixels[75520];
static unsigned short depths[75520];

/* A horizontal view that turns across the compass seam and into other
 * quadrants, tilts down, and passes through a moving window boundary. */
static void aim(int angle, int pitch){
  int c = fx_cos(angle), s = fx_sin(angle);
  int cp = fx_cos(pitch), sp = fx_sin(pitch);
  cam.ahead[0] = c * cp >> 14;
  cam.ahead[1] = s * cp >> 14;
  cam.ahead[2] = sp;
  cam.up[0] = -c * sp >> 14;
  cam.up[1] = -s * sp >> 14;
  cam.up[2] = cp;
  cam.right[0] = s;
  cam.right[1] = -c;
}

/* Warm up outside the measurement window. The camera passes over a shore
 * with terrain in all directions. No dependence on an OS clock or devices. */
int main(void){
  fx_init();
  if (land_init() || land_open() || relief_init() || sky_init() || march_init()) return 1;
  land_unpack(0, LAND_BLOCKS);
  g_pic = pixels;
  g_deep = depths;
  hour.sun_yaw = DEGREES(25);
  hour.sun_up = DEGREES(18);
  hour.sun.r = 215;
  hour.sun.g = 180;
  hour.sun.b = 160;
  hour.sky.r = 70;
  hour.sky.g = 85;
  hour.sky.b = 108;
  hour.haze = 2300;
  hour.clouds = 6;
  hour.mist = 9;
  hour.sky_top = 0x155aab;
  hour.sky_middle = 0x6aa8dc;
  hour.sky_low = 0xf0dcc0;
  hour.glow = 0xfff3c8;
  hour.water_shoal = 0x35bcb7;
  hour.water_deep = 0x103458;
  cam.focal = FOCAL;
  cam.x = M(900);
  cam.y = M(3300);
  cam.z = land_surface(cam.x, cam.y) + M(90);
  relief_hour(&hour);
  relief_follow(&cam, 1);
  sky_paint(&hour, RING_TURN, 0);
  unsigned total = 0;
  /* Keep the six-view timing comparable. The remaining frames exercise
   * adjacent jobs, ridge reuse, column pairs and a return to full detail. */
  for (int n = 0; n < 23; ++n){
    cam.x += CM(75);
    cam.y += CM(20);
    /* Submerge the same terrain under a virtual plane. Cross both sides
     * of the ripple band and return to air on a camera cut. */
    if (n == 12) cam.z = land_ground(cam.x, cam.y) + M(14);
    if (n >= 12) march_dive(&cam, n == 12 ? M(7) : n == 13 ? CM(4) : 0, n == 14);
    if (n >= 20){
      /* Force the same patch through all three animated finishes.
       * Refresh the eastward field of view and include a shallow
       * molten bank, aurora at night and spores through an odd split. */
      int x = cam.x >> CELL_SHIFT, y = cam.y >> CELL_SHIFT;
      hour.biome = n == 20 ? BIOME_CALDERA : n == 21 ? BIOME_CRYO : BIOME_TAKEN;
      hour.night = n == 21 ? 256 : 0;
      hour.clouds = 5;
      relief_hour(&hour);
      if (n == 20){
        for (int j = -4; j <= 4; ++j) for (int i = 3; i < 11; ++i){
          int a = LAND_AT(x+i, y+j);
          g_ground[a] = g_sea;
          g_water[a] = (i-2)*4;
          g_cover[a] = COVER_CRUST;
        }
      }
      land_changed(x+2, y-5, x+11, y+5);
      sky_range(&hour, RING_TURN-145, 290, n);
      cam.z = HEIGHT_TO_FIX(g_sea) + M(20);
      aim(0, n == 20 ? DEGREES(-33) : n == 21 ? DEGREES(16) : DEGREES(-6));
    } else if (n == 19){
      /* Pitch through the opposite pole into the overhead cloud bank. */
      aim(DEGREES(30), DEGREES(85));
    } else if (n == 18){
      /* The ordinary ring stops short of vertical. A low dive must
       * still return a depth at and around the point under the eye. */
      hour.rain = 0;
      aim(DEGREES(30), DEGREES(-90));
    } else if (n == 17){
      /* A thunderhead lighting both sky and reflected water. */
      hour.rain = 16;
      hour.clouds = 15;
      cam.z = land_surface(cam.x, cam.y) + M(45);
      aim(hour.sun_yaw, DEGREES(4));
      sky_paint(&hour, RING_TURN, 90);
    } else if (n >= 15){
      /* Sweep from a horizon crossing to the pole. Both colours and
       * occlusion must match across the direct projection's bands. */
      cam.z = HEIGHT_TO_FIX(g_sea) + M(3400);
      aim(DEGREES(5), n == 15 ? DEGREES(-12) : DEGREES(-83));
    } else if (n < 6) aim(n * DEGREES(60), DEGREES(-12) - n * DEGREES(2));
    else {
      aim(DEGREES(5), DEGREES(-10));
      march_quality(n < 9 ? 2 : n < 11 ? 8 : 0, n + 1);
    }
#ifndef HOST_BUILD
    if (n < 6) measure_begin();
#endif
    relief_time(n);
    relief_follow(&cam, 0);
    sky_paint(&hour, 4, n);
    march_begin(&cam, &hour, n == 17 ? 90 : n);
    int width = n == 10 && g_paired ? 7 : 8;
    if (n < 6) march_columns(0, g_columns);
    else for (int i = 0; i < g_columns; i += width) march_columns(i, fx_min(i + width, g_columns));
#ifdef HOST_BUILD
    warp_rows(&cam, 0, VIEW_H);
#else
    /* Split through both a ring tile and a cloud sample, testing row
     * ownership against the uninterrupted host reference. */
    if (n >= 15){
      warp_rows(&cam, 0, 117);
      warp_rows(&cam, 117, VIEW_H);
    } else warp_rows(&cam, 0, VIEW_H);
    if (n < 6) measure_end();
#endif
    if (n == 18){
      for (int j = -24; j <= 24; ++j) for (int i = -24; i <= 24; ++i){
        if (!depths[VIEW_W * (VIEW_H / 2 + j) + VIEW_W / 2 + i]){
#ifdef HOST_BUILD
          printf("low dive missed ground at offset (%d,%d) below the eye\n", i, j);
#endif
          return 3;
        }
      }
    }
    if (n == 16 && (!depths[VIEW_W * (VIEW_H / 2) + VIEW_W / 2] || g_columns)){
#ifdef HOST_BUILD
      printf("high view missed the ground below the eye or used a polar ray\n");
#endif
      return 2;
    }
    for (int i = 0; i < VIEW_W * VIEW_H; ++i)
      total = total * 31 + ((unsigned)depths[i] << 16 | pixels[i]);
  }
  /* Every front paints the land in its own way: some tiles of each level, at a place of its own. */
  static short fronts[BIOMES][2] = {{1430,3990}, {3400,3860}, {4720,1250}, {6380,3520}, {2250,6350}, {7560,6890}};
  march_dive(&cam, 0, 1);
  for (int i = 0; i < BIOMES; ++i){
    hour.biome = (short)i;
    hour.night = 0;
    hour.sun_up = DEGREES(12 + 5 * i);
    relief_hour(&hour);
    cam.x = M(fronts[i][0]);
    cam.y = M(fronts[i][1]);
    cam.z = land_surface(cam.x, cam.y) + M(30);
    int jobs = relief_prepare(&cam, RELIEF_CUT, 0);
    for (int j = i; j < jobs; j += 9) relief_job(j);
    for (int j = 0; j < WINDOW_WORDS; ++j){
      for (int k = 0; k < LEVELS; ++k) total = total * 31 + g_window[k][j];
      total = total * 31 + g_floor[j];
    }
  }
#ifdef HOST_BUILD
  printf("%08x\n", total & 0x7fffffff);
#endif
#ifdef HOST_BUILD
  return 0;
#else
  return (int)(total & 0x7fffffff);
#endif
}
