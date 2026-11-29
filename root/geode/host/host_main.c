/*
 * Host test harness for GEODE: generates a world and renders frames with the
 * game's own C renderer. Lets the renderer and generator be checked and tuned
 * without the emulator.
 *
 * Usage:
 *   geode_host views <outdir> [seed]   write a gallery of PPM images
 *   geode_host pitch <outdir> [seed]   the same few spots, looking from
 *                                      straight up to straight down
 *   geode_host check [seed] [count]    compare the optimized renderer with the
 *                                      reference renderer at random viewpoints
 *   geode_host truth [seed] [count]    compare finished pictures with a ray
 *                                      tracer's (truth.c)
 *   geode_host aim [seed] [count]      compare what the player's aim picks
 *                                      with what that ray tracer finds under
 *                                      the crosshair
 *   geode_host moves [seed]            walk a player through the places
 *                                      where movement can trap it: out of
 *                                      the sea, the top of the sky, and the
 *                                      world's edge from above
 *   geode_host circuits                run the circuit rule tests
 *                                      (circuit_test.c)
 *   geode_host ui <outdir>             write a picture of every screen of
 *                                      the interface (ui_preview.c)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../game.h"
#include "../plat.h"

int circuit_tests(void);
void ui_preview_begin(void);
void ui_preview(const char* outdir, void (*render_view)(int n, unsigned short* out));
void truth_render(struct Camera* cam, unsigned short out[VIEW_H][VIEW_W]);
extern int g_truth_clear;
void truth_direction(struct Camera* cam, double right, double above, double dir[3]);
int truth_aim(struct Camera* cam, double right, double above, double limit, int block[3], int from[3],
              double* distance);

static unsigned short frame_a[VIEW_H][VIEW_W];
static unsigned short frame_b[VIEW_H][VIEW_W];

/* Write a 0x0BGR image as a PPM. */
static void write_image(const char* path, unsigned short img[VIEW_H][VIEW_W]){
  FILE* f = fopen(path, "wb");
  if (f == NULL){
    fprintf(stderr, "geode_host: cannot write %s\n", path);
    exit(1);
  }
  fprintf(f, "P6\n%d %d\n255\n", VIEW_W, VIEW_H);
  for (int y = 0; y < VIEW_H; ++y){
    for (int x = 0; x < VIEW_W; ++x){
      unsigned p = img[y][x];
      unsigned char rgb[3] = {(p & 15) * 17, ((p >> 4) & 15) * 17, ((p >> 8) & 15) * 17};
      fwrite(rgb, 1, 3, f);
    }
  }
  fclose(f);
}

/* Write a top-down map: each column colored by its top block and height. */
static void write_map(const char* path){
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6\n%d %d\n255\n", WORLD_W, WORLD_W);
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      unsigned rec = g_cmap[CELL(x, z)];
      unsigned p = g_tex_avg[g_blocks[COL_TYPE(rec)].tex_top];
      int shade = 96 + COL_TOP(rec) * 3;
      if (shade > 255) shade = 255;
      unsigned char rgb[3] = {(p & 15) * 17 * shade / 255, ((p >> 4) & 15) * 17 * shade / 255,
                              ((p >> 8) & 15) * 17 * shade / 255};
      fwrite(rgb, 1, 3, f);
    }
  }
  fclose(f);
}

/* Point the render tables at a camera and fill the fan with one of the
 * renderers. */
static void render(struct Camera* cam, int reference){
  tables_set_view(cam->y, cam->pitch);
  tables_set_time(6000);
  tables_set_sky(g_view);
  if (reference) render_frame_reference(cam);
  else render_frame_all(cam);
}

/* Render `cam` and present the picture into `out`. */
static void picture(struct Camera* cam, unsigned short out[VIEW_H][VIEW_W]){
  render(cam, 0);
  render_present(&out[0][0], 0, VIEW_H, 0, VIEW_H);
}

/* The same in face-identity colors, with the sky as SKY_BIT, to set beside
 * the ray tracer's picture. The sky's gradient stays overwritten: only the
 * `truth` command uses this, and it draws nothing else. */
static void picture_faces(struct Camera* cam, unsigned short out[VIEW_H][VIEW_W]){
  tables_set_view(cam->y, cam->pitch);
  tables_set_time(6000);
  tables_set_sky(g_view);
  for (int i = 0; i < VIEW_H * 4; ++i) g_sky_pix[i] = SKY_BIT;
  render_frame_all(cam);
  render_present(&out[0][0], 0, VIEW_H, 0, VIEW_H);
}

/* A camera standing on the highest block of column (x, z). */
static void stand_at(struct Camera* cam, int x, int z, int yaw, int pitch){
  cam->x = (x << FIX_SHIFT) + FIX_HALF;
  cam->z = (z << FIX_SHIFT) + FIX_HALF;
  cam->y = (COL_TOP(g_cmap[CELL(x, z)]) << FIX_SHIFT) + 106168;   /* eye 1.62 up */
  cam->yaw = yaw;
  cam->pitch = pitch;
}

