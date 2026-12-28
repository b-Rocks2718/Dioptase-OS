/* Check the streaming cache against a smooth ramp at the edge of every
 * published radius, then edit underneath the camera and dive into a cold
 * fine window. Interleave a pond change with an already published batch.
 * Run from the game directory with make windows.test. */
#include "../host/host.h"
#include "../../land.h"
#include "../../view.h"
#include "../../water.h"
#include "../../effort.h"

static struct Camera c;
static struct Hour h;

/* A stale wrap would substitute a height at least 128 m away on this ramp.
 * Allow the half-cell offset and less than a metre of grain in fine levels. */
static int check_edges(void){
  for (int k = 0; k < LEVELS; ++k){
    int reach = relief_reach(k);
    if (reach <= 0) continue;
    for (int i = 0; i < 4; ++i){
      int x = (c.x >> (14 + k)) + (i & 1 ? reach - 1 : 1 - reach);
      int y = (c.y >> (14 + k)) + (i & 2 ? reach - 1 : 1 - reach);
      int z = (g_window[k][WINDOW_AT(x, y)] >> 17) & 0x7ffe;
      int expected = HEIGHT(200) + fx_clamp(x * (1 << k) * 2 - HEIGHT(256), -HEIGHT(100), HEIGHT(600));
      if (fx_abs(z - expected) > HEIGHT(4)){
        printf("stale level %d tile at %d,%d: height %d expected near %d\n", k, x, y, z, expected);
        return 1;
      }
    }
  }
  return 0;
}

/* Fly a tight turn with a real eye. What the rays may reach is there in every direction that is on the screen. */
static int check_view(void){
  int yaw = 0;
  struct Camera before = c;
  c.focal = FOCAL;
  c.up[2] = 16384;
  for (int i = 0; i < 200; ++i){
    yaw += DEGREES(2);
    c.ahead[0] = (short)fx_cos(yaw);
    c.ahead[1] = (short)fx_sin(yaw);
    c.right[0] = (short)fx_sin(yaw);
    c.right[1] = (short)-fx_cos(yaw);
    c.x += fx_cos(yaw) * 6;
    c.y += fx_sin(yaw) * 6;
    c.z = land_surface(c.x, c.y) + M(20);
    if (i == 100) c.x += M(700);
    relief_follow(&c, i == 100 ? RELIEF_CUT : 0);
    for (int k = 0; k < LEVELS; ++k) for (int a = -40; a <= 40; a += 8){
      int reach = relief_reach(k), cos = fx_cos(yaw + DEGREES(a)), sin = fx_sin(yaw + DEGREES(a));
      for (int n = 2; n < reach; n += 7){
        int x = ((c.x >> k) + cos * n) >> 14, y = ((c.y >> k) + sin * n) >> 14;
        int z = (g_window[k][WINDOW_AT(x, y)] >> 17) & 0x7ffe;
        int expected = HEIGHT(200) + fx_clamp(x * (1 << k) * 2 - HEIGHT(256), -HEIGHT(100), HEIGHT(600));
        if (fx_abs(z - expected) <= HEIGHT(4)) continue;
        printf("picture %d: level %d is stale %d cells ahead, %d degrees aside: height %d expected near %d\n", i, k, n, a, z, expected);
        return 1;
      }
    }
  }
  c = before;
  relief_follow(&c, 1);
  return 0;
}

/* Move the cloud clock with the eye still. Query well above the highest
 * ground to isolate cloud shade from the horizon cast by the hills. */
static int check_clouds(void){
  int changed = 0;
  h.clouds = 12;
  relief_hour(&h);
  for (int y = 0; y < 4096; y += 256) for (int x = 0; x < 4096; x += 256){
    relief_time(0);
    int before = relief_sun(M(x), M(y), M(950));
    relief_time(1200);
    int after = relief_sun(M(x), M(y), M(950));
    if (before < 171 || before > 256 || after < 171 || after > 256){
      printf("cloud outside sunlight range at %d,%d: %d then %d\n", x, y, before, after);
      return 1;
    }
    if (before != after) ++changed;
  }
  if (!changed){ printf("cloud shadow did not move in twenty seconds\n"); return 1; }
  return 0;
}

/* A single stall must not change the picture. Sustained load may take
 * one step at a time. Recovery is slower, and a pin is immediate. */
static int check_budget(void){
  struct Effort e = {0};
  adapt(&e, 120, 0);
  for (int i = 0; i < 9; ++i) adapt(&e, 30, 0);
  if (e.reduction) return 1;
  for (int i = 0; i < 20; ++i) adapt(&e, 55, 0);
  if (e.reduction != 2) return 1;
  for (int i = 0; i < 79; ++i) adapt(&e, 25, 0);
  if (e.reduction != 2 || adapt(&e, 25, 0) != 1) return 1;
  return adapt(&e, 75, 1);
}

