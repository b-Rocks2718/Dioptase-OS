/* Render the same small road with both compilers. The reference uses
 * direct C spans. Four serial worker bands exercise the actual shared
 * geometry jobs and assembly on Dioptase, including a mirror split. */
#include "../../span.h"
#include "../../effort.h"
#include "../../figure.h"
#include "../../plat.h"
#ifdef HOST_BUILD
#include "../host/host.h"
#else
/* The runner populates three private RAM slots, each starting with its
 * byte length followed by padding to a page. No device addresses here. */
#define ROAD_SLOT 0x02000000
#define TEXTURE_SLOT 0x03000000
#define FIGURE_SLOT 0x04000000
#define ARENA 0x05000000
#define LIMIT 0x06000000
#define PAGE 4096
static unsigned next_page = ARENA;
static int bad_asset;

/* No loader or CRT. Only the three names below may resolve. */
int strcmp(char* a, char* b){
  while (*a && *a == *b){ ++a; ++b; }
  return *a-*b;
}

/* Read-only catalogue and car, and one private mutable copy of test.road. */
void* plat_map_file(char* name, int* bytes){
  int slot;
  if (!strcmp(name,"data/test.road")) slot = ROAD_SLOT;
  else if (!strcmp(name,"data/pictures.tex")) slot = TEXTURE_SLOT;
  else if (!strcmp(name,"/overdrive2/data/seven.fig")) slot = FIGURE_SLOT;
  else { *bytes = 0; return NULL; }
  *bytes = *(int*)slot;
  return (void*)(slot+PAGE);
}

/* The emulator starts the unused arena zeroed. No memory is recycled. */
void* plat_alloc(unsigned bytes){
  if (bytes > LIMIT-next_page) return NULL;
  unsigned address = next_page;
  next_page += (bytes+PAGE-1) & ~(PAGE-1);
  return (void*)address;
}

/* The serial test workers already share one address space. */
void* plat_shared_pages(unsigned bytes){ return plat_alloc(bytes); }

/* No console is attached. Report missing assets to the runner at halt. */
void plat_log(char* fmt, int* args){ bad_asset = 1; }

/* Clear complete aligned words, as the platform layer does. */
void fill_words(unsigned* p, unsigned value, unsigned n){
  while (n--) *p++ = value;
}
#endif

#ifdef HOST_BUILD
static char* pictures;
#endif

static struct Frame frame;
static unsigned short pic[75520];    /* VIEW_W * VIEW_H */
static unsigned short z[75520];

/* Stand on the road, with the first car in view and the other behind. */
static void place(void){
  struct Spot s;
  struct Lie l;
  s.edge = 0; s.along = M(55); s.across = 0; s.over = M(2); s.yaw = 0;
  road_lie(&l,&s);
  struct Camera* c = &frame.scene.cam;
  c->x = l.x; c->y = l.y; c->z = l.z; c->along = s.along; c->focal = FOCAL;
  for (int k = 0; k < 3; ++k){
    c->ahead[k] = l.ahead[k]; c->right[k] = l.right[k]; c->up[k] = l.up[k];
  }
  frame.mirror.eye = *c;
  frame.mirror.eye.focal = MIRROR_FOCAL;
  for (int k = 0; k < 3; ++k){
    frame.mirror.eye.right[k] = -c->right[k]; frame.mirror.eye.ahead[k] = -c->ahead[k];
  }
  frame.figures = 2;
  for (int i = 0; i < 2; ++i){
    struct FigureDraw* d = frame.figure+i;
    s.over = 0; s.along = i ? M(42) : M(62); s.across = i ? M(2) : 0;
    road_lie(&l,&s);
    d->fig = FIG_SEVEN; d->scale = 256; d->paint = -1; d->lamps = 0x30f;
    d->x = l.x; d->y = l.y; d->z = l.z; d->shine = 200;
    d->light.r = 158; d->light.g = 170; d->light.b = 181;
    for (int k = 0; k < 3; ++k){
      d->ahead[k] = l.ahead[k]; d->right[k] = l.right[k]; d->up[k] = l.up[k];
    }
  }
  for (int i = 0; i < 256; ++i) frame.scene.style[i] = 16;
  struct Beam* b = frame.scene.beam;
  frame.scene.nbeam = 1;
  b->along = M(58); b->way = 1; b->reach = 54; b->wide = 10;
  b->lamps = 4; b->colour = 0xffdfa8;
}