/* `views`: write a map of the island and a gallery of rendered frames. */
static int cmd_views(const char* outdir){
  char path[512];
  struct Camera cam;
  snprintf(path, sizeof path, "%s/map.ppm", outdir);
  write_map(path);
  static const int spots[][4] = {
    /* x, z, yaw, pitch */
    {120, 120, 512, 0}, {120, 120, 2560, -160}, {60, 150, 0, 0}, {60, 150, 1024, 80},
    {150, 60, 3072, 0}, {96, 96, 700, -240}, {170, 120, 2048, 40}, {120, 180, 3300, 0},
    {40, 120, 0, 0}, {200, 200, 2600, -40},
  };
  for (int i = 0; i < (int)(sizeof spots / sizeof spots[0]); ++i){
    stand_at(&cam, spots[i][0], spots[i][1], spots[i][2], spots[i][3]);
    picture(&cam, frame_a);
    snprintf(path, sizeof path, "%s/view%d.ppm", outdir, i);
    write_image(path, frame_a);
  }
  stand_at(&cam, 120, 120, 512, -330);
  cam.y += 20 << FIX_SHIFT;
  picture(&cam, frame_a);
  snprintf(path, sizeof path, "%s/high.ppm", outdir);
  write_image(path, frame_a);
  return 0;
}

/* `pitch`: a few spots, each looked at from PITCH_MAX up to PITCH_MAX down. */
static int cmd_pitch(const char* outdir){
  char path[512];
  struct Camera cam;
  static const int spots[][3] = {
    /* x, z, yaw */
    {96, 96, 700}, {120, 120, 512}, {150, 60, 3072}, {60, 150, 1024},
  };
  static const int pitches[] = {PITCH_MAX, 300, 100, 0, -100, -200, -300, -400, -500, -PITCH_MAX};
  for (int i = 0; i < (int)(sizeof spots / sizeof spots[0]); ++i){
    for (int j = 0; j < (int)(sizeof pitches / sizeof pitches[0]); ++j){
      stand_at(&cam, spots[i][0], spots[i][1], spots[i][2], pitches[j]);
      picture(&cam, frame_a);
      snprintf(path, sizeof path, "%s/pitch%d_%d.ppm", outdir, i, j);
      write_image(path, frame_a);
    }
  }
  return 0;
}

static void set_dry(int dry);

/* Draw one of a few fixed views of the island, for the interface previews. */
static void preview_view(int n, unsigned short* out){
  static const int spots[6][5] = {
    /* x, z, yaw, pitch, blocks above the ground */
    {190, 120, 2300, -160, 26}, {120, 60, 1200, -120, 20}, {96, 96, 700, -40, 0}, {150, 60, 3072, 0, 0},
    {96, 96, 700, -PITCH_MAX, 0}, {150, 60, 3072, PITCH_MAX, 0},
  };
  struct Camera cam;
  if (n >= 6){
    /* Views from under water, as the game renders them: from the sea bed off
     * the island's east shore, looking back at it (6) and along it (7). */
    int x = 120;
    int bed = 0;
    for (; x < WORLD_W - 8; ++x){
      unsigned rec = g_cmap[CELL(x, 120)];
      bed = COL_TOP(g_cmap_dry[CELL(x, 120)]);
      if (COL_TYPE(rec) == BLOCK_WATER && COL_TOP(rec) - bed >= 5) break;
    }
    cam.x = (x << FIX_SHIFT) + FIX_HALF;
    cam.z = (120 << FIX_SHIFT) + FIX_HALF;
    cam.y = (bed << FIX_SHIFT) + 106168;
    cam.yaw = n == 6 ? 3072 : 2300;
    cam.pitch = n == 6 ? 60 : -40;
    set_dry(1);
    render(&cam, 0);
    render_present(out, 0, VIEW_H, 0, VIEW_H);
    set_dry(0);
    return;
  }
  stand_at(&cam, spots[n][0], spots[n][1], spots[n][2], spots[n][3]);
  cam.y += spots[n][4] << FIX_SHIFT;
  render(&cam, 0);
  render_present(out, 0, VIEW_H, 0, VIEW_H);
}

static unsigned check_rng = 12345;
/* A pseudo-random value in [0, n), from a fixed seed so runs repeat. */
static int rnd(int n){
  check_rng = check_rng * 1664525u + 1013904223u;
  return (int)((check_rng >> 8) % (unsigned)n);
}

/* How many of the test viewpoints so far were under water. */
static int dry_views;

/* Render and trace the world as an eye under water sees it (`dry`), or as
 * usual. */
static void set_dry(int dry){
  render_set_dry(dry);
  g_truth_clear = dry ? BLOCK_WATER : BLOCK_AIR;
}

/* Move `cam` to a random point in open water, if 200 tries find a column
 * with any: somewhere between the water's surface and its bed. Returns
 * whether it did. */
static int dive(struct Camera* cam){
  for (int tries = 0; tries < 200; ++tries){
    int x = 8 + rnd(WORLD_W - 16);
    int z = 8 + rnd(WORLD_W - 16);
    unsigned rec = g_cmap[CELL(x, z)];
    if (COL_TYPE(rec) != BLOCK_WATER) continue;
    int surface = COL_TOP(rec);
    int bed = surface;
    while (bed > 0 && world_get(x, bed - 1, z) == BLOCK_WATER) bed -= 1;
    cam->x = (x << FIX_SHIFT) + rnd(FIX_ONE);
    cam->z = (z << FIX_SHIFT) + rnd(FIX_ONE);
    cam->y = (bed << FIX_SHIFT) + rnd((surface - bed) << FIX_SHIFT);
    return 1;
  }
  return 0;
}

/* Test viewpoint number i: standing viewpoints, high viewpoints (up to the
 * height flying stops at), and viewpoints inside air pockets (caves, under
 * trees) in turn, at every pitch the game allows, with the extremes a little
 * likelier than chance. Every eighth is under water instead, and is rendered
 * and traced as the game shows the world from there (set_dry); the mode is
 * set for every viewpoint, so it holds for whatever the caller renders. */
