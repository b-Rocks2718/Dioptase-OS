/* Draw a road from its own coordinates. A strip advances along the edge
 * by a fixed number of metres, one view per cell of a contact sheet. */
#include "host.h"
#include "../../span.h"
#include "../../plat.h"
#include "../../frame.h"
#include "../../figure.h"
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
static unsigned short pic[VIEW_W*VIEW_H];
static unsigned short depth[VIEW_W*VIEW_H];

/* Yaw is relative to the road. Pitch and roll turn about local axes. */
static void camera(struct Spot* spot, int pitch, int roll){
  struct Lie l;
  int ahead[3], right[3];
  struct Camera* c = &frame.scene.cam;
  road_lie(&l,spot);
  lie_axes(&l,spot->yaw,ahead,right);
  c->x = l.x; c->y = l.y; c->z = l.z;
  c->edge = spot->edge; c->along = spot->along;
  c->focal = FOCAL;
  for (int i = 0; i < 3; ++i){
    int up = (l.up[i]*fx_cos(pitch)-ahead[i]*fx_sin(pitch)) >> 14;
    c->ahead[i] = (ahead[i]*fx_cos(pitch)+l.up[i]*fx_sin(pitch)) >> 14;
    c->right[i] = (right[i]*fx_cos(roll)-up*fx_sin(roll)) >> 14;
    c->up[i] = (up*fx_cos(roll)+right[i]*fx_sin(roll)) >> 14;
  }
}

/* Assemble repeatable traffic from relative road positions. */
static struct Spot offsets[DRAWN_FIGURES];

/* Return the generated index for a model name. */
static int find_model(char* name){
  char* p = figure_names;
  for (int i = 0; i < FIG_COUNT; ++i){
    if (!strcmp(p,name)) return i;
    p += strlen(p)+1;
  }
  return -1;
}

/* Use road axes so test cars also follow an inverted camera. */
static void traffic(struct Spot* eye){
  for (int i = 0; i < frame.figures; ++i){
    struct Spot pos = offsets[i];
    struct FigureDraw* d = frame.figure+i;
    struct Lie l;
    int ahead[3], right[3];
    pos.edge = eye->edge;
    pos.along += eye->along;
    pos.across += eye->across;
    road_lie(&l,&pos);
    lie_axes(&l,pos.yaw,ahead,right);
    d->x = l.x; d->y = l.y; d->z = l.z;
    for (int j = 0; j < 3; ++j){
      d->ahead[j] = ahead[j];
      d->right[j] = right[j];
      d->up[j] = l.up[j];
    }
    d->light.r = 96+frame.scene.hour.sky.r*2/3;
    d->light.g = 96+frame.scene.hour.sky.g*2/3;
    d->light.b = 96+frame.scene.hour.sky.b*2/3;
  }
}

