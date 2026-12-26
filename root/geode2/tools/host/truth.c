/* Checks the renderer against a ray tracer that shares nothing with it: every pixel of
 * the fan is followed through the blocks one by one, in floating point, and the face it
 * meets is compared with the one the renderer drew there (g_render_plain = 2).
 *
 *   tools/host/build.sh build/truth fx.c blocks.c world.c light.c tables.c assets.c \
 *     air.c lights.c render.c model.c overlay.c tools/host/no_bodies.c tools/host/plat_host.c \
 *     tools/host/truth.c /usr/lib32/libm.so.6
 *   build/truth WORLD.geo [VIEWS [SEED]]
 *
 * At the edges of faces the two may differ by rounding: a pixel is wrong only if no
 * pixel beside it was given that face by the ray tracer. */
#include "host.h"
#include "../../geo.h"
#include "../../air.h"
#include "../../frame.h"

static unsigned short expect[FAN_COLS][VIEW_H];
static int by_distance[16];

/* render.c's colour for a face; the same formula. */
static int face_colour(int cell, int y, int face){
  unsigned h = (unsigned)cell * 2654435761u + (unsigned)y * 40503u + (unsigned)face * 9176u;
  return (int)((h >> 12) & 0x0FFF);
}

/* The face that a ray from the eye along (rx, up, rz) meets within `most`, or SKY_BIT. */
static int trace(struct Camera* cam, double rx, double up, double rz, double most){
  double at[3] = {cam->x / 65536.0, cam->y / 65536.0, cam->z / 65536.0};
  double dir[3] = {rx, up, rz};
  double next[3];
  double delta[3];
  int pos[3];
  int step[3];
  for (int i = 0; i < 3; ++i){
    pos[i] = (int)at[i];
    step[i] = dir[i] < 0 ? -1 : 1;
    double size = dir[i] < 0 ? -dir[i] : dir[i];
    delta[i] = size < 1e-9 ? 1e9 : 1 / size;
    next[i] = size < 1e-9 ? 1e9 : (dir[i] < 0 ? at[i] - pos[i] : pos[i] + 1 - at[i]) * delta[i];
  }
  for (;;){
    int axis = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
    double d = next[axis];
    if (axis != 1 && d >= most) return SKY_BIT;
    pos[axis] += step[axis];
    next[axis] += delta[axis];
    if (pos[0] < 0 || pos[2] < 0 || pos[0] >= WORLD_W || pos[2] >= WORLD_W || pos[1] < 0 || pos[1] >= MARCH_SKY) return SKY_BIT;
    if (!DRAWN(VOX(pos[0], pos[1], pos[2]))) continue;
    int face = axis == 0 ? FACE_X : axis == 2 ? FACE_Z : step[1] < 0 ? FACE_TOP : FACE_BOTTOM;
    return face_colour(CELL(pos[0], pos[2]), pos[1], face);
  }
}

/* Say which face near the end of a ray has a colour. */
static void name_face(struct Camera* cam, double rx, double up, double rz, double d, int colour){
  int x = (int)(cam->x / 65536.0 + rx * d);
  int y = (int)(cam->y / 65536.0 + up * d);
  int z = (int)(cam->z / 65536.0 + rz * d);
  static const char* names[4] = {"top", "x side", "z side", "underside"};
  for (int i = 0; i < 9 * 9 * 9; ++i){
    int bx = x + i % 9 - 4;
    int by = y + i / 9 % 9 - 4;
    int bz = z + i / 81 - 4;
    if (bx < 0 || by < 0 || bz < 0 || bx >= WORLD_W || by >= WORLD_H || bz >= WORLD_W || !DRAWN(VOX(bx, by, bz))) continue;
    for (int f = 0; f < 4; ++f) if (face_colour(CELL(bx, bz), by, f) == colour) printf("    %x is the %s of %d %d %d\n", colour, names[f], bx, by, bz);
  }
}

/* Separate thin faces missed by the neighbouring pixel centres from unexplained
 * discrepancies. Probe inside a single fan pixel, including near its centre
 * where fixed-point rounding can flip the order of two grid crossings.
 * Diagnostics only. The original acceptance test and count stay unchanged. */
static int edge_sample(struct Camera* cam, struct Band* band, int c, int r, int got){
  double fx = fx_cos(cam->yaw) / 65536.0;
  double fz = fx_sin(cam->yaw) / 65536.0;
  double f = band->forward / 65536.0;
  double centre = (c + 0.5 - band->cols / 2) / FOCAL;
  double up = g_view->tau[r] / 536870912.0;
  /* Begin with the compass points. A narrow diagonal sliver can miss
   * all of them, so finish with a grid only for the remaining cases. */
  for (int pass = 0; pass <= 10; ++pass){
    int span = pass < 10 ? 1 : 16;
    int divisions = pass < 10 ? 2 << pass : 2 * span;
    for (int dx = -span; dx <= span; ++dx){
      double off = centre + (double)dx / (divisions * FOCAL);
      double rx = fx * f - fz * off;
      double rz = fz * f + fx * off;
      double limit = AIR_VIEW_DIST / 65536.0 / __builtin_sqrt(rx * rx + rz * rz);
      for (int dr = -span; dr <= span; ++dr){
        if (dx == 0 && dr == 0) continue;
        int q = fx_clamp(r + (dr < 0 ? -1 : 1), band->row0, band->row1 - 1);
        double rise = up + (g_view->tau[q] / 536870912.0 - up) * fx_abs(dr) / divisions;
        if (trace(cam, rx, rise, rz, limit) == got) return 1;
      }
    }
  }
  return 0;
}