static void random_view(struct Camera* cam, int i){
  int x = 8 + rnd(WORLD_W - 16);
  int z = 8 + rnd(WORLD_W - 16);
  int pitch = rnd(2 * PITCH_MAX + 1) - PITCH_MAX;
  if (rnd(8) == 0) pitch = rnd(2) ? PITCH_MAX : -PITCH_MAX;
  if (rnd(8) == 0) pitch = 0;
  stand_at(cam, x, z, rnd(ANGLE_COUNT), pitch);
  cam->x += rnd(FIX_ONE) - FIX_HALF;
  cam->z += rnd(FIX_ONE) - FIX_HALF;
  int kind = i % 4;
  if (kind == 1){
    cam->y += rnd(30) << FIX_SHIFT;
    /* Every other one of these from anywhere up to as high as the player
     * can fly, which is well above the world. */
    if (i % 8 == 5) cam->y += rnd((FLY_CEILING + EYE_HEIGHT - cam->y) >> FIX_SHIFT) << FIX_SHIFT;
  } else if (kind == 2){
    /* somewhere in the air of this column below its top, if any */
    int top = COL_TOP(g_cmap[CELL(x, z)]);
    for (int tries = 0; tries < 20; ++tries){
      int y = 2 + rnd(top > 3 ? top - 2 : 1);
      if (world_get(x, y, z) == BLOCK_AIR){
        cam->y = (y << FIX_SHIFT) + rnd(FIX_ONE);
        break;
      }
    }
  } else if (kind == 3){
    cam->y -= rnd(FIX_ONE);
  }
  int dry = i % 8 == 7 && dive(cam);
  set_dry(dry);
  dry_views += dry;
}

/* Copy every fan pixel the view's items cover into `out`, in item order. */
static int grab_fan(unsigned short* out){
  int n = 0;
  for (int i = 0; i < g_view->item_count; ++i){
    struct Item* item = &g_view->item[i];
    for (int col = item->chunk * 8; col < item->chunk * 8 + 8; ++col){
      for (int r = item->row0; r < item->row1; ++r){
        out[n] = *FAN_PIXEL(col, r);
        n += 1;
      }
    }
  }
  return n;
}

/* `texels`: render random viewpoints and compare the texel of every
 * textured horizontal face's pixel with the one exact arithmetic gives
 * (render.c, texel_check). The renderer rounds positions to an eighth of a
 * texel, so a neighboring texel is expected along texel edges; a texel
 * further off is a wrong picture, and the face-identity checks cannot see
 * it. Reported by pitch because tilted bands scale their rays differently.
 * Fails if more than TEXELS_WRONG_LIMIT of the pixels are further off. */
#define TEXELS_WRONG_LIMIT 0.0005
static int cmd_texels(int count){
  extern long long g_texel_checked, g_texel_inexact, g_texel_wrong;
  long long by_pitch[PITCH_MAX / 100 + 1][3] = {{0}};
  for (int i = 0; i < count; ++i){
    struct Camera cam;
    random_view(&cam, i);
    long long checked = g_texel_checked;
    long long inexact = g_texel_inexact;
    long long wrong = g_texel_wrong;
    render(&cam, 0);
    int steepness = (cam.pitch < 0 ? -cam.pitch : cam.pitch) / 100;
    by_pitch[steepness][0] += g_texel_checked - checked;
    by_pitch[steepness][1] += g_texel_inexact - inexact;
    by_pitch[steepness][2] += g_texel_wrong - wrong;
  }
  for (int s = 0; s <= PITCH_MAX / 100; ++s){
    long long pixels = by_pitch[s][0];
    if (pixels == 0) continue;
    printf("texels: pitch %3d to %3d either way: %8lld pixels, %5.2f%% a texel off, %6.3f%% further\n",
           s * 100, s * 100 + 99, pixels, 100.0 * by_pitch[s][1] / pixels, 100.0 * by_pitch[s][2] / pixels);
  }
  double wrong = g_texel_checked ? (double)g_texel_wrong / g_texel_checked : 0.0;
  printf("texels: %lld pixels of horizontal faces in %d frames, %.4f%% more than a texel off (limit %.2f%%)\n",
         g_texel_checked, count, 100.0 * wrong, 100.0 * TEXELS_WRONG_LIMIT);
  return wrong > TEXELS_WRONG_LIMIT;
}

/* Render random viewpoints with both renderers in face-identity mode and
 * count fan pixels that show different faces. Mismatched frames are saved to
 * /tmp for inspection. */
