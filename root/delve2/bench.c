/* Measuring on the machine itself; see bench.h. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "fx.h"
#include "plat.h"
#include "crew.h"
#include "figure.h"
#include "bench.h"
#include "span.h"

#define TURN_PICTURES 128

static char report[4096];
static int length;

/* Append text, or a number, to the report. */
static void say(char* s){ while (*s && length < 4000) report[length++] = *s++; }

/* Decimal digits in the same report buffer. */
static void say_number(int n){
  char digits[12];
  int k = 0;
  if (n < 0){ say("-"); n = -n; }
  do { digits[k++] = (char)('0' + n % 10); n /= 10; } while (n);
  while (k) report[length++] = digits[--k];
}

/* A whole number of the command line. */
static int number_of(char* s){
  int minus = *s == '-';
  int n = 0;
  if (minus) ++s;
  while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
  return minus ? -n : n;
}

/* Report truncation so a comparison cannot pass on a shorter region name. */
static int region_path(char* path, char* name){
  char* s = "/delve2/data/";
  int n = 0;
  while (*s) path[n++] = *s++;
  while (*name && n < 56) path[n++] = *name++;
  s = ".rgn";
  while (*s) path[n++] = *s++;
  path[n] = 0;
  return *name != 0;
}

/* Measure a complete turn after loading each region. */
int bench_run(int argc, char** argv){
  for (int i = 0; i + 3 < argc; i += 4){
    char path[64];
    region_path(path, argv[i]);
    crew_region(path, 0x160C0E);
    if (!g_region.head) return 1;
    int x = M(number_of(argv[i + 1]));
    int y = M(number_of(argv[i + 2]));
    int z = M(number_of(argv[i + 3])) + CM(60);
    int zone = region_zone(x, y, z, -1, 0);
    int began = get_vga_frame_counter();
    int busy = crew_busy();
    int slowest = 0;
    for (int k = 0; k < TURN_PICTURES; ++k){
      struct Frame* f = crew_frame();
      int before = crew_busy();
      f->scene.cam.x = x;
      f->scene.cam.y = y;
      f->scene.cam.z = z;
      f->scene.cam.yaw = k * 65536 / TURN_PICTURES;
      f->scene.cam.pitch = fx_sin(k * 65536 / 64) / 8;
      f->scene.cam.roll = 0;
      f->scene.cam.focal = FOCAL;
      f->scene.cam.zone = zone;
      f->scene.fog = 96;
      f->scene.time = k;
      for (int j = 0; j < STYLE_MAX; ++j) f->scene.style[j] = 16;
      for (int j = 0; j < g_region.head->npiece && j < PIECES_MAX; ++j) f->scene.piece[j].how = g_region.pieces[j].flags & PIECE_HIDDEN ? PIECE_AWAY : PIECE_AT_HOME;
      f->scene.nglim = 3;
      f->figures = 4;
      for (int j = 0; j < 3; ++j){
        struct Glim* g = &f->scene.glim[j];
        int a = k * 1024 + j * 21845;
        g->x = x + (fx_cos(a) * 8);
        g->y = y + (fx_sin(a) * 8);
        g->z = z;
        g->radius = M(6);
        g->r = (short)(j == 0 ? 400 : 60);
        g->g = (short)(j == 1 ? 400 : 100);
        g->b = (short)(j == 2 ? 400 : 60);
        g->zone = (short)zone;
      }
      for (int j = 0; j < 4; ++j){
        struct FigureDraw* d = &f->figure[j];
        int a = j * 16384 + 6000;
        struct FigAnim* m = figure_anim(FIG_DOG, DOG_RUN);
        d->fig = FIG_DOG;
        d->pose = (short)(m ? m->frame + k / 4 % m->count : 0);
        d->pose2 = d->pose;
        d->mix = 0;
        d->x = x + fx_cos(a) * 12;
        d->y = y + fx_sin(a) * 12;
        d->z = z - CM(160);
        d->yaw = a + 32768;
        d->tip = 0;
        d->lean = 0;
        d->scale = 256;
        d->zone = (short)zone;
        d->light = 0x0C832064;
        d->look = LOOK_PLAIN;
        d->burst = 0;
      }
      f->glows = 0;
      f->strokes = 0;
      f->flats = 0;
      f->fade = 0;
      f->tint_by = 0;
      crew_draw();
      if (crew_busy() - before > slowest) slowest = crew_busy() - before;
      if (plat_interrupted) return 0;
    }
    crew_wait();
    int frames = (int)get_vga_frame_counter() - began;
    say(argv[i]);
    say(" ");
    say_number(TURN_PICTURES * 60 / (frames ? frames : 1));
    say(" pictures a second, ");
    say_number((crew_busy() - busy) * 10 / TURN_PICTURES);
    say(" tenths of a jiffy each, slowest ");
    say_number(slowest);
    say(", rows");
    for (int j = 0; j <= CREW_MAX; ++j){
      say(" ");
      say_number(crew_rows(j));
    }
    say("\n");
  }
  plat_write_file("/delve2/bench.txt", report, length);
  return 0;
}