/* Hash every display pixel in row order. Each new picture starts with
 * the previous buffers intact, just as it would on the machine. */
static unsigned render(void){
  if (draw_reference) picture_draw(&frame,0,VIEW_H);
  else {
    int cuts[5];
    cuts[0] = 0; cuts[1] = 35; cuts[2] = 119; cuts[3] = 161; cuts[4] = VIEW_H;
    int next = 0;
    for (int i = 0; i < 4; ++i){
      draw_prepare(&frame,i,4,cuts,&next);
      picture_draw(&frame,cuts[i],cuts[i+1]);
    }
  }
  unsigned sum = 0;
  for (int i = 0; i < VIEW_W*VIEW_H; ++i) sum = sum*31+pic[i];
#ifdef HOST_BUILD
  if (pictures){
    char path[512];
    if (strlen(pictures) < 480){
      sprintf(path,"%s/%08x.png",pictures,sum);
      host_png(path,pic,VIEW_W,VIEW_H,1);
    }
  }
  printf("%08x\n",sum);
#endif
  return sum;
}

/* Insert empty entries after the pavement prefix. The remaining real
 * chunks now straddle slot 399 and the direct tail. Neither preparation
 * nor the fallback may change their order or the stored wet-road sum. */
static unsigned long_group(void){
  static short entries[512];
  static struct Chunk empty;
  struct Group* group = g_region.groups+g_region.edges[0].group;
  struct Group saved = *group;
  short* original = g_region.see;
  int padding = 399-12;
  int spare;
  if (saved.count <= 13 || saved.count+padding > 512) return 0;
  for (spare = 0; spare < g_region.head->nchunk; ++spare){
    int i;
    for (i = 0; i < saved.count; ++i)
      if (original[saved.first+i] == spare) break;
    if (i == saved.count) break;
  }
  if (spare == g_region.head->nchunk) return 0;
  struct Chunk unused = g_region.chunks[spare];
  g_region.chunks[spare] = empty;
  for (int i = 0; i < saved.count; ++i)
    entries[i < 12 ? i : i+padding] = original[saved.first+i];
  for (int i = 12; i < 399; ++i) entries[i] = spare;
  group->first = 0;
  group->count += padding;
  if (saved.count-saved.poor <= 12) group->poor += padding;
  g_region.see = entries;
  unsigned sum = render();
  g_region.see = original;
  *group = saved;
  g_region.chunks[spare] = unused;
  return sum;
}

/* Feed the parent's actual controller synthetic durations. A slow
 * window takes one step, stopping holds detail, and recovery needs a
 * full second under the low threshold after any neutral window. */
static int check_budget(void){
  static struct Budget b;
  for (int i = 0; i < 7; ++i) if (effort_next(&b,48,1,1,0)) return 4;
  if (effort_next(&b,48,1,1,0) != 1) return 4;
  for (int i = 0; i < 80; ++i) if (effort_next(&b,90,1,0,0) != 1) return 5;
  for (int i = 0; i < 56; ++i) if (effort_next(&b,37,1,1,0) != 1) return 6;
  for (int i = 0; i < 8; ++i) if (effort_next(&b,38,1,1,0) != 1) return 6;
  for (int i = 0; i < 64; ++i) if (effort_next(&b,37,1,1,0) != (i != 63)) return 6;
  for (int i = 0; i < 80; ++i) effort_next(&b,70,1,1,0);
  if (b.reduction != EFFORT_FULL || effort_next(&b,70,1,1,1)) return 7;
  return 0;
}

/* Replace two stretches of the private fixture after its last picture.
 * Crossing out of the screen's group must invalidate the cached answer.
 * On return, a projector present only in the poor mesh still counts. */