static int cmd_check(int count){
  static unsigned short fan_a[FAN_COLS * VIEW_H * 2];
  static unsigned short fan_b[FAN_COLS * VIEW_H * 2];
  int bad_frames = 0;
  long bad_pixels = 0;
  long bands = 0;
  g_render_face_ids = 1;
  for (int i = 0; i < count; ++i){
    struct Camera cam;
    random_view(&cam, i);
    render(&cam, 1);
    int n = grab_fan(fan_a);
    render_present(&frame_a[0][0], 0, VIEW_H, 0, VIEW_H);
    render(&cam, 0);
    grab_fan(fan_b);
    render_present(&frame_b[0][0], 0, VIEW_H, 0, VIEW_H);
    bands += g_view->band_count;
    int diff = 0;
    for (int k = 0; k < n; ++k) diff += fan_a[k] != fan_b[k];
    if (diff != 0){
      bad_frames += 1;
      bad_pixels += diff;
      if (bad_frames <= 3){
        /* Trace the first differing fan pixel through both renderers. */
        extern int g_trace_col, g_trace_row;
        int k = 0;
        for (int it = 0; it < g_view->item_count && g_trace_col < 0; ++it){
          struct Item* item = &g_view->item[it];
          for (int col = item->chunk * 8; col < item->chunk * 8 + 8 && g_trace_col < 0; ++col){
            for (int r = item->row0; r < item->row1; ++r){
              if (fan_a[k] != fan_b[k] && g_trace_col < 0){
                g_trace_col = col;
                g_trace_row = r;
                printf("tracing fan pixel (%d, %d) of band %d, split %d\n", col, r, item->band, g_view->split);
              }
              k += 1;
            }
          }
        }
        render(&cam, 1);
        render(&cam, 0);
        g_trace_col = -1;
      }
      if (bad_frames <= 5){
        char path[256];
        printf("frame %d: %d fan pixels differ (x=%d.%04x y=%d.%04x z=%d.%04x yaw=%d pitch=%d)\n",
               i, diff, cam.x >> 16, cam.x & 0xFFFF, cam.y >> 16, cam.y & 0xFFFF,
               cam.z >> 16, cam.z & 0xFFFF, cam.yaw, cam.pitch);
        snprintf(path, sizeof path, "/tmp/geode_check_%d_ref.ppm", bad_frames);
        write_image(path, frame_a);
        snprintf(path, sizeof path, "/tmp/geode_check_%d_opt.ppm", bad_frames);
        write_image(path, frame_b);
      }
    }
  }
  printf("check: %d of %d frames differ, %ld fan pixels in total (%.1f bands a frame; %d frames from under water)\n",
         bad_frames, count, bad_pixels, (double)bands / count, dry_views);
  return bad_frames != 0;
}

/* Whether picture `a` at (x, y) shows what picture `b` shows there or at a
 * pixel next to it. */
static int near_match(unsigned short a[VIEW_H][VIEW_W], unsigned short b[VIEW_H][VIEW_W], int x, int y){
  unsigned want = a[y][x];
  for (int dy = -1; dy <= 1; ++dy){
    for (int dx = -1; dx <= 1; ++dx){
      int nx = x + dx;
      int ny = y + dy;
      if (nx < 0 || ny < 0 || nx >= VIEW_W || ny >= VIEW_H) continue;
      if (b[ny][nx] == want) return 1;
    }
  }
  return 0;
}

/* Compare the renderer's finished pictures with the ray tracer's, face for
 * face. The renderer samples a view row along slightly different headings
 * than the pixels' own (a fan column stands in for the pixels nearest it),
 * so a face's edge can fall a pixel to one side: a pixel is counted wrong
 * only if neither picture shows its face at that pixel or beside it in the
 * other. What is left are faces under a pixel wide, in the distance. Fails
 * if more than TRUTH_WRONG_LIMIT of a frame's pixels are wrong.
 *
 * That allowance cannot see a row of one wrong face between two right ones,
 * so one kind of wrong face is counted outright: a wall pixel drawn as a
 * face with a solid block in front of it, which no ray can reach (render.c,
 * wall_seen). Fails if there is one. wall_seen moves such a row to the
 * nearer end of the covered block, which is right only while the height it
 * was given is less than half a block out: fails too if any was more than
 * TRUTH_DEEPEST_LIMIT (16.16 blocks) inside the block it was moved out of. */
#define TRUTH_WRONG_LIMIT 0.01
#define TRUTH_DEEPEST_LIMIT 26214   /* 0.4 of a block */
static int cmd_truth(int count){
  extern long long g_wall_moved, g_wall_covered;
  extern int g_wall_deepest;
  int bad_frames = 0;
  double worst = 0;
  double total_exact = 0;
  double total_wrong = 0;
  g_render_face_ids = 1;
  for (int i = 0; i < count; ++i){
    struct Camera cam;
    random_view(&cam, i);
    picture_faces(&cam, frame_a);
    truth_render(&cam, frame_b);
    int exact = 0;
    int wrong = 0;
    for (int y = 0; y < VIEW_H; ++y){
      for (int x = 0; x < VIEW_W; ++x){
        if (frame_a[y][x] == frame_b[y][x]) exact += 1;
        else if (!near_match(frame_a, frame_b, x, y) && !near_match(frame_b, frame_a, x, y)) wrong += 1;
      }
    }
    double wrong_part = (double)wrong / (VIEW_W * VIEW_H);
    total_exact += (double)exact / (VIEW_W * VIEW_H);
    total_wrong += wrong_part;
    if (wrong_part > worst) worst = wrong_part;
    if (wrong_part > TRUTH_WRONG_LIMIT){
      bad_frames += 1;
      if (bad_frames <= 5){
        char path[256];
        printf("frame %d: %.2f%% of pixels wrong, %.2f%% exact (x=%d.%04x y=%d.%04x z=%d.%04x yaw=%d pitch=%d)\n",
               i, 100 * wrong_part, 100.0 * exact / (VIEW_W * VIEW_H), cam.x >> 16, cam.x & 0xFFFF,
               cam.y >> 16, cam.y & 0xFFFF, cam.z >> 16, cam.z & 0xFFFF, cam.yaw, cam.pitch);
        snprintf(path, sizeof path, "/tmp/geode_truth_%d_ours.ppm", bad_frames);
        write_image(path, frame_a);
        snprintf(path, sizeof path, "/tmp/geode_truth_%d_traced.ppm", bad_frames);
        write_image(path, frame_b);
      }
    }
  }
  printf("truth: %d of %d frames over the limit; on average %.2f%% of pixels exact, %.3f%% wrong; worst frame %.2f%% wrong\n",
         bad_frames, count, 100 * total_exact / count, 100 * total_wrong / count, 100 * worst);
  printf("truth: %lld wall pixels show a covered face (%lld were moved off one, from at most %.3f of a block "
         "inside it)\n", g_wall_covered, g_wall_moved, g_wall_deepest / 65536.0);
  return bad_frames != 0 || g_wall_covered != 0 || g_wall_deepest > TRUTH_DEEPEST_LIMIT;
}