/* A change of fronts must replace the per-hand palette even if the
 * celestial light stays fixed. Keep physics and the source map intact. */
static int check_fronts(int x, int y){
  unsigned saved[BIOMES];
  int a = LAND_AT(x, y);
  int water = g_water[a], height = g_ground[a] + water;
  int red = g_covers[COVER_SAND].r;
  for (int i = 0; i < BIOMES; ++i){
    h.biome = i;
    relief_hour(&h);
    saved[i] = g_paint[COVER_SAND];
    for (int j = 0; j < i; ++j) if (saved[i] == saved[j]){
      printf("biomes %d and %d share the same ground after a cut\n", i, j);
      return 1;
    }
    int px = x << CELL_SHIFT, py = y << CELL_SHIFT;
    int glow = relief_lava(px, py, HEIGHT_TO_FIX(height));
    if (glow != (i == BIOME_CALDERA ? 256 : 0) ||
        relief_lava(px, py, HEIGHT_TO_FIX(height) + M(40))){
      printf("incorrect surface glow %d in biome %d over the test pond\n", glow, i);
      return 1;
    }
  }
  h.biome = BIOME_EMERALD;
  relief_hour(&h);
  if (g_paint[COVER_SAND] != saved[0] || g_covers[COVER_SAND].r != red || g_water[a] != water){
    printf("cycling biomes changed the terrain or failed to restore the palette\n");
    return 1;
  }
  return 0;
}

/* Interleave an edit with a live order. Half the jobs see old water.
 * Mark only after writing. A second plan must refresh the early tiles
 * and the coarse averages even though the first plan covered that area. */
static int check_late_mark(int x, int y){
  relief_budget(0);
  water_changed(x - 4, y - 4, x + 4, y + 4);
  int jobs = relief_prepare(&c, 0, 0);
  if (jobs < 2){
    printf("pond edit cannot exercise a split batch with %d jobs\n", jobs);
    return 1;
  }
  for (int i = 0; i < jobs / 2; ++i) relief_job(i);
  for (int j = y - 4; j <= y + 4; ++j) for (int i = x - 4; i <= x + 4; ++i)
    g_water[LAND_AT(i, j)] = HEIGHT(12);
  water_changed(x - 4, y - 4, x + 4, y + 4);
  for (int i = jobs / 2; i < jobs; ++i) relief_job(i);
  relief_follow(&c, 0);
  for (int k = 0; k < LEVELS; ++k){
    int at = WINDOW_AT(c.x >> (14 + k), c.y >> (14 + k));
    int z = (g_window[k][at] >> 17) & 0x7ffe;
    if (z != HEIGHT(211)){
      printf("late pond notification lost at level %d: got %d, expected 211 m in height units\n", k, z);
      return 1;
    }
  }
  return 0;
}

