/* A look into a region with the game's own renderer:
 *   view [-root DIR] [-o OUT.png] [-zoom N] [-glim X Y Z RADIUS R G B] [-dark R G B] [-fog N]
 *        [-style N VALUE] [-count] [-time N] [-fig NAME MOVE POSE X Y Z YAW] [-ghost]
 *        [-glow X Y Z SIZE COLOUR] [-stroke X Y Z X Y Z SIZE COLOUR] REGION.rgn X Y Z YAW PITCH [ROLL]
 * Lengths in metres, angles in degrees (yaw 0 east, 90 north), light 1.0 as painted. */
#include "host.h"
#include "../../fx.h"
#include "../../plat.h"
#include "../../draw.h"
#include "../../span.h"
#include "../../frame.h"
#include "../../figure.h"

extern char* host_root;
void host_png(const char* path, unsigned short* pixels, int w, int h, int zoom);

/* A decimal number in 16.16. */
static int number(const char* s){
  int minus = *s == '-';
  int whole = 0;
  int part = 0;
  int scale = 1;
  if (*s == '-' || *s == '+') ++s;
  while (*s >= '0' && *s <= '9') whole = whole * 10 + *s++ - '0';
  if (*s == '.') for (++s; *s >= '0' && *s <= '9' && scale < 10000; ++s){ part = part * 10 + *s - '0'; scale *= 10; }
  int v = whole * 65536 + part * 65536 / scale;
  return minus ? -v : v;
}

static struct Frame frame;
#define scene frame.scene
static unsigned short pic[VIEW_W * VIEW_H];
static unsigned short deep[VIEW_W * VIEW_H];