/* How far up `dir` (x, y, z) points, in radians above level. */
static double elevation(double dir[3]){
  return atan2(dir[1], hypot(dir[0], dir[2]));
}

/* `aim`: check the player's aim (../player.c) against the ray tracer, at
 * every angle the player can aim and most of all past the view's tilt,
 * where the crosshair leaves the middle of the view and what it is on and
 * what the aim picks could come apart. Two checks:
 *
 * The crosshair is where the aim shows. For every angle of aim, the aim's
 * direction must lie in the crosshair's row on the line down the view's
 * middle: between the tracer's rays through the top and the bottom of that
 * row. (AIM_SLACK allows for the sine table's rounding.) The crosshair must
 * also be whole there, its arms being 7 pixels long, and a unit past
 * AIM_MAX must not be, AIM_MAX being as far as it fits.
 *
 * The aim picks what the crosshair is on. At random viewpoints, the tracer
 * follows five rays: the four through the corners of the two pixels of the
 * crosshair's row either side of the middle line, which surround the aim's
 * ray, and one along the aim itself. Where all five find the same block,
 * entered from the same side (or find none), the aim has to agree, and is
 * wrong if it does not. Where they differ, the crosshair lies across a
 * block's edge and either answer would do: those aims are left out, as are
 * the ones where a ray meets its block within AIM_REACH_MARGIN blocks of
 * the reach, which the aim's own ray might fall either side of. (The fifth
 * ray is there because the corners alone can agree on a block while the
 * corner of a nearer one reaches in between them, across the aim.)
 *
 * Fails if either check finds anything wrong, or if fewer than half the
 * viewpoints could be checked. */
#define AIM_SLACK 0.0001            /* radians: a sixtieth of a pixel */
#define AIM_REACH_MARGIN 0.05
static int cmd_aim(int count){
  int rows_wrong = 0;
  struct Player p;
  struct Camera cam;
  memset(&p, 0, sizeof p);
  for (p.pitch = -AIM_MAX - 1; p.pitch <= AIM_MAX + 1; ++p.pitch){
    int row = player_aim_row(&p);
    int whole = row - 7 >= 0 && row + 7 < VIEW_H;
    if (p.pitch < -AIM_MAX || p.pitch > AIM_MAX){
      if (whole){
        printf("aim: AIM_MAX stops short: at pitch %d the crosshair, on row %d, would still be whole\n", p.pitch,
               row);
        rows_wrong += 1;
      }
      continue;
    }
    double top[3];
    double bottom[3];
    player_camera(&p, &cam);
    truth_direction(&cam, 0, VIEW_H / 2 - row, top);
    truth_direction(&cam, 0, VIEW_H / 2 - row - 1, bottom);
    double aim = p.pitch * (2 * acos(-1.0) / ANGLE_COUNT);
    if (whole && aim <= elevation(top) + AIM_SLACK && aim >= elevation(bottom) - AIM_SLACK) continue;
    rows_wrong += 1;
    if (rows_wrong > 5) continue;
    printf("aim: at pitch %d (%.4f radians up) the crosshair is on row %d, which %s and shows %.4f to %.4f\n",
           p.pitch, aim, row, whole ? "it fits in" : "it does not fit in", elevation(bottom), elevation(top));
  }
  printf("aim: the crosshair's row is wrong at %d of %d angles of aim\n", rows_wrong, 2 * AIM_MAX + 1);

  double reach = REACH / 65536.0;
  int checked = 0;
  int picked = 0;
  int past_tilt = 0;
  int wrong = 0;
  for (int i = 0; i < count; ++i){
    struct Camera eye;
    random_view(&eye, i);
    p.x = eye.x;
    p.y = eye.y - EYE_HEIGHT;
    p.z = eye.z;
    p.yaw = eye.yaw;
    /* Every angle the player can aim at; half of them past the view's tilt,
     * and the aim's two limits likelier than chance. */
    p.pitch = rnd(2 * AIM_MAX + 1) - AIM_MAX;
    if (i % 2 == 0) p.pitch = (rnd(2) ? 1 : -1) * (PITCH_MAX + 1 + rnd(AIM_MAX - PITCH_MAX));
    if (rnd(8) == 0) p.pitch = rnd(2) ? AIM_MAX : -AIM_MAX;

    struct Target target;
    player_camera(&p, &cam);
    player_aim(&p, &target);
    int row = player_aim_row(&p);

    int found[5];
    int block[5][3];
    int from[5][3];
    int settled = 1;
    /* Where the aim itself shows: on the middle line, this far above it. */
    double aim_above = FOCAL * tan((p.pitch - cam.pitch) * (2 * acos(-1.0) / ANGLE_COUNT));
    for (int k = 0; k < 5; ++k){
      double distance = 0;
      double right = k == 4 ? 0 : (k & 1 ? 1 : -1);
      double above = k == 4 ? aim_above : VIEW_H / 2 - row - (k >> 1);
      found[k] = truth_aim(&cam, right, above, reach + 1, block[k], from[k], &distance);
      if (found[k] && fabs(distance - reach) < AIM_REACH_MARGIN) settled = 0;
      found[k] = found[k] && distance <= reach;
      if (found[k] != found[0]) settled = 0;
      if (found[k] && (memcmp(block[k], block[0], sizeof block[0]) != 0 ||
                       memcmp(from[k], from[0], sizeof from[0]) != 0)){
        settled = 0;
      }
    }
    if (!settled) continue;
    checked += 1;
    picked += found[0];
    past_tilt += p.pitch > PITCH_MAX || p.pitch < -PITCH_MAX;
    int agrees = (target.hit != 0) == found[0];
    if (agrees && found[0]){
      agrees = target.x == block[0][0] && target.y == block[0][1] && target.z == block[0][2] &&
               target.place_x == from[0][0] && target.place_y == from[0][1] && target.place_z == from[0][2];
    }
    if (agrees) continue;
    wrong += 1;
    if (wrong > 5) continue;
    printf("aim %d: the crosshair (row %d) is on ", i, row);
    if (found[0]){
      printf("block (%d, %d, %d), entered from (%d, %d, %d)", block[0][0], block[0][1], block[0][2], from[0][0],
             from[0][1], from[0][2]);
    } else {
      printf("nothing within reach");
    }
    printf(", but the aim picks ");
    if (target.hit){
      printf("block (%d, %d, %d), entered from (%d, %d, %d)", target.x, target.y, target.z, target.place_x,
             target.place_y, target.place_z);
    } else {
      printf("nothing");
    }
    printf(" (x=%d.%04x y=%d.%04x z=%d.%04x yaw=%d pitch=%d)\n", p.x >> 16, p.x & 0xFFFF, p.y >> 16, p.y & 0xFFFF,
           p.z >> 16, p.z & 0xFFFF, p.yaw, p.pitch);
  }
  printf("aim: %d of %d aims checked (%d picked a block, %d were past the view's tilt), %d wrong; "
         "the other %d lie across an edge\n", checked, count, picked, past_tilt, wrong, count - checked);
  return wrong != 0 || rows_wrong != 0 || checked * 2 < count;
}