/* Compare randomly chosen free eyes against independent voxel traversal. */
int main(int argc, char** argv){
  unsigned seed = argc > 3 ? (unsigned)atoi(argv[3]) : 1;
  int views = argc > 2 ? atoi(argv[2]) : 20;
  if (argc < 2) return 1;
  fx_init();
  if (world_init() || light_init() || tables_init() || render_init() || world_read(argv[1])) return 1;
  world_rows(0, WORLD_W);
  g_render_plain = 2;
  air_water(0);
  int all = 0;
  int wrong = 0;
  int edges = 0;
  for (int n = 0; n < views; ++n){
    struct Camera cam;
    int x;
    int y;
    int z;
    do {
      x = fx_random(&seed, WORLD_W);
      y = fx_random(&seed, 120);
      z = fx_random(&seed, WORLD_W);
    } while (VOX(x, y, z) != 0);
    cam.x = (x << 16) + 2000 + fx_random(&seed, 61000);
    cam.y = (y << 16) + 2000 + fx_random(&seed, 61000);
    cam.z = (z << 16) + 2000 + fx_random(&seed, 61000);
    cam.yaw = fx_random(&seed, 4096);
    cam.pitch = n % 3 == 0 ? 0 : fx_random(&seed, 2 * PITCH_MAX) - PITCH_MAX;
    g_view = tables_view(cam.y, cam.pitch);
    render_begin(&cam);
    for (int i = 0; i < g_view->item_count; ++i) render_item(i);
    double fx = fx_cos(cam.yaw) / 65536.0;
    double fz = fx_sin(cam.yaw) / 65536.0;
    int bad = 0;
    int first = 1;
    for (int i = 0; i < g_view->item_count; ++i){
      struct Item* item = &g_view->item[i];
      struct Band* band = &g_view->band[item->band];
      double f = band->forward / 65536.0;
      for (int c = item->chunk * 8; c < item->chunk * 8 + 8; ++c){
        double off = (c + 0.5 - band->cols / 2) / FOCAL;
        double rx = fx * f - fz * off;
        double rz = fz * f + fx * off;
        double length = __builtin_sqrt(rx * rx + rz * rz);
        for (int r = item->row0; r < item->row1; ++r){
          expect[c][r] = (unsigned short)trace(&cam, rx, g_view->tau[r] / 536870912.0, rz, AIR_VIEW_DIST / 65536.0 / length);
        }
        for (int r = item->row0; r < item->row1; ++r){
          int got = g_fan[FAN_AT(c, r)];
          all += 1;
          int good = 0;
          for (int dr = -1; dr <= 1; ++dr){
            int q = fx_clamp(r + dr, item->row0, item->row1 - 1);
            if (expect[c][q] == got || (c > item->chunk * 8 && expect[c - 1][q] == got)) good = 1;
          }
          if (good) continue;
          /* The column to the right has not been traced yet. */
          double off2 = off + 1.0 / FOCAL;
          double rx2 = fx * f - fz * off2;
          double rz2 = fz * f + fx * off2;
          double off3 = off - 1.0 / FOCAL;
          double rx3 = fx * f - fz * off3;
          double rz3 = fz * f + fx * off3;
          for (int dr = -1; dr <= 1; ++dr){
            int q = fx_clamp(r + dr, 0, VIEW_H - 1);
            double up = g_view->tau[q] / 536870912.0;
            if (trace(&cam, rx2, up, rz2, 200) == got || trace(&cam, rx3, up, rz3, 200) == got) good = 1;
          }
          if (good) continue;
          bad += 1;
          int edge = edge_sample(&cam, band, c, r, got);
          edges += edge;
          int far = g_depth[FAN_AT(c, r)] * length / 64;
          by_distance[far > 159 ? 15 : far / 10] += 1;
          if (first && !edge){
            printf("view %d: eye %.3f %.3f %.3f yaw %d pitch %d, column %d row %d: %x, expected %x\n", n, cam.x / 65536.0,
                   cam.y / 65536.0, cam.z / 65536.0, cam.yaw, cam.pitch, c, r, got, expect[c][r]);
            double d = g_depth[FAN_AT(c, r)] / 64.0;
            double up = g_view->tau[r] / 536870912.0;
            printf("  the ray goes %.4f %.4f %.4f, drawn at distance %.3f: %.3f %.3f %.3f\n", rx, up, rz, d, cam.x / 65536.0 + rx * d,
                   cam.y / 65536.0 + up * d, cam.z / 65536.0 + rz * d);
            name_face(&cam, rx, up, rz, d, got);
            name_face(&cam, rx, up, rz, d, expect[c][r]);
            first = 0;
          }
        }
      }
    }
    wrong += bad;
    if (bad) printf("view %d: %d wrong\n", n, bad);
  }
  printf("%d views, %d pixels, %d wrong; by distance, 10 blocks each:", views, all, wrong);
  for (int i = 0; i < 16; ++i) printf(" %d", by_distance[i]);
  printf("\n");
  printf("%d of %d discrepancies reproduced inside the same fan pixel\n", edges, wrong);
  return wrong > all / 20000;
}