/* Pick a reproducible camera above a walkable point. A camera in rock would
 * compare two blank frames. Try lower eyes too, for tunnels and stairs. */
static int test_scene(struct Frame* f, unsigned* seed){
  struct Scene* s = &f->scene;
  struct Camera* c = &s->cam;
  c->zone = -1;
  for (int i = 0; i < 64 && c->zone < 0; ++i){
    struct Nav* point = &g_region.nav[fx_random(seed, g_region.head->nnav)];
    c->x = FROM_UNITS(point->x);
    c->y = FROM_UNITS(point->y);
    c->z = FROM_UNITS(point->z) + CM(60) + fx_random(seed, CM(120));
    c->zone = region_zone(c->x, c->y, c->z, point->zone, 0);
  }
  if (c->zone < 0) return -1;
  c->yaw = fx_random(seed, ANGLE_TURN);
  c->pitch = fx_random(seed, 12001) - 6000;
  c->roll = fx_random(seed, 4097) - 2048;
  c->focal = FOCAL + fx_random(seed, 96);
  s->time = fx_random(seed, 10000);
  s->sky = s->time & 511;           /* vary the sky palette without shifting the test sequence */
  s->fog = fx_random(seed, 192);
  for (int i = 0; i < STYLE_MAX; ++i) s->style[i] = (unsigned char)fx_random(seed, 17);
  for (int i = 0; i < g_region.head->npiece && i < PIECES_MAX; ++i){
    struct PieceAt* p = &s->piece[i];
    p->how = (short)(fx_random(seed, 4) ? PIECE_AT_HOME : PIECE_SHIFTED + fx_random(seed, 3));
    p->x = (short)(p->how ? fx_random(seed, 257) - 128 : 0);
    p->y = (short)(p->how ? fx_random(seed, 257) - 128 : 0);
    p->z = (short)(p->how ? fx_random(seed, 257) - 128 : 0);
    p->yaw = fx_random(seed, ANGLE_TURN);
    p->tip = fx_random(seed, ANGLE_QUARTER);
  }
  s->nglim = fx_random(seed, 6);
  for (int i = 0; i < s->nglim; ++i){
    struct Glim* g = &s->glim[i];
    g->x = c->x + fx_random(seed, M(8)) - M(4);
    g->y = c->y + fx_random(seed, M(8)) - M(4);
    g->z = c->z + fx_random(seed, M(4)) - M(2);
    g->radius = M(1) + fx_random(seed, M(12));
    g->r = (short)fx_random(seed, 512);
    g->g = (short)fx_random(seed, 512);
    g->b = (short)fx_random(seed, 512);
    g->zone = (short)c->zone;
  }
  struct FigAnim* anim = figure_anim(FIG_DOG, DOG_RUN);
  if (!anim || !anim->count) return -1;
  f->figures = 2;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = &f->figure[i];
    int a = c->yaw + fx_random(seed, 8192) - 4096;
    int distance = 4 + fx_random(seed, 12);
    /* One known animated mesh and one from the whole library, including
     * two-sided faces, cutouts and the other skin size. */
    d->fig = (short)(i ? fx_random(seed, FIG_COUNT) : FIG_DOG);
    struct FigHeader* h = figure_file(d->fig);
    if (!h || !h->nframe){
      d->fig = FIG_DOG;
      h = figure_file(FIG_DOG);
    }
    int start = i ? 0 : anim->frame;
    int count = i ? h->nframe : anim->count;
    d->pose = (short)(start + fx_random(seed, count));
    d->pose2 = (short)(start + fx_random(seed, count));
    d->burst = (short)(fx_random(seed, 8) ? 0 : fx_random(seed, 32));
    d->mix = (short)fx_random(seed, 257);
    d->x = c->x + fx_cos(a) * distance;
    d->y = c->y + fx_sin(a) * distance;
    d->z = c->z - CM(85);
    d->yaw = fx_random(seed, ANGLE_TURN);
    d->scale = (short)(128 + fx_random(seed, 256));
    d->zone = (short)c->zone;
    d->light = fx_rand(seed) & 0x3FEFFBFEu;
    /* Make sure the close light path is exercised as well as unlit
     * and distant figures. Keep the random sequence unchanged. */
    if (i < s->nglim && (s->time & 1)){
      struct Glim* g = &s->glim[i];
      g->x = d->x + CM(40);
      g->y = d->y - CM(20);
      g->z = d->z + CM(60);
      g->radius = CM(250);
    }
  }
  /* Diagonals in both directions cross a band boundary. The C path
   * scans the whole rectangle, checking the tighter row bounds. */
  f->strokes = 2;
  for (int i = 0; i < 2; ++i){
    struct Stroke* line = &f->stroke[i];
    line->over = 2;
    line->x0 = line->x1 = CM(160);
    line->y0 = i ? CM(-110) : CM(110);
    line->y1 = -line->y0;
    line->z0 = CM(-85);
    line->z1 = CM(85);
    line->colour = (short)(i ? 0xFED : STROKE_COVERS | 0x456);
    line->size = (short)(1 + (s->time & 31));
  }
  return 0;
}