/* All output paths are explicit, even for a single picture. */
int main(int argc, char** argv){
  char* arg[7];
  char* hour = "day";
  int n = 0, count = 0, views = 1, step = 0, cols = 4, zoom = 1;
  int pitch = 0, roll = 0, bands = 1;
  int lamps = 0, out = 0;
  int snow = -1, rain = -1, lake = 0;
  int mist = 0, clear = 0;
  memset(frame.scene.style,16,sizeof(frame.scene.style));
  for (int i = 1; i < argc; ++i){
    char* a = argv[i];
    if (!strcmp(a,"-count")) count = 1;
    else if (!strcmp(a,"-effort") && i+1 < argc){
      int level = atoi(argv[++i]);
      if ((unsigned)level > EFFORT_FULL) goto usage;
      frame.reduction = EFFORT_FULL-level;
    }
    else if (!strcmp(a,"-style") && i+2 < argc){
      int index = atoi(argv[++i]);
      int level = atoi(argv[++i]);
      if ((unsigned)index >= sizeof(frame.scene.style) || (unsigned)level > 16) goto usage;
      frame.scene.style[index] = level;
    }
    else if (!strcmp(a,"-beam") && i+1 < argc) lamps = atoi(argv[++i]);
    else if (!strcmp(a,"-out") && i+1 < argc) out = atoi(argv[++i]);
    else if (!strcmp(a,"-time") && i+1 < argc) frame.scene.time = atoi(argv[++i]);
    else if (!strcmp(a,"-old") && i+1 < argc) frame.scene.old = fx_clamp(atoi(argv[++i]),0,16);
    else if (!strcmp(a,"-haze") && i+2 < argc){
      clear = atoi(argv[++i]);
      mist = atoi(argv[++i]);
      if (clear < 0 || mist <= clear || mist > 32767) goto usage;
    }
    else if (!strcmp(a,"-lake") && i+1 < argc) lake = fx_clamp(atoi(argv[++i]),0,16);
    else if (!strcmp(a,"-mirror")) frame.mirror.on = 1;
    else if (!strcmp(a,"-snow") && i+1 < argc) snow = fx_clamp(atoi(argv[++i]),0,16);
    else if (!strcmp(a,"-edges") && i+1 < argc) frame.edges = fx_clamp(atoi(argv[++i]),0,256);
    else if (!strcmp(a,"-crackle") && i+1 < argc) frame.crackle = fx_clamp(atoi(argv[++i]),0,256);
    else if (!strcmp(a,"-dust") && i+1 < argc) frame.dust = fx_clamp(atoi(argv[++i]),0,16);
    else if (!strcmp(a,"-wind") && i+1 < argc) frame.wind = atoi(argv[++i]);
    else if (!strcmp(a,"-rain") && i+1 < argc) rain = fx_clamp(atoi(argv[++i]),0,16);
    else if (!strcmp(a,"-rush") && i+1 < argc) frame.scene.rush = atoi(argv[++i]);
    else if (!strcmp(a,"-fig") && i+4 < argc && frame.figures < DRAWN_FIGURES){
      struct Spot* pos = offsets+frame.figures;
      struct FigureDraw* d = frame.figure+frame.figures++;
      d->fig = find_model(argv[++i]);
      if (d->fig < 0){ printf("Unknown figure %s\n",argv[i]); return 1; }
      pos->along = number(argv[++i]); pos->across = number(argv[++i]); pos->yaw = number(argv[++i])/360;
      d->paint = -1; d->shine = 256; d->scale = 256; d->lamps = ~0u;
    }
    else if (!strcmp(a,"-paint") && frame.figures && i+1 < argc) sscanf(argv[++i],"%hx",&frame.figure[frame.figures-1].paint);
    else if (!strcmp(a,"-lamps") && frame.figures && i+1 < argc) sscanf(argv[++i],"%x",&frame.figure[frame.figures-1].lamps);
    else if (!strcmp(a,"-parts") && frame.figures && i+1 < argc) sscanf(argv[++i],"%x",&frame.figure[frame.figures-1].parts);
    else if (!strcmp(a,"-pose") && frame.figures && i+1 < argc) frame.figure[frame.figures-1].pose = atoi(argv[++i]);
    else if (!strcmp(a,"-root") && i+1 < argc) host_root = argv[++i];
    else if (!strcmp(a,"-hour") && i+1 < argc) hour = argv[++i];
    else if (!strcmp(a,"-strip") && i+2 < argc){ views = atoi(argv[++i]); step = number(argv[++i]); }
    else if (!strcmp(a,"-cols") && i+1 < argc) cols = atoi(argv[++i]);
    else if (!strcmp(a,"-zoom") && i+1 < argc) zoom = atoi(argv[++i]);
    else if (!strcmp(a,"-pitch") && i+1 < argc) pitch = number(argv[++i])/360;
    else if (!strcmp(a,"-roll") && i+1 < argc) roll = number(argv[++i])/360;
    else if (!strcmp(a,"-bands") && i+1 < argc) bands = atoi(argv[++i]);
    else if (n < 7) arg[n++] = a;
    else goto usage;
  }
  if (n != 7 || views < 1 || views > 128 || cols < 1 || cols > 16 ||
      zoom < 1 || zoom > 4 || bands < 1 || bands > VIEW_H) goto usage;
  if (hour_set(&frame.scene.hour,hour)){ printf("Unknown hour %s\n",hour); goto usage; }
  if (snow >= 0) frame.scene.hour.snow = snow;
  if (rain >= 0) frame.scene.hour.rain = rain;
  frame.scene.hour.mirror = lake;
  if (mist){ frame.scene.hour.haze_near = clear; frame.scene.hour.haze_far = mist; }
  if (strlen(host_root)+strlen(arg[0]) > 450){ printf("Region path exceeds 450 bytes\n"); return 1; }
  char path[512];
  fx_init();
  sprintf(path,"%s/data/pictures.tex",host_root);
  if (pictures_load(path)){ printf("Cannot load DTEX file %s\n",path); return 1; }
  if (strchr(arg[0],'/')) sprintf(path,"%s",arg[0]);
  else sprintf(path,"%s/data/%s%s",host_root,arg[0],strchr(arg[0],'.') ? "" : ".road");
  int bytes = 0;
  void* raw = plat_map_file(path,&bytes);
  if (region_take_over(raw,bytes)){ printf("Cannot load OVD2 region %s (%d bytes)\n",path,bytes); return 1; }
  struct Spot s;
  s.edge = region_edge(arg[1]);
  if (s.edge < 0 && *arg[1] >= '0' && *arg[1] <= '9') s.edge = atoi(arg[1]);
  if ((unsigned)s.edge >= (unsigned)g_region.head->nedge){ printf("No edge %s in %s\n",arg[1],path); return 1; }
  s.along = number(arg[2]); s.across = number(arg[3]); s.over = number(arg[4]); s.yaw = number(arg[5])/360;
  g_pic = pic;
  g_deep = depth;
  glow_init();
  if (draw_init() || picture_init() || figures_load()){ printf("Cannot allocate rendering tables\n"); return 1; }
  for (int i = 0; i < frame.figures; ++i){
    struct FigHeader* header = figure_file(frame.figure[i].fig);
    if (!header || (unsigned)frame.figure[i].pose >= (unsigned)header->nframe){
      printf("Figure %d is missing or has no pose %d\n",frame.figure[i].fig,frame.figure[i].pose);
      return 1;
    }
  }
  int edges[5];
  if (bands > 1 && bands <= 4){
    if (draw_pool()){ printf("Cannot allocate shared projection buffers\n"); return 1; }
    for (int i = 0; i <= bands; ++i) edges[i] = i*VIEW_H/bands;
  }
  cols = fx_min(views,cols);
  int w = cols*VIEW_W, h = (views+cols-1)/cols*VIEW_H;
  unsigned short* sheet = calloc(w*h,2);
  if (!sheet){ printf("Cannot allocate %dx%d contact sheet\n",w,h); return 1; }
  for (int i = 0; i < views; ++i){
    camera(&s,pitch,roll);
    traffic(&s);
    if (frame.mirror.on){
      struct Camera* c = &frame.mirror.eye;
      *c = frame.scene.cam;
      c->focal = MIRROR_FOCAL;
      for (int j = 0; j < 3; ++j){ c->ahead[j] = -c->ahead[j]; c->right[j] = -c->right[j]; }
    }
    if (lamps){
      struct Beam* b = frame.scene.beam;
      frame.scene.nbeam = 1; b->edge = s.edge; b->along = s.along+M(3); b->across = s.across;
      b->way = 1; b->yaw = s.yaw; b->reach = 54; b->wide = 10; b->lamps = lamps;
      if (g_region.edges[s.edge].flags & EDGE_WIDE){
        b->way = fx_cos(s.yaw) < 0 ? -1 : 1;
        b->along = s.along+b->way*M(2);
        b->yaw = b->way < 0 ? ANGLE_HALF-s.yaw : s.yaw;
      }
      b->left_out = out; b->colour = 0xffdfa8;
    }
    int next = 0, all;
    for (int band = 0; band < bands; ++band){
      int lo = band*VIEW_H/bands, hi = (band+1)*VIEW_H/bands;
      if (bands > 1 && bands <= 4) draw_prepare(&frame,band,bands,edges,&next,&all);
      picture_draw(&frame,lo,hi);
      if (count) printf("%dm rows %d..%d chunks %d poor %d corners %d faces %d shown %d pixels %d lost %d\n",
        s.along >> 16,lo,hi,g_count.chunks,g_count.poor,g_count.corners,g_count.faces,g_count.shown,g_count.pixels,g_count.lost);
    }
    for (int y = 0; y < VIEW_H; ++y)
      memcpy(sheet+(i/cols*VIEW_H+y)*w+i%cols*VIEW_W,pic+y*VIEW_W,VIEW_W*2);
    s.along += step;
  }
  host_png(arg[6],sheet,w,h,zoom);
  return 0;
usage:
  printf("view [-root DIR] REGION EDGE ALONG ACROSS HEIGHT YAW OUT.png [-hour day|dusk|blue|night|rain|snow|dawn] [-count] [-effort 0..8] [-strip N METRES] [-cols N] [-zoom N] [-pitch DEG] [-roll DEG] [-bands N] [-style INDEX 0..16] [-beam N] [-out MASK] [-time TICKS] [-snow 0..16] [-rain 0..16] [-dust 0..16] [-old 0..16] [-mirror] [-lake 0..16] [-haze START END] [-wind N] [-edges N] [-crackle N] [-rush N] [-fig MODEL AHEAD ACROSS YAW [-paint BGR] [-lamps HEX] [-parts HEX] [-pose N]]\n");
  return 1;
}