/* Parse CLI camera and scene options, load a region and assets, render one frame, and write a PNG. */
int main(int argc, char** argv){
  const char* out = "view.png";
  char* what[8];
  int n = 0;
  int zoom = 2;
  int count = 0;
  int dark[3] = {14, 12, 22};
  int repeat = 1;
  int probe_x = -1;
  int probe_y = 0;
  scene.fog = 96;
  for (int i = 0; i < STYLE_MAX; ++i) scene.style[i] = 16;
  fx_init();
  for (int i = 1; i < argc; ++i){
    char* a = argv[i];
    if (!strcmp(a, "-root")) host_root = argv[++i];
    else if (!strcmp(a, "-o")) out = argv[++i];
    else if (!strcmp(a, "-zoom")) zoom = atoi(argv[++i]);
    else if (!strcmp(a, "-count")) count = 1;
    else if (!strcmp(a, "-probe")){ probe_x = atoi(argv[i + 1]); probe_y = atoi(argv[i + 2]); i += 2; }
    else if (!strcmp(a, "-repeat")) repeat = atoi(argv[++i]);
    else if (!strcmp(a, "-time")) scene.time = atoi(argv[++i]);
    else if (!strcmp(a, "-fog")) scene.fog = atoi(argv[++i]);
    else if (!strcmp(a, "-style")){ int k = atoi(argv[i + 1]); scene.style[k] = atoi(argv[i + 2]); i += 2; }
    else if (!strcmp(a, "-dark")){ for (int k = 0; k < 3; ++k) dark[k] = atoi(argv[++i]); }
    else if (!strcmp(a, "-glim") && scene.nglim < GLIMS_MAX){
      struct Glim* g = &scene.glim[scene.nglim++];
      g->x = number(argv[i + 1]);
      g->y = number(argv[i + 2]);
      g->z = number(argv[i + 3]);
      g->radius = number(argv[i + 4]);
      g->r = (short)(number(argv[i + 5]) >> 8);
      g->g = (short)(number(argv[i + 6]) >> 8);
      g->b = (short)(number(argv[i + 7]) >> 8);
      i += 7;
    } else if (!strcmp(a, "-fig")){
      struct FigureDraw* d = &frame.figure[frame.figures++];
      int at = 0;
      d->fig = -1;
      for (int k = 0; k < FIG_COUNT; ++k){
        if (!strcmp(figure_names + at, argv[i + 1])) d->fig = (short)k;
        at += strlen(figure_names + at) + 1;
      }
      d->pose = (short)(atoi(argv[i + 2]) * 1000 + atoi(argv[i + 3]));
      d->x = number(argv[i + 4]);
      d->y = number(argv[i + 5]);
      d->z = number(argv[i + 6]);
      d->yaw = (int)((long long)number(argv[i + 7]) / 360);
      d->scale = 256;
      i += 7;
    } else if (!strcmp(a, "-ghost") && frame.figures){
      frame.figure[frame.figures - 1].look = LOOK_GHOST;
      frame.figure[frame.figures - 1].much = 255;
      frame.figure[frame.figures - 1].tint = 60u << 1 | 240u << 11 | 220u << 21;
    } else if (!strcmp(a, "-burst") && frame.figures) frame.figure[frame.figures - 1].burst = (short)atoi(argv[++i]);
    else if (!strcmp(a, "-glow")){
      struct Glow* g = &frame.glow[frame.glows++];
      g->x = number(argv[i + 1]);
      g->y = number(argv[i + 2]);
      g->z = number(argv[i + 3]);
      g->size = (short)(number(argv[i + 4]) >> 8);
      sscanf(argv[i + 5], "%hx", &g->colour);
      i += 5;
    } else if (!strcmp(a, "-stroke")){
      struct Stroke* s = &frame.stroke[frame.strokes++];
      s->x0 = number(argv[i + 1]);
      s->y0 = number(argv[i + 2]);
      s->z0 = number(argv[i + 3]);
      s->x1 = number(argv[i + 4]);
      s->y1 = number(argv[i + 5]);
      s->z1 = number(argv[i + 6]);
      s->size = (short)(number(argv[i + 7]) >> 8);
      sscanf(argv[i + 8], "%hx", &s->colour);
      i += 8;
    } else if (n < 8) what[n++] = a;
  }
  if (n < 6){
    printf("view [options] REGION X Y Z YAW PITCH [ROLL]\n");
    return 1;
  }
  if (pictures_load("/delve2/data/pictures.tex")){ printf("no pictures\n"); return 1; }
  if (region_load(what[0])){ printf("cannot load %s\n", what[0]); return 1; }
  figures_load();
  glow_init();
  icons_load("/delve2/data/icons.dat");
  if (draw_init() || picture_init()){ printf("no memory\n"); return 1; }
  draw_tables(dark[0], dark[1], dark[2]);
  g_pic = pic;
  g_deep = deep;
  scene.cam.x = number(what[1]);
  scene.cam.y = number(what[2]);
  scene.cam.z = number(what[3]);
  scene.cam.yaw = (int)((long long)number(what[4]) / 360) & ANGLE_MASK;
  scene.cam.pitch = number(what[5]) / 360;
  scene.cam.roll = n > 6 ? number(what[6]) / 360 : 0;
  scene.cam.focal = FOCAL;
  scene.cam.zone = region_zone(scene.cam.x, scene.cam.y, scene.cam.z, -1, 0);
  if (scene.cam.zone < 0) printf("the eye is in rock\n");
  for (int i = 0; i < g_region.head->npiece && i < PIECES_MAX; ++i) scene.piece[i].how = g_region.pieces[i].flags & PIECE_HIDDEN ? PIECE_AWAY : PIECE_AT_HOME;
  for (int i = 0; i < scene.nglim; ++i) scene.glim[i].zone = (short)region_zone(scene.glim[i].x, scene.glim[i].y, scene.glim[i].z, -1, 0);
  for (int i = 0; i < frame.figures; ++i){
    struct FigureDraw* d = &frame.figure[i];
    struct FigAnim* m = figure_anim(d->fig, d->pose / 1000);
    if (!m){ printf("no such figure or movement\n"); return 1; }
    d->pose = d->pose2 = (short)(m->frame + d->pose % 1000 % m->count);
    d->zone = (short)region_zone(d->x, d->y, d->z + 40000, -1, 0);
    d->light = 0x0C832064u;
  }
  for (int i = 0; i < repeat; ++i) picture_draw(&frame, 0, VIEW_H);
  if (count) printf("zone %d: zones %d nodes %d faces %d shown %d rows %d runs %d luxels %d pieces %d holes %d\n", scene.cam.zone, g_count.zones, g_count.nodes,
    g_count.faces, g_count.shown, g_count.rows, g_count.runs, g_count.luxels, g_count.pieces, g_count.holes);
  if (probe_x >= 0) printf("pixel %d %d: colour %03x nearness %d, %d cm away\n", probe_x, probe_y, pic[probe_y * VIEW_W + probe_x],
    deep[probe_y * VIEW_W + probe_x], deep[probe_y * VIEW_W + probe_x] ? DEEP_AT_1M * 100 / deep[probe_y * VIEW_W + probe_x] : -1);
  host_png(out, pic, VIEW_W, VIEW_H, zoom);
  return 0;
}