static int check_screen(void){
  struct Edge* edge = g_region.edges;
  if (edge->count < GROUP_SAMPLES+2) return 8;
  struct Group* group = g_region.groups+edge->group;
  struct Chunk* k = g_region.chunks;
  struct Camera* c = &frame.scene.cam;
  k->x = TO_UNITS(c->x);
  k->y = TO_UNITS(c->y);
  k->z = TO_UNITS(c->z);
  k->reach = 2*UNITS_PER_M;
  group[0].first = 0;
  group[0].count = 1;
  group[0].poor = 0;
  group[1].count = 0;
  g_region.see[0] = 0;
  k->first_face = 0; k->faces = 1;
  k->first_poor = 1; k->poor_faces = 1;
  g_region.faces[0].flags = FACE_FILM;
  g_region.faces[1].flags = 0;
  c->along = 0;
  if (!draw_has_screen(&frame.scene) || !draw_has_screen(&frame.scene)) return 9;
  c->along = M(GROUP_SAMPLES*SAMPLE_M);
  if (draw_has_screen(&frame.scene)) return 10;
  group[0].poor = 1;
  g_region.faces[0].flags = 0;
  g_region.faces[1].flags = FACE_FILM;
  c->along = 0;
  return draw_has_screen(&frame.scene) ? 0 : 11;
}

/* The single poor chunk left by check_screen has a lamp just beyond
 * the haze. Moving the far plane to the near tip of its padded sphere
 * must bring the mesh back. The lamp survives either way. */
static int check_haze(void){
  struct Camera* c = &frame.scene.cam;
  c->x = c->y = c->z = 0;
  for (int i = 0; i < 3; ++i){
    c->ahead[i] = i == 0 ? DIR_ONE : 0;
    c->right[i] = i == 1 ? DIR_ONE : 0;
    c->up[i] = i == 2 ? DIR_ONE : 0;
  }
  struct Chunk* k = g_region.chunks;
  k->x = 210*UNITS_PER_M;
  k->y = k->z = 0;
  k->reach = 10*UNITS_PER_M-2;
  static struct Lamp lamp;
  lamp.size = 40;
  lamp.colour = 0xfff;
  g_region.lamps = &lamp;
  k->first_lamp = 0; k->lamps = 1;
  frame.scene.hour.haze_far = 200;
  draw_begin(&frame.scene,0,VIEW_H);
  if (!chunk_visible(k,1) || !draw_has_screen(&frame.scene)) return 14;
  frame.scene.hour.haze_far = 199;
  if (chunk_visible(k,1) || !chunk_visible(k,0) || draw_has_screen(&frame.scene)) return 15;
  /* Stay in the same group. A moving camera must still update playback. */
  c->x = M(2);
  if (!draw_has_screen(&frame.scene)) return 17;
  frame.scene.hidden[0] = 1;
  if (draw_has_screen(&frame.scene)) return 18;
  frame.scene.hidden[0] = 0;
  c->x = 0;
  /* A ten-metre sphere 210 m ahead grazes the right plane at a
   * lateral offset of about 211.4 m. The old box also admitted 215 m.
   * Moving to a wider lens must bring the same sphere into view. */
  k->y = 211*UNITS_PER_M;
  if (!chunk_visible(k,0)) return 19;
  k->y = 215*UNITS_PER_M;
  if (chunk_visible(k,0)) return 20;
  c->focal = 135;
  if (!chunk_visible(k,0)) return 21;
  c->focal = FOCAL;
  k->y = 0;
  if (!draw_reference){
    int next = 0;
    int ends[2];
    ends[0] = 0; ends[1] = VIEW_H;
    draw_prepare(&frame,0,1,ends,&next);
  }
  draw_world();
  return g_count.faces || light_count != 1 ? 16 : 0;
}

/* The host prints one checksum per view. The guest returns their ordered
 * combination so the runner can also detect missing pictures. */