/* Start with a slope in the middle of the map, flat extensions at its edges. */
int main(void){
  if (check_budget()){ printf("drawing budget failed spike, recovery or pin test\n"); return 1; }
  fx_init();
  if (land_init() || relief_init()){ printf("cannot allocate windows or read grain.dat\n"); return 1; }
  for (int y = 0; y < LAND_SIZE; ++y) for (int x = 0; x < LAND_SIZE; ++x)
    g_ground[LAND_AT(x, y)] = HEIGHT(200) + HEIGHT(fx_clamp(x - 256, -100, 600));
  c.x = M(1024);
  c.y = M(1024);
  c.z = M(210);
  h.sun_up = DEGREES(40);
  h.sun.r = 190;
  relief_hour(&h);
  relief_follow(&c, 1);
  for (int i = 0; i < 120; ++i){
    c.x += CM(75);
    c.y -= CM(50);
    c.z = land_surface(c.x, c.y) + M(10);
    relief_follow(&c, 0);
    if (check_edges()) return 1;
  }
  if (check_view()) return 1;
  /* Shrink while crossing tile boundaries. Grow back a border at a
   * time. Every published corner must still agree with the original
   * ramp, even while pending strips lag the camera. */
  for (int i = 0; i < 500; ++i){
    relief_budget(i < 110 ? 3 : 2);
    if (i < 150){
      c.x -= CM(90);
      c.y += CM(50);
      c.z = land_surface(c.x, c.y) + M(10);
    }
    relief_follow(&c, 0);
    if (check_edges()) return 1;
    if (i == 100 && (relief_reach(0) < 32 || relief_reach(0) > 80)){
      printf("unexpected near-window reach under pressure: %d cells\n", relief_reach(0));
      return 1;
    }
  }
  if (relief_reach(0) < 240){
    printf("fine detail did not return after pressure: %d cells\n", relief_reach(0));
    return 1;
  }
  relief_budget(0);
  int x = c.x >> CELL_SHIFT, y = c.y >> CELL_SHIFT;
  for (int j = y - 4; j <= y + 4; ++j) for (int i = x - 4; i <= x + 4; ++i)
    g_ground[LAND_AT(i, j)] = HEIGHT(199);
  land_changed(x - 4, y - 4, x + 4, y + 4);
  relief_follow(&c, 0);
  for (int k = 0; k < LEVELS; ++k){
    int at = WINDOW_AT(c.x >> (14 + k), c.y >> (14 + k));
    int z = (g_window[k][at] >> 17) & 0x7ffe;
    if (fx_abs(z - HEIGHT(199)) > HEIGHT(1)){
      printf("cut at level %d still has height %d, expected 199 m\n", k, z);
      return 1;
    }
  }
  c.z = M(400);
  relief_follow(&c, 0);
  if (relief_reach(0)){ printf("high camera kept fine detail active\n"); return 1; }
  for (int i = 0; i < 100; ++i){
    c.z -= M(110) / 60;
    relief_follow(&c, 0);
  }
  if (relief_reach(0) < 240){ printf("dive reached the ground before its detail arrived\n"); return 1; }
  /* A current turning south must survive a cache refresh, with the
   * correct bottom and depth. Sea has a separate tag even at this depth. */
  if (water_init()){ printf("cannot allocate flow and provenance maps\n"); return 1; }
  int index = LAND_AT(x, y);
  g_from[index] = FROM_POND;
  g_water[index] = HEIGHT(2);
  g_flow[index] = 65536 - 60;  /* 60 * 4 / (64 + 8) gives speed 3 */
  g_cover[index] = COVER_SAND;
  land_changed(x, y, x, y);
  relief_follow(&c, 0);
  unsigned at = WINDOW_AT(x, y);
  unsigned pond = g_window[4][at] & 0x3ffff;
  unsigned expected = KIND_WATER << 16 | 15 << WET_CURRENT | COVER_SAND << WET_COVER | 8;
  if (pond != expected){
    printf("southward current word %u, expected %u\n", pond, expected);
    return 1;
  }
  g_from[index] = FROM_SEA;
  land_changed(x, y, x, y);
  relief_follow(&c, 0);
  if ((g_window[4][at] & 0xf800) != WET_SEA){
    printf("ocean cell retained the pond current after the next picture\n");
    return 1;
  }
  /* A large edit must retain usable windows, limit concurrent jobs and
   * converge after the ordinary queue drains. Water alone must never
   * leave a pending shadow sweep on the next unchanged frame. */
  relief_follow(&c, 1);
  relief_budget(2);
  for (int j = y - 12; j <= y + 12; ++j) for (int i = x - 12; i <= x + 12; ++i)
    g_water[LAND_AT(i, j)] = HEIGHT(20);
  water_changed(x - 12, y - 12, x + 12, y + 12);
  water_changed(x - 12, y - 12, x + 12, y + 12);
  int total = 0;
  for (int i = 0; i < 70; ++i){
    int jobs = relief_prepare(&c, 0, 0);
    if (!relief_reach(0) || jobs > 36){
      printf("edit exceeded 36 jobs or lost fine detail at frame %d: %d jobs\n", i, jobs);
      return 1;
    }
    for (int j = 0; j < jobs; ++j) relief_job(j);
    total += jobs;
  }
  if (total > 1100 || relief_prepare(&c, 0, 0)){
    printf("duplicate water edits or relighting kept jobs queued: %d jobs\n", total);
    return 1;
  }
  for (int j = -10; j <= 10; ++j) for (int i = -10; i <= 10; ++i){
    unsigned at0 = WINDOW_AT((x+i)*16+8, (y+j)*16+8);
    if ((g_window[0][at0] >> 16 & 3) != KIND_WATER){
      printf("queued water missing at offset %d,%d\n", i, j);
      return 1;
    }
  }
  if (check_late_mark(x, y) || check_fronts(x, y)) return 1;
  /* A diagonal boost at 155 m/s advances both strip queues. Add a
   * small impact every fourth frame and miss one refresh out of eight.
   * The ramp is still intact outside the earlier pond. */
  c.x = M(1520);
  c.y = M(1720);
  c.z = land_surface(c.x, c.y) + M(20);
  relief_follow(&c, 1);
  relief_budget(4);
  for (int i = 0; i < 240; ++i){
    int step = (i & 7) ? CM(183) : CM(366);
    c.x += step;
    c.y += step;
    c.z = land_surface(c.x, c.y) + M(20);
    int u = c.x >> CELL_SHIFT, v = c.y >> CELL_SHIFT;
    if (!(i & 3)) land_changed(u - 1, v - 1, u + 1, v + 1);
    relief_follow(&c, 0);
    if (check_edges()) return 1;
    if (relief_reach(2) < 48 || relief_reach(0) || relief_reach(1)){
      printf("boost lost its metre grid at frame %d, reach %d\n", i, relief_reach(2));
      return 1;
    }
  }
  if (check_clouds()) return 1;
  printf("streaming, cut, dive, water and cloud light passed\n");
  return 0;
}