/* Random views rarely hit a known depth exactly. Check the decal rule
 * independently in each implementation, including the largest halfword,
 * a clipped output list and a cutout that crosses two interval boundaries.
 * Use the first rows of the test buffers as scratch before drawing. */
static char* test_decal(unsigned short* buffers){
  struct Paint p;
  short runs[4];
  unsigned net[4];
  unsigned palette[2];
  unsigned short lit[40];
  unsigned char* texels = (unsigned char*)(buffers + 2 * VIEW_W);
  memset(&p, 0, sizeof(struct Paint));
  g_pic = buffers;
  g_deep = buffers + VIEW_W;
  /* This front-facing plane maps each x to texel x in row zero.
   * Disabling the side offsets makes the alternating holes predictable. */
  p.a = 0x40000000;
  p.dist = 16384;
  p.shift = 1;
  p.bx = 4096;
  p.u = 512;                        /* texel centres tolerate reciprocal truncation */
  p.log2 = 6;
  p.level[0] = texels;
  p.palette = palette;
  p.near0 = 50000;
  p.net = net;
  p.net_w = 2;
  p.net_h = 2;
  p.net_shift = UV_FRAC + 5;
  for (int i = 0; i < 4; ++i) net[i] = 0x10040100;
  palette[0] = 0;
  palette[1] = 0x03E0F83E;
  for (int x = 0; x < 64; ++x) texels[x] = (unsigned char)(x & 1);
  for (int ref = 1; ref >= 0; --ref){
    draw_reference = ref;
    p.deep = 220 << 16;
    g_deep[0] = 220;
    g_deep[1] = 221;
    g_deep[2] = 219;
    if (span_nearer(&p, 0, 0, 3, runs, 2) != 2 || runs[0] != 0 || runs[1] != 1 || runs[2] != 2 || runs[3] != 3)
      return "expected pixels 0 and 2 at equal and closer depths";
    runs[2] = -1;
    if (span_nearer(&p, 0, 0, 3, runs, 1) != 1 || runs[2] != -1)
      return "run list exceeded its one-pair capacity or lost the first pair";
    p.deep = (int)0xFFFF0000u;
    g_deep[0] = 65535;
    if (span_nearer(&p, 0, 0, 1, runs, 1) != 1 || runs[0] != 0 || runs[1] != 1)
      return "maximum depth lost a tie";
    for (int x = 0; x < 40; ++x){
      g_pic[x] = 0xFFFF;
      g_deep[x] = 220;
    }
    span_run_holes(&p, 0, 3, 37);
    for (int x = 0; x < 40; ++x){
      if (x >= 3 && x < 37 && (x & 1)){
        if (g_pic[x] == 0xFFFF || g_deep[x] != 65535)
          return "opaque texel did not write both buffers";
      } else if (g_pic[x] != 0xFFFF || g_deep[x] != 220)
        return "a hole or a pixel outside the run changed";
    }
    /* Sample the unblended colours, then derive the expected result
     * independently for every nibble. Zero is a real texel unless masked. */
    span_run(&p, 0, 3, 37);
    for (int x = 3; x < 37; ++x) lit[x] = g_pic[x];
    for (int mode = 0; mode < 4; ++mode){
      int flags = mode & 1 ? FACE_ADD : FACE_WATER;
      if (mode & 2) flags |= FACE_CLEAR;
      for (int x = 0; x < 40; ++x){
        g_pic[x] = (unsigned short)((x * 719) & 4095);
        g_deep[x] = 220;
      }
      span_blend(&p, 0, 3, 37, flags);
      for (int x = 0; x < 40; ++x){
        if (g_deep[x] != 220) return "blending overwrote the opaque depth";
        int before = (x * 719) & 4095;
        int expect = before;
        if (x >= 3 && x < 37 && (!(flags & FACE_CLEAR) || (x & 1))){
          expect = 0;
          for (int shift = 0; shift <= 8; shift += 4){
            int sum = ((lit[x] >> shift) & 15) + ((before >> shift) & 15);
            expect |= (flags & FACE_ADD ? fx_min(sum, 15) : sum / 2) << shift;
          }
        }
        if (g_pic[x] != expect) return flags & FACE_ADD ? "additive colour mismatch" : "water colour mismatch";
      }
    }
  }
  return 0;
}