/* Advance `p` by `ticks` ticks with the same controls held throughout. */
static void hold(struct Player* p, struct Controls* c, int ticks){
  for (int t = 0; t < ticks; ++t) player_tick(p, c);
}

/* `moves`: walk a player through three places where a mistake in movement
 * traps the player or takes it out of the world, and check where it ends up.
 *
 * Out of the sea. A swimmer is not on the ground, so nothing it does on land
 * gets it up a bank; it once could not leave the sea at all. Put under water
 * beside a beach that is level with the sea and left alone, it must come up
 * until its head is out and stay in the water; heading for the beach, it
 * must end up standing on it.
 *
 * The top of the sky. Flying up must stop at FLY_CEILING: the renderer is
 * only right for an eye up to there.
 *
 * The world's edge from above. Above the world's top everything is air, but
 * the sides are still walls (world_get): flying at the edge up there must
 * not carry the player out of the map, where every table lookup by its
 * position would be out of bounds.
 *
 * Fails if any of them goes wrong, or if the island has no such beach. */
static int cmd_moves(void){
  int failed = 0;
  struct Player p;
  struct Controls c;
  memset(&c, 0, sizeof c);

  /* A column of sea whose neighbor toward +x is open ground level with the
   * water, with level ground behind that to walk onto. */
  int bx = -1;
  int bz = -1;
  int level = 0;
  for (int z = 8; z < WORLD_W - 8 && bx < 0; ++z){
    for (int x = 8; x < WORLD_W - 8 && bx < 0; ++x){
      unsigned sea = g_cmap[CELL(x, z)];
      unsigned shore = g_cmap[CELL(x + 1, z)];
      unsigned inland = g_cmap[CELL(x + 2, z)];
      if (COL_TYPE(sea) != BLOCK_WATER || COL_TOP(sea) < 3) continue;
      if (world_get(x, COL_TOP(sea) - 2, z) != BLOCK_WATER) continue;
      if (COL_TYPE(shore) == BLOCK_WATER || COL_TOP(shore) != COL_TOP(sea) || COL_GAP(shore) != 0) continue;
      if (COL_TOP(inland) != COL_TOP(sea) || COL_GAP(inland) != 0 || COL_TYPE(inland) == BLOCK_WATER) continue;
      bx = x;
      bz = z;
      level = COL_TOP(sea);
    }
  }
  if (bx < 0){
    printf("moves: this island has no beach level with the sea to test on\n");
    failed += 1;
  } else {
    memset(&p, 0, sizeof p);
    p.x = (bx << FIX_SHIFT) + FIX_HALF;
    p.z = (bz << FIX_SHIFT) + FIX_HALF;
    p.y = (level - 2) << FIX_SHIFT;
    hold(&p, &c, 300);
    if (!p.in_water || p.y + EYE_HEIGHT <= level << FIX_SHIFT || p.y >= level << FIX_SHIFT){
      printf("moves: a swimmer left alone at (%d, %d) is at height %.2f, eye %.2f, with the sea's surface at %d: "
             "it should float with its head out\n", bx, bz, p.y / 65536.0, (p.y + EYE_HEIGHT) / 65536.0, level);
      failed += 1;
    }
    int floating = p.y;
    hold(&p, &c, 120);
    if (p.y != floating){
      printf("moves: a floating swimmer moved from height %.3f to %.3f in two seconds: it should lie still\n",
             floating / 65536.0, p.y / 65536.0);
      failed += 1;
    }
    /* Head for the beach until it is underfoot, for four seconds at most. */
    c.forward = 1;
    for (int t = 0; t < 240 && !(p.on_ground && !p.in_water); ++t) player_tick(&p, &c);
    c.forward = 0;
    if (p.x >> FIX_SHIFT <= bx || p.y != level << FIX_SHIFT || !p.on_ground || p.in_water){
      printf("moves: a swimmer heading for the beach beside (%d, %d) is at x %.2f, height %.2f after four "
             "seconds: it should have stepped onto the beach at height %d\n", bx, bz, p.x / 65536.0,
             p.y / 65536.0, level);
      failed += 1;
    }
  }

  memset(&p, 0, sizeof p);
  memset(&c, 0, sizeof c);
  p.x = (3 << FIX_SHIFT) + FIX_HALF;
  p.z = (120 << FIX_SHIFT) + FIX_HALF;
  p.y = FLY_CEILING - 4 * FIX_ONE;
  p.flying = 1;
  c.jump = 1;
  hold(&p, &c, 600);
  if (p.y != FLY_CEILING){
    printf("moves: flying up for ten seconds ended at height %.2f, not at the ceiling %d\n", p.y / 65536.0,
           FLY_CEILING >> FIX_SHIFT);
    failed += 1;
  }
  /* Facing -x, three blocks from the edge, well above the world's top. */
  c.jump = 0;
  c.forward = 1;
  p.yaw = ANGLE_COUNT / 2;
  hold(&p, &c, 600);
  if (p.x - PLAYER_HALF_WIDTH < 0){
    printf("moves: flying west above the world's top ended at x %.2f: outside the map\n", p.x / 65536.0);
    failed += 1;
  }
  printf("moves: %d failed\n", failed);
  return failed != 0;
}