#ifdef HOST_BUILD
int main(int argc, char** argv){
  draw_reference = argc == 1;
  if (argc == 3) pictures = argv[2];
#else
int main(void){
#endif
  int budget_error = check_budget();
  if (budget_error) return budget_error;
  int bytes = 0;
  fx_init();
  void* road = plat_map_file("data/test.road",&bytes);
  if (pictures_load("data/pictures.tex") || region_take_over(road,bytes)) return 1;
  if (draw_init() || glow_init() || picture_init() || figures_load() || !figure_file(FIG_SEVEN) || draw_pool()) return 2;
  g_pic = pic; g_deep = z;
  place();
  hour_set(&frame.scene.hour,"day");
  unsigned sum = render();
  hour_set(&frame.scene.hour,"rain");
  frame.mirror.on = 1; frame.scene.time = 197; frame.scene.rush = 217;
  frame.edges = 84; frame.crackle = 45;
  sum = 31*sum+render();
  /* Same wet surface with the shorter reflections and longer far
   * chords. A second car ahead falls inside the early shell range. */
  struct FigureDraw behind = frame.figure[1];
  frame.figure[1] = frame.figure[0];
  for (int i = 0; i < 3; ++i){
    struct FigureDraw* d = frame.figure+1;
    int shift = BYDIR(M(3),d->ahead[i])+BYDIR(M(3),d->right[i]);
    if (!i) d->x += shift;
    else if (i == 1) d->y += shift;
    else d->z += shift;
  }
  frame.reduction = EFFORT_FULL;
  unsigned crowded = long_group();
  if (!crowded) return 12;
  sum = 31*sum+crowded;
  /* Even if static lights fill their quota, moving lenses still
   * have to reach the reflection and glow passes. */
  light_count = GLOWS_MAX;
  figure_lights(&frame);
  if (light_count <= GLOWS_MAX) return 13;
  frame.reduction = 0;
  frame.figure[1] = behind;
  hour_set(&frame.scene.hour,"snow");
  frame.scene.hour.snow = 16;       /* heavy flakes with a visible sky */
  frame.mirror.on = 0; frame.edges = 0; frame.crackle = 0; frame.wind = -13;
  sum = 31*sum+render();
  /* In a dark whiteout the opaque sky and the furthest surfaces must
   * meet at the hour's blue haze, even at maximum snowfall. */
  frame.scene.hour.haze_near = 4;
  frame.scene.hour.haze_far = 28;
  frame.scene.hour.haze = 0x222c48;
  sum = 31*sum+render();
  /* Exercise the disappearing surface on a private copy of the mesh.
   * A side road visible through the dither must keep its own depth. */
  for (int i = 0; i < g_region.head->nface; ++i)
    if (g_region.faces[i].flags & FACE_ROAD) g_region.faces[i].flags |= FACE_OLD;
  hour_set(&frame.scene.hour,"night");
  frame.scene.old = 13; frame.scene.rush = 0; frame.dust = 8;
  sum = 31*sum+render();

  /* Reuse the stable road mesh to check reflected rays without requiring
   * a generated region. Point the beam away from the centreline. */
  g_region.head->horizon = 3;
  g_region.edges[0].flags |= EDGE_WIDE;
  for (int i = 0; i < g_region.head->nface; ++i){
    struct Face* face = g_region.faces+i;
    if (!(face->flags & FACE_ROAD)) continue;
    face->flags = (face->flags & ~FACE_OLD) | FACE_WET;
    g_textures[face->tex].flags = PICTURE_MIRROR;
  }
  frame.scene.hour.mirror = 16;
  frame.scene.beam[0].yaw = DEGREES(26);
  frame.scene.beam[0].along = M(57);
  frame.scene.old = 0; frame.dust = 0;
  sum = 31*sum+render();

  /* Repaint the same surface as sea. Put the sun in the frame and
   * remove the foreground car so the brightest crests remain visible. */
  for (int i = 0; i < g_region.head->ntex; ++i)
    if (g_textures[i].flags & PICTURE_MIRROR) g_textures[i].flags = PICTURE_SEA;
  g_region.head->horizon = 0;
  hour_set(&frame.scene.hour,"dusk");
  frame.scene.hour.sun_yaw = fx_atan2(frame.scene.cam.ahead[1],frame.scene.cam.ahead[0]);
  frame.scene.nbeam = 0; frame.figures = 0;
  sum = 31*sum+render();
  int screen_error = check_screen();
  if (screen_error) return screen_error;
  int haze_error = check_haze();
  if (haze_error) return haze_error;
#ifdef HOST_BUILD
  return 0;
#else
  return bad_asset ? 3 : sum & 0x7fffffff;
#endif
}