/* Keep the result visible to a headless test after the shell clears the screen. */
static int test_report(int status){
  int message[1];
  message[0] = (int)report;
  plat_log("%s", message);
  if (plat_write_file("/delve2/bench.txt", report, length)){
    plat_log("delve2 selftest cannot write /delve2/bench.txt\n", 0);
    return 1;
  }
  return status;
}

extern int span_extra;              /* previous opaque piece area, in pixels */

/* Run alone before forking. Compare both buffers, including the errors a
 * missing store would leave behind, with different initial values on each
 * side. Use identical band edges because the band affects polygon rounding. */
int bench_selftest(int argc, char** argv){
  unsigned seed = 1;
  int views = 0;
  char path[64];
  if (argc == 2 && !region_path(path, argv[0])){
    char* digit = argv[1];
    while (*digit >= '0' && *digit <= '9'){
      int value = *digit - '0';
      if (views > (2147483647 - value) / 10) break;
      views = views * 10 + value;
      ++digit;
    }
    if (*digit) views = 0;
  }
  if (!views){
    say("delve2 selftest expects REGION (up to 43 characters) and a count from 1 to 2147483647\n");
    return test_report(1);
  }
  if (region_load(path) || !g_region.head->nnav){
    say("delve2 selftest cannot load a navigable region from "); say(path); say("\n");
    return test_report(1);
  }
  draw_tables(14, 12, 22);
  struct Frame* f = crew_frame();
  int pixels = VIEW_W * VIEW_H;
  unsigned short* buffers = (unsigned short*)plat_alloc(pixels * 8);
  if (!buffers){
    say("delve2 selftest cannot allocate two colour and depth buffers\n");
    return test_report(1);
  }
  char* failure = test_decal(buffers);
  if (failure){
    say(draw_reference ? "C decal test: " : "assembly decal test: ");
    say(failure);
    say("\n");
    return test_report(1);
  }
  for (int view = 0; view < views; ++view){
    if (test_scene(f, &seed)){
      say("delve2 selftest needs a valid camera point and the dog run animation in "); say(argv[0]); say("\n");
      return test_report(1);
    }
    int split = 1 + fx_random(&seed, VIEW_H - 1);
    for (int ref = 1; ref >= 0; --ref){
      draw_reference = ref;
      /* Each reference frame resets the predictor. Exercise both paths. */
      if (!ref) span_extra = (view & 1) ? pixels : 0;
      g_pic = buffers + ref * pixels * 2;
      g_deep = g_pic + pixels;
      fill_words((unsigned*)g_pic, ref ? 0xAAAAAAAAu : 0x55555555u, pixels);
      picture_draw(f, 0, split);
      picture_draw(f, split, VIEW_H);
    }
    for (int i = 0; i < pixels * 2; ++i){
      if (buffers[i] == buffers[i + pixels * 2]) continue;
      say(argv[0]); say(" view "); say_number(view + 1);
      say(i < pixels ? " colour" : " depth");
      say(" at "); say_number(i % VIEW_W); say(","); say_number(i % pixels / VIEW_W);
      say(" expected "); say_number(buffers[i + pixels * 2]); say(" drew "); say_number(buffers[i]);
      say("\n");
      return test_report(1);
    }
    if (plat_interrupted){
      say("delve2 selftest interrupted after "); say_number(view + 1); say(" views\n");
      return test_report(1);
    }
  }
  say(argv[0]); say(" passed "); say_number(views); say(" views, colour and depth\n");
  return test_report(0);
}