/* Generate and light the island of the given seed, then run one command. */
/* Whether column (x, z)'s entries in the tables without water are what a
 * plain scan of its blocks gives. world_rebuild_column takes shortcuts to
 * them: it copies the ordinary entries where a column has no water, and
 * looks no higher than the ordinary top where it has. */
static int dry_column_wrong(int x, int z){
  int cell = CELL(x, z);
  unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
  unsigned char runs[RUN_BYTES] = {0};
  int count = 0;
  int top = 0;
  int gap = 0;
  for (int y = 0; y < WORLD_H;){
    while (y < WORLD_H && !BLOCK_STOPS(col[y], BLOCK_WATER)) y += 1;
    if (y >= WORLD_H) break;
    gap = y;
    while (y < WORLD_H && BLOCK_STOPS(col[y], BLOCK_WATER)) y += 1;
    if (count < RUNS_MAX){
      runs[count * 2] = (unsigned char)gap;
      runs[count * 2 + 1] = (unsigned char)y;
    }
    count += 1;
    top = y;
  }
  if (count > RUNS_MAX) runs[0] = RUNS_OVERFLOW;
  int type = top > 0 ? col[top - 1] : BLOCK_AIR;
  int light = top < WORLD_H ? g_light[(cell << COLUMN_SHIFT) + top] : LIGHT_FULL_SKY;
  if (g_cmap_dry[cell] != COL_PACK(top, gap, type, light)) return 1;
  /* A list that overflowed is not read past its first byte. */
  if (runs[0] == RUNS_OVERFLOW) return g_runs_dry[cell * RUN_BYTES] != RUNS_OVERFLOW;
  return memcmp(runs, g_runs_dry + cell * RUN_BYTES, RUN_BYTES) != 0;
}

/* How many places break the rules light in water follows (light.c): sky
 * light stands in open water at no less than its level for that depth, and
 * water next to a lit block, air or water, is no more than a level darker
 * than it. `what` names the state of the world for the report. */
static int water_light_wrong(const char* what){
  static const int step[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
  int bad = 0;
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      int cell = CELL(x, z);
      unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
      unsigned char* light = g_light + (cell << COLUMN_SHIFT);
      int top = COL_TOP(g_cmap[cell]);
      for (int y = top - 1, depth = 0; y >= 0 && col[y] == BLOCK_WATER; --y, ++depth){
        int level = LIGHT_MAX - 1 - depth / WATER_LIGHT_BLOCKS;
        if (level < WATER_LIGHT_MIN) level = WATER_LIGHT_MIN;
        if ((light[y] >> 4) < level){
          if (bad++ < 5) printf("water: %s: open water at (%d, %d, %d) has sky light %d, under %d\n", what, x, y, z,
                                light[y] >> 4, level);
        }
      }
      for (int y = 0; y < WORLD_H; ++y){
        if (col[y] != BLOCK_WATER) continue;
        for (int d = 0; d < 6; ++d){
          int nx = x + step[d][0];
          int ny = y + step[d][1];
          int nz = z + step[d][2];
          if (nx < 0 || nz < 0 || nx >= WORLD_W || nz >= WORLD_W || ny < 0 || ny >= WORLD_H) continue;
          int type = world_get(nx, ny, nz);
          if (type != BLOCK_AIR && type != BLOCK_WATER) continue;
          int beside = g_light[(CELL(nx, nz) << COLUMN_SHIFT) + ny] >> 4;
          if ((light[y] >> 4) + 1 < beside){
            if (bad++ < 5) printf("water: %s: water at (%d, %d, %d) has sky light %d beside a block with %d\n", what,
                                  x, y, z, light[y] >> 4, beside);
          }
        }
      }
    }
  }
  return bad;
}

/* `water`: the tables and the light behind the view from under water. The
 * tables without water must be what a plain scan gives, the light in water
 * must follow its rules, and after a few hundred changes in and around the
 * water, each relit as the game relights an edit (a box LIGHT_MAX around
 * it), all the light in the world must be what lighting the whole world
 * afresh gives. */
static int cmd_water(void){
  static unsigned char boxed[VOXEL_BYTES];
  int bad = 0;
  int wet = 0;
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      bad += dry_column_wrong(x, z);
      wet += COL_TYPE(g_cmap[CELL(x, z)]) == BLOCK_WATER;
    }
  }
  if (bad != 0) printf("water: %d columns' tables without water are not what their blocks give\n", bad);
  bad += water_light_wrong("as generated");

  int edits = 0;
  for (int i = 0; i < 400; ++i){
    struct Camera spot;
    if (!dive(&spot)) break;
    /* A place within a few blocks of a point in the water: on the bed, in
     * the shore, in the water, or just over it. */
    int x = (spot.x >> FIX_SHIFT) + rnd(7) - 3;
    int y = (spot.y >> FIX_SHIFT) + rnd(9) - 4;
    int z = (spot.z >> FIX_SHIFT) + rnd(7) - 3;
    if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_W - 1 || y < 1 || y >= WORLD_TOP_MAX) continue;
    int type = world_get(x, y, z);
    if (type == BLOCK_BEDROCK) continue;
    /* Build where there is air or water (a lamp now and then, for the light
     * of blocks); take away what is there otherwise, as digging does. */
    if (type == BLOCK_AIR || type == BLOCK_WATER) world_set(x, y, z, rnd(6) == 0 ? BLOCK_LAMP_ON : BLOCK_STONE);
    else world_set(x, y, z, world_hole(x, y, z));
    light_relight_box(x - LIGHT_MAX, z - LIGHT_MAX, x + LIGHT_MAX, z + LIGHT_MAX);
    edits += 1;
  }
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x) bad += dry_column_wrong(x, z);
  }
  bad += water_light_wrong("after the changes");
  memcpy(boxed, g_vox, VOXEL_BYTES);
  light_init_world();
  int differ = 0;
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      int at = (CELL(x, z) << COLUMN_SHIFT) + WORLD_H;
      for (int y = 0; y < WORLD_H; ++y){
        if (boxed[at + y] == g_vox[at + y]) continue;
        if (differ++ < 5){
          printf("water: light at (%d, %d, %d) is %02x after the boxes and %02x lit afresh\n", x, y, z, boxed[at + y],
                 g_vox[at + y]);
        }
      }
    }
  }
  bad += differ;
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x) bad += dry_column_wrong(x, z);
  }
  printf("water: %d wrong (%d columns of water; %d changes, after which %d light bytes differ from lighting afresh)\n",
         bad, wet, edits, differ);
  return bad != 0;
}

int main(int argc, char** argv){
  if (argc < 2){
    fprintf(stderr, "usage: geode_host views <outdir> [seed] | pitch <outdir> [seed] | check [seed] [count] | "
                    "truth [seed] [count] | texels [seed] [count] | aim [seed] [count] | moves [seed] | "
                    "water [seed] | circuits | ui <outdir>\n");
    return 2;
  }
  int gallery = strcmp(argv[1], "views") == 0 || strcmp(argv[1], "pitch") == 0;
  unsigned seed = 1;
  if (gallery && argc > 3) seed = (unsigned)strtoul(argv[3], NULL, 0);
  if (!gallery && argc > 2 && strcmp(argv[1], "ui") != 0) seed = (unsigned)strtoul(argv[2], NULL, 0);
  if (world_init() != 0 || tables_init() != 0 || render_init() != 0){
    fprintf(stderr, "geode_host: out of memory\n");
    return 1;
  }
  gen_world(seed, NULL);
  world_rebuild_all();
  light_init_world();
  if (strcmp(argv[1], "circuits") == 0) return circuit_tests() == 0 ? 0 : 1;
  if (strcmp(argv[1], "ui") == 0){
    ui_preview_begin();
    ui_preview(argc > 2 ? argv[2] : ".", preview_view);
    return 0;
  }
  if (strcmp(argv[1], "views") == 0) return cmd_views(argc > 2 ? argv[2] : ".");
  if (strcmp(argv[1], "pitch") == 0) return cmd_pitch(argc > 2 ? argv[2] : ".");
  if (strcmp(argv[1], "truth") == 0) return cmd_truth(argc > 3 ? atoi(argv[3]) : 100);
  if (strcmp(argv[1], "texels") == 0) return cmd_texels(argc > 3 ? atoi(argv[3]) : 100);
  if (strcmp(argv[1], "aim") == 0) return cmd_aim(argc > 3 ? atoi(argv[3]) : 4000);
  if (strcmp(argv[1], "moves") == 0) return cmd_moves();
  if (strcmp(argv[1], "water") == 0) return cmd_water();
  return cmd_check(argc > 3 ? atoi(argv[3]) : 200);
}
